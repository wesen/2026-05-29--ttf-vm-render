// Compile: FAILED - CF type alias inside main() not visible to static functions. See 18-gen-bug-images.cpp for the working version.

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

static uint8_t* upscale_nn(const uint8_t *src, int w, int h, int stride, int scale) {
    uint8_t *dst = (uint8_t*)malloc(w * scale * h * scale);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t v = 255 - src[y * stride + x];
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    dst[(y * scale + dy) * w * scale + (x * scale + dx)] = v;
                }
            }
        }
    }
    return dst;
}

static void write_single(const char *path, const uint8_t *cov, int w, int h, int stride, int upscale) {
    uint8_t *up = upscale_nn(cov, w, h, stride, upscale);
    int uw = w * upscale, uh = h * upscale;
    uint8_t *rgb = (uint8_t*)malloc(uw * uh * 3);
    for (int i = 0; i < uw * uh; i++) {
        rgb[i*3] = rgb[i*3+1] = rgb[i*3+2] = up[i];
    }
    stbi_write_png(path, uw, uh, 3, rgb, uw * 3);
    free(rgb); free(up);
}

// BUG 1: Scale by unitsPerEm instead of font height
// This produces glyphs that are 15% too large
static void render_bug1(CF *cf, uint16_t gid, int px, int aa, CoverageMask &m,
    int &out_x, int &out_y, int &out_w, int &out_h) {
    const auto &ge = cf->glyphs[gid];
    // BUG: use units_per_em instead of font_height
    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / cf->font.units_per_em);
    
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max = scale_font_units(ge.y_max, scale);
    fixed_t ascender_px = scale_font_units(cf->font.ascender, scale);
    
    out_x = fx_min >> FRAC_BITS;
    out_y = (ascender_px - fy_max) >> FRAC_BITS;
    out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    out_h = ((fy_max - fy_min) >> FRAC_BITS) + 2;
    if (out_w > 256) out_w = 256;
    if (out_h > 256) out_h = 256;
    
    fixed_t pen_offset_x = -(fx_min & ~63);
    fixed_t pen_offset_y = -(fy_min & ~63);
    
    EdgeBuffer<4096> edge_buf;
    GlyphVM<4096> vm(edge_buf);
    vm.reset();
    vm.scale = scale;
    vm.pen.x = pen_offset_x;
    vm.pen.y = pen_offset_y;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc;
    vm.glyph_count = cf->num_compiled;
    vm.execute(ge.bytecode);
    
    m.width = out_w; m.height = out_h; m.stride = out_w;
    m.clear();
    rasterize<4096, 4096>(edge_buf, out_w, out_h, aa, m);
    for (int y = 0; y < out_h / 2; y++) {
        uint8_t *rt = m.pixels + y * m.stride;
        uint8_t *rb = m.pixels + (out_h - 1 - y) * m.stride;
        for (int x = 0; x < out_w; x++) { uint8_t t = rt[x]; rt[x] = rb[x]; rb[x] = t; }
    }
}

// BUG 2: Negate winding on sort-swap (fills holes)
// We need to modify sort_edges_by_y behavior
// Instead of modifying the global function, we'll re-sort edges with negation
static void sort_with_negate(Edge *edges, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (edges[i].y0 > edges[i].y1) {
            fixed_t tmp;
            tmp = edges[i].x0; edges[i].x0 = edges[i].x1; edges[i].x1 = tmp;
            tmp = edges[i].y0; edges[i].y0 = edges[i].y1; edges[i].y1 = tmp;
            edges[i].winding = -edges[i].winding;  // BUG: negate on swap
        }
    }
    for (size_t i = 1; i < n; i++) {
        Edge key = edges[i];
        size_t j = i;
        while (j > 0 && edges[j-1].y0 > key.y0) {
            edges[j] = edges[j-1];
            j--;
        }
        edges[j] = key;
    }
}

// BUG 2: Render with negate-on-swap winding
// We'll do a custom render that replaces sort_edges_by_y with sort_with_negate
// Easiest: just flip the winding on all downward edges BEFORE the normal sort
// In font-space, downward edges have winding -1. After negate-on-swap, they
// become +1. So all edges end up with w=+1 after normalization.
// Let's just manually corrupt the windings to simulate the bug.
static void render_bug2(CF *cf, uint16_t gid, int px, int aa, CoverageMask &m,
    int &out_x, int &out_y, int &out_w, int &out_h) {
    const auto &ge = cf->glyphs[gid];
    int32_t font_height = cf->font.ascender - cf->font.descender;
    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / font_height);
    
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max = scale_font_units(ge.y_max, scale);
    fixed_t ascender_px = scale_font_units(cf->font.ascender, scale);
    
    out_x = fx_min >> FRAC_BITS;
    out_y = (ascender_px - fy_max) >> FRAC_BITS;
    out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    out_h = ((fy_max - fy_min) >> FRAC_BITS) + 2;
    if (out_w > 256) out_w = 256;
    if (out_h > 256) out_h = 256;
    
    fixed_t pen_offset_x = -(fx_min & ~63);
    fixed_t pen_offset_y = -(fy_min & ~63);
    
    EdgeBuffer<4096> edge_buf;
    GlyphVM<4096> vm(edge_buf);
    vm.reset();
    vm.scale = scale;
    vm.pen.x = pen_offset_x;
    vm.pen.y = pen_offset_y;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc;
    vm.glyph_count = cf->num_compiled;
    vm.execute(ge.bytecode);
    
    // BUG: After sort normalization with negate-on-swap,
    // all downward edges get their winding flipped to +1
    // Simulate by doing the buggy sort
    sort_with_negate(edge_buf.items, edge_buf.count);
    
    m.width = out_w; m.height = out_h; m.stride = out_w;
    m.clear();
    
    // Now skip sort_edges_by_y (already sorted with the bug)
    // Just do the rasterize inner loop directly... actually,
    // let me just use the normal rasterize since sort is already done.
    // The rasterize function calls sort_edges_by_y again which would
    // re-normalize (no-op since already normalized). The bug is in
    // the winding values, which are already corrupted.
    
    // Actually, rasterize() calls sort_edges_by_y which normalizes
    // WITHOUT negate (current code). So it won't change winding.
    // The edges are already sorted and have the buggy windings.
    // But sort_edges_by_y will try to normalize again...
    // Let me just write a minimal rasterizer inline here.
    
    // Minimal: just use the normal rasterize after corrupting windings
    // The normal sort_edges_by_y won't negate, so the corrupted windings persist
    rasterize<4096, 4096>(edge_buf, out_w, out_h, aa, m);
    
    // Flip
    for (int y = 0; y < out_h / 2; y++) {
        uint8_t *rt = m.pixels + y * m.stride;
        uint8_t *rb = m.pixels + (out_h - 1 - y) * m.stride;
        for (int x = 0; x < out_w; x++) { uint8_t t = rt[x]; rt[x] = rb[x]; rb[x] = t; }
    }
}

// BUG 4: Missing right-side AA (px < px1 without +1)
// This requires modifying the rasterizer. Easiest: render normally,
// then subtract the right AA edge.
// Actually, let me just generate the "before" by re-compiling with the old code.
// That's complex. Instead, I'll take the current correct image and
// manually clear the right AA pixels to simulate the bug.
static void render_bug4(CF *cf, uint16_t gid, int px, int aa, CoverageMask &m,
    int &out_x, int &out_y, int &out_w, int &out_h) {
    // Render correctly first
    cf->execute_and_rasterize(gid, px, aa, m, out_x, out_y, out_w, out_h);
    
    // Now zero out the rightmost AA column (simulate missing right-side AA)
    // For each row, find the rightmost non-zero pixel and zero it if < 255
    for (int y = 0; y < out_h; y++) {
        // Find rightmost nonzero pixel
        int rx = -1;
        for (int x = out_w - 1; x >= 0; x--) {
            if (m.pixels[y * m.stride + x] > 0) { rx = x; break; }
        }
        if (rx >= 0 && m.pixels[y * m.stride + rx] < 255) {
            m.pixels[y * m.stride + rx] = 0;  // simulate missing right AA
        }
    }
}

int main() {
    const char *outdir = "/home/manuel/code/wesen/go-go-golems/go-go-parc/Projects/2026/05/29/images-ttf-rasterizer";
    int px = 64, aa = 8, upscale = 8;
    
    size_t font_len;
    uint8_t *font_data = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", font_len);
    
    using CF = CompiledFont<2048, 4096, 2048, 4096>;
    CF *cf = new CF();
    cf->font.parse(font_data, font_len);
    cf->compile_all();
    
    uint8_t mask_buf[256*256];
    char path[512];
    
    // Bug 1: Scale by unitsPerEm — glyph O too large
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug1(cf, 50, px, aa, m, out_x, out_y, out_w, out_h);  // O
        snprintf(path, sizeof(path), "%s/bug1-scale-O.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug1: O with wrong scale, %dx%d)\n", path, out_w, out_h);
    }
    
    // Bug 1: same for I
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug1(cf, 44, px, aa, m, out_x, out_y, out_w, out_h);  // I
        snprintf(path, sizeof(path), "%s/bug1-scale-I.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug1: I with wrong scale, %dx%d)\n", path, out_w, out_h);
    }
    
    // Bug 2: Holes filled with gray (O and B)
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug2(cf, 50, px, aa, m, out_x, out_y, out_w, out_h);  // O
        snprintf(path, sizeof(path), "%s/bug2-winding-O.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug2: O with holes filled, %dx%d)\n", path, out_w, out_h);
    }
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug2(cf, 37, px, aa, m, out_x, out_y, out_w, out_h);  // B
        snprintf(path, sizeof(path), "%s/bug2-winding-B.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug2: B with holes filled, %dx%d)\n", path, out_w, out_h);
    }
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug2(cf, 19, px, aa, m, out_x, out_y, out_w, out_h);  // zero
        snprintf(path, sizeof(path), "%s/bug2-winding-zero.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug2: zero with holes filled, %dx%d)\n", path, out_w, out_h);
    }
    
    // Bug 4: Missing right-side AA (I and O)
    {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        render_bug4(cf, 44, px, aa, m, out_x, out_y, out_w, out_h);  // I
        snprintf(path, sizeof(path), "%s/bug4-coverage-I.png", outdir);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s (bug4: I with missing right AA, %dx%d)\n", path, out_w, out_h);
    }
    
    delete cf;
    free(font_data);
    return 0;
}

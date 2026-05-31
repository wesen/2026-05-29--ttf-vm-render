// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap-experiments ttmp/.../scripts/25-gen-heatmap-experiments.cpp -lm && /tmp/gen-heatmap-experiments  // BUG: stb stride mismatch in compute_diff_aligned, see 27-diag-multisize.cpp for corrected version

// Two heatmap experiments:
// 1. Control: our renderer vs self with +1 subpixel offset
// 2. Multi-size: our vs stb at 24px, 32px, 48px, 64px
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap-experiments /tmp/gen-heatmap-experiments.cpp -lm && /tmp/gen-heatmap-experiments

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

struct AlignedDiff {
    uint8_t *a_cov; int a_w, a_h, a_xoff, a_yoff;
    uint8_t *b_cov; int b_w, b_h, b_xoff, b_yoff;
    uint8_t *diff; uint8_t *body_mask; int diff_w, diff_h;
    double mean_diff, max_diff, pct_nonzero;
    int total_px, nonzero_px;
};

static AlignedDiff compute_diff_aligned(
    const uint8_t *a_cov, int a_w, int a_h, int a_xoff, int a_yoff, int a_stride,
    const uint8_t *b_cov, int b_w, int b_h, int b_xoff, int b_yoff, int b_stride) {
    AlignedDiff r = {};
    // Copy a_cov
    r.a_cov = (uint8_t*)malloc(a_w * a_h);
    for (int y = 0; y < a_h; y++)
        for (int x = 0; x < a_w; x++)
            r.a_cov[y * a_w + x] = a_cov[y * a_stride + x];
    r.a_w = a_w; r.a_h = a_h; r.a_xoff = a_xoff; r.a_yoff = a_yoff;
    // Copy b_cov
    r.b_cov = (uint8_t*)malloc(b_w * b_h);
    for (int y = 0; y < b_h; y++)
        for (int x = 0; x < b_w; x++)
            r.b_cov[y * b_w + x] = b_cov[y * b_stride + x];
    r.b_w = b_w; r.b_h = b_h; r.b_xoff = b_xoff; r.b_yoff = b_yoff;
    
    int x0 = std::min(a_xoff, b_xoff);
    int y0 = std::min(a_yoff, b_yoff);
    int x1 = std::max(a_xoff + a_w, b_xoff + b_w);
    int y1 = std::max(a_yoff + a_h, b_yoff + b_h);
    r.diff_w = x1 - x0 + 2; r.diff_h = y1 - y0 + 2;
    if (r.diff_w > 256) r.diff_w = 256; if (r.diff_h > 256) r.diff_h = 256;
    r.diff = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    r.body_mask = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    
    long long sum = 0; int nz = 0, total = 0, max_d = 0;
    for (int y = 0; y < r.diff_h; y++) {
        for (int x = 0; x < r.diff_w; x++) {
            int cx = x0 + x, cy = y0 + y;
            int ax = cx - a_xoff, ay = cy - a_yoff;
            uint8_t av = (ax>=0&&ax<a_w&&ay>=0&&ay<a_h) ? r.a_cov[ay*a_w+ax] : 0;
            int bx = cx - b_xoff, by = cy - b_yoff;
            uint8_t bv = (bx>=0&&bx<b_w&&by>=0&&by<b_h) ? r.b_cov[by*b_w+bx] : 0;
            int d = abs((int)av - (int)bv);
            r.diff[y * r.diff_w + x] = (uint8_t)d;
            bool is_body = (av > 0 || bv > 0);
            r.body_mask[y * r.diff_w + x] = is_body ? 255 : 0;
            if (is_body) { total++; sum += d; if (d > 0) nz++; if (d > max_d) max_d = d; }
        }
    }
    r.total_px = total; r.nonzero_px = nz;
    r.mean_diff = total > 0 ? (double)sum / total : 0;
    r.max_diff = max_d;
    r.pct_nonzero = total > 0 ? 100.0 * nz / total : 0;
    return r;
}

// Render with our renderer, return coverage in a freshly allocated buffer
static void render_our(CF *cf, uint16_t gid, int px, int aa,
    uint8_t *out_buf, int &out_x, int &out_y, int &out_w, int &out_h) {
    CoverageMask m{out_buf, 256};
    memset(out_buf, 0, 256*256);
    cf->execute_and_rasterize(gid, px, aa, m, out_x, out_y, out_w, out_h);
}

// Render with +1 subpixel offset
static void render_our_offset(CF *cf, uint16_t gid, int px, int aa, int offset_x, int offset_y,
    uint8_t *out_buf, int &out_x, int &out_y, int &out_w, int &out_h) {
    const auto &ge = cf->glyphs[gid];
    int32_t fh = cf->font.ascender - cf->font.descender;
    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / fh);
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max = scale_font_units(ge.y_max, scale);
    fixed_t asc = scale_font_units(cf->font.ascender, scale);
    out_x = fx_min >> 6; out_y = (asc - fy_max) >> 6;
    out_w = ((fx_max - fx_min) >> 6) + 2; out_h = ((fy_max - fy_min) >> 6) + 2;
    if (out_w > 256) out_w = 256; if (out_h > 256) out_h = 256;
    
    // Apply offset to pen
    fixed_t pen_offset_x = -(fx_min & ~63) + offset_x;
    fixed_t pen_offset_y = -(fy_min & ~63) + offset_y;
    
    EdgeBuffer<4096> eb;
    GlyphVM<4096> vm(eb);
    vm.reset(); vm.scale = scale;
    vm.pen.x = pen_offset_x; vm.pen.y = pen_offset_y;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc; vm.glyph_count = cf->num_compiled;
    vm.execute(ge.bytecode);
    
    CoverageMask m{out_buf, 256};
    m.width = out_w; m.height = out_h; m.stride = out_w; m.clear();
    rasterize<4096,4096>(eb, out_w, out_h, aa, m);
    // Flip
    for (int y = 0; y < out_h / 2; y++) {
        uint8_t *rt = m.pixels + y * m.stride, *rb = m.pixels + (out_h-1-y) * m.stride;
        for (int x = 0; x < out_w; x++) { uint8_t t = rt[x]; rt[x] = rb[x]; rb[x] = t; }
    }
}

// Paint grayscale heatmap cell into canvas
static void paint_cell(uint8_t *canvas, int canvas_w, int canvas_h,
    int dst_x, int dst_y, int dst_w, int dst_h,
    const uint8_t *diff, const uint8_t *body_mask, int diff_w, int diff_h) {
    float scale_x = (float)dst_w / diff_w, scale_y = (float)dst_h / diff_h;
    float scale = std::min(scale_x, scale_y);
    int rw = (int)(diff_w * scale), rh = (int)(diff_h * scale);
    int ox = dst_x + (dst_w - rw) / 2, oy = dst_y + (dst_h - rh) / 2;
    for (int y = 0; y < rh; y++) {
        int sy = std::min((int)((float)y / scale), diff_h - 1);
        for (int x = 0; x < rw; x++) {
            int sx = std::min((int)((float)x / scale), diff_w - 1);
            bool is_body = body_mask[sy * diff_w + sx] > 0;
            int d = diff[sy * diff_w + sx];
            int px = ox + x, py = oy + y;
            if (px < 0 || px >= canvas_w || py < 0 || py >= canvas_h) continue;
            if (!is_body) { canvas[py * canvas_w + px] = 255; }
            else { int v = 40 + (int)(215.0 * std::sqrt((double)d / 255.0)); canvas[py * canvas_w + px] = (uint8_t)std::min(v, 255); }
        }
    }
}

static void draw_border(uint8_t *canvas, int canvas_w, int canvas_h,
    int cx, int cy, int cw, int ch, int bw) {
    for (int x = cx; x < cx + cw && x < canvas_w; x++)
        for (int b = 0; b < bw; b++) {
            if (cy+b < canvas_h) canvas[(cy+b)*canvas_w+x] = 0;
            if (cy+ch-1-b >= 0 && cy+ch-1-b < canvas_h) canvas[(cy+ch-1-b)*canvas_w+x] = 0;
        }
    for (int y = cy; y < cy + ch && y < canvas_h; y++)
        for (int b = 0; b < bw; b++) {
            if (cx+b < canvas_w) canvas[y*canvas_w+cx+b] = 0;
            if (cx+cw-1-b < canvas_w) canvas[y*canvas_w+cx+cw-1-b] = 0;
        }
}

// Write grayscale as RGB PNG
static void write_gray_png(const char *path, const uint8_t *gray, int w, int h) {
    uint8_t *rgb = (uint8_t*)malloc(w * h * 3);
    for (int i = 0; i < w * h; i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=gray[i];
    stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb);
}

int main() {
    const char *outdir = "/tmp/ttf-almanach/images";
    int aa = 8;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    stbtt_fontinfo stb;
    stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    
    // ============================================================
    // EXPERIMENT 1: Control heatmap (our vs self + 1 subpixel)
    // ============================================================
    printf("=== EXPERIMENT 1: Control (our vs self +1 subpixel) ===\n");
    
    int ctrl_px = 64;
    struct { uint16_t gid; const char *name; } ctrl_glyphs[] = {
        {50, "O"}, {37, "B"}, {19, "0"}, {44, "I"}, {57, "V"}, {101, "e"},
    };
    
    int cols = 2, rows = 3, margin = 6, border = 2;
    int cell_w = (384 - margin * (cols+1)) / cols;
    int cell_h = 160;
    int grid_w = 384, grid_h = margin + rows * (cell_h + margin);
    uint8_t *grid1 = (uint8_t*)malloc(grid_w * grid_h);
    memset(grid1, 255, grid_w * grid_h);
    
    for (int i = 0; i < 6; i++) {
        uint8_t buf_a[256*256], buf_b[256*256];
        int ax, ay, aw, ah, bx, by, bw, bh;
        render_our(cf, ctrl_glyphs[i].gid, ctrl_px, aa, buf_a, ax, ay, aw, ah);
        render_our_offset(cf, ctrl_glyphs[i].gid, ctrl_px, aa, 1, 0, buf_b, bx, by, bw, bh);
        
        auto d = compute_diff_aligned(buf_a, aw, ah, ax, ay, aw,
                                       buf_b, bw, bh, bx, by, bw);
        
        int col = i % cols, row = i / cols;
        int cx = margin + col * (cell_w + margin);
        int cy = margin + row * (cell_h + margin);
        draw_border(grid1, grid_w, grid_h, cx, cy, cell_w, cell_h, border);
        paint_cell(grid1, grid_w, grid_h, cx+border, cy+border, cell_w-2*border, cell_h-2*border,
            d.diff, d.body_mask, d.diff_w, d.diff_h);
        
        printf("  %s control: mean=%.1f max=%.0f pct_nonzero=%.1f%%\n",
            ctrl_glyphs[i].name, d.mean_diff, d.max_diff, d.pct_nonzero);
        
        free(d.a_cov); free(d.b_cov); free(d.diff); free(d.body_mask);
    }
    
    char path[512];
    snprintf(path, sizeof(path), "%s/heatmap-control.png", outdir);
    write_gray_png(path, grid1, grid_w, grid_h);
    printf("Wrote %s (%dx%d)\n\n", path, grid_w, grid_h);
    free(grid1);
    
    // ============================================================
    // EXPERIMENT 2: Multi-size (our vs stb at 24, 32, 48, 64px)
    // ============================================================
    printf("=== EXPERIMENT 2: Multi-size (our vs stb) ===\n");
    
    int sizes[] = {24, 32, 48, 64};
    int n_sizes = 4;
    uint16_t target_gid = 50; // O — one glyph at all sizes
    
    int ms_cols = n_sizes, ms_rows = 1;
    int ms_cell_w = (384 - margin * (ms_cols+1)) / ms_cols;
    int ms_cell_h = 200;
    int ms_grid_w = 384, ms_grid_h = margin + ms_rows * (ms_cell_h + margin);
    uint8_t *grid2 = (uint8_t*)malloc(ms_grid_w * ms_grid_h);
    memset(grid2, 255, ms_grid_w * ms_grid_h);
    
    for (int i = 0; i < n_sizes; i++) {
        int px = sizes[i];
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
        int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
        float stb_asc_px = sa * stb_scale;
        
        // Our render
        uint8_t our_buf[256*256];
        int ox, oy, ow, oh;
        render_our(cf, target_gid, px, aa, our_buf, ox, oy, ow, oh);
        
        // stb render
        int sw, sh, sxoff_raw, syoff_raw;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, target_gid,
            &sw, &sh, &sxoff_raw, &syoff_raw);
        int stb_yoff_cell = (int)(sxoff_raw + stb_asc_px);
        
        auto d = compute_diff_aligned(our_buf, ow, oh, ox, oy, ow,
                                       stb_bmp, sw, sh, sxoff_raw, stb_yoff_cell, sw);
        
        int cx = margin + i * (ms_cell_w + margin);
        int cy = margin;
        draw_border(grid2, ms_grid_w, ms_grid_h, cx, cy, ms_cell_w, ms_cell_h, border);
        paint_cell(grid2, ms_grid_w, ms_grid_h, cx+border, cy+border, ms_cell_w-2*border, ms_cell_h-2*border,
            d.diff, d.body_mask, d.diff_w, d.diff_h);
        
        printf("  O @ %dpx: mean=%.1f max=%.0f pct_nonzero=%.1f%% (%d/%d body px)\n",
            px, d.mean_diff, d.max_diff, d.pct_nonzero, d.nonzero_px, d.total_px);
        
        free(d.a_cov); free(d.diff); free(d.body_mask);
        stbtt_FreeBitmap(stb_bmp, nullptr);
    }
    
    snprintf(path, sizeof(path), "%s/heatmap-multisize-O.png", outdir);
    write_gray_png(path, grid2, ms_grid_w, ms_grid_h);
    printf("Wrote %s (%dx%d)\n\n", path, ms_grid_w, ms_grid_h);
    free(grid2);
    
    // Also do multi-size for V (diagonal, hardest for quantization)
    printf("=== EXPERIMENT 2b: Multi-size V ===\n");
    target_gid = 57; // V
    
    uint8_t *grid3 = (uint8_t*)malloc(ms_grid_w * ms_grid_h);
    memset(grid3, 255, ms_grid_w * ms_grid_h);
    
    for (int i = 0; i < n_sizes; i++) {
        int px = sizes[i];
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
        int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
        float stb_asc_px = sa * stb_scale;
        
        uint8_t our_buf[256*256];
        int ox, oy, ow, oh;
        render_our(cf, target_gid, px, aa, our_buf, ox, oy, ow, oh);
        
        int sw, sh, sxoff_raw, syoff_raw;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, target_gid,
            &sw, &sh, &sxoff_raw, &syoff_raw);
        int stb_yoff_cell = (int)(sxoff_raw + stb_asc_px);
        
        auto d = compute_diff_aligned(our_buf, ow, oh, ox, oy, ow,
                                       stb_bmp, sw, sh, sxoff_raw, stb_yoff_cell, sw);
        
        int cx = margin + i * (ms_cell_w + margin);
        int cy = margin;
        draw_border(grid3, ms_grid_w, ms_grid_h, cx, cy, ms_cell_w, ms_cell_h, border);
        paint_cell(grid3, ms_grid_w, ms_grid_h, cx+border, cy+border, ms_cell_w-2*border, ms_cell_h-2*border,
            d.diff, d.body_mask, d.diff_w, d.diff_h);
        
        printf("  V @ %dpx: mean=%.1f max=%.0f pct_nonzero=%.1f%% (%d/%d body px)\n",
            px, d.mean_diff, d.max_diff, d.pct_nonzero, d.nonzero_px, d.total_px);
        
        free(d.a_cov); free(d.diff); free(d.body_mask);
        stbtt_FreeBitmap(stb_bmp, nullptr);
    }
    
    snprintf(path, sizeof(path), "%s/heatmap-multisize-V.png", outdir);
    write_gray_png(path, grid3, ms_grid_w, ms_grid_h);
    printf("Wrote %s (%dx%d)\n", path, ms_grid_w, ms_grid_h);
    free(grid3);
    
    delete cf; free(fd);
    return 0;
}

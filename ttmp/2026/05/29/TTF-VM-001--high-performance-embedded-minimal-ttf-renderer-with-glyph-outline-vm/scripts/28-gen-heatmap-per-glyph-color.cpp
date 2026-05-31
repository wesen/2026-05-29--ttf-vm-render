// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap ttmp/.../scripts/28-gen-heatmap-per-glyph-color.cpp -lm && /tmp/gen-heatmap

// Generate pixel-diff heatmap images: our renderer vs stb_truetype
// Bright = large diff, dark = no diff, with glyph outline overlay
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap /tmp/gen-heatmap.cpp -lm && /tmp/gen-heatmap

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

struct HeatmapResult {
    uint8_t *our_cov; int our_w, our_h, our_xoff, our_yoff;
    uint8_t *stb_cov; int stb_w, stb_h, stb_xoff, stb_yoff;
    // Aligned diff on common bounding box
    uint8_t *diff; int diff_w, diff_h;
    double mean_diff, max_diff, pct_nonzero;
    int total_pixels, nonzero_pixels;
};

static HeatmapResult compute_heatmap(CF *cf, stbtt_fontinfo *stb, float stb_scale, float stb_asc_px,
    uint16_t gid, int px, int aa) {
    HeatmapResult r = {};
    
    // Our renderer
    uint8_t our_buf[256*256] = {};
    CoverageMask m{our_buf, 256};
    cf->execute_and_rasterize(gid, px, aa, m, r.our_xoff, r.our_yoff, r.our_w, r.our_h);
    r.our_cov = (uint8_t*)malloc(r.our_w * r.our_h);
    for (int y = 0; y < r.our_h; y++)
        for (int x = 0; x < r.our_w; x++)
            r.our_cov[y * r.our_w + x] = our_buf[y * m.stride + x];
    
    // stb_truetype
    r.stb_cov = stbtt_GetGlyphBitmap(stb, stb_scale, stb_scale, gid,
        &r.stb_w, &r.stb_h, &r.stb_xoff, &r.stb_yoff);
    // stb yoff is relative to baseline, convert to cell-relative
    int stb_yoff_cell = (int)(r.stb_yoff + stb_asc_px);
    
    // Compute common bounding box in cell coordinates
    int x0 = std::min(r.our_xoff, r.stb_xoff);
    int y0 = std::min(r.our_yoff, stb_yoff_cell);
    int x1 = std::max(r.our_xoff + r.our_w, r.stb_xoff + r.stb_w);
    int y1 = std::max(r.our_yoff + r.our_h, stb_yoff_cell + r.stb_h);
    
    r.diff_w = x1 - x0 + 2;
    r.diff_h = y1 - y0 + 2;
    if (r.diff_w > 256) r.diff_w = 256;
    if (r.diff_h > 256) r.diff_h = 256;
    
    r.diff = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    
    r.total_pixels = 0;
    r.nonzero_pixels = 0;
    long long sum_diff = 0;
    int max_d = 0;
    
    for (int y = 0; y < r.diff_h; y++) {
        for (int x = 0; x < r.diff_w; x++) {
            int cx = x0 + x;
            int cy = y0 + y;
            
            // Our coverage at (cx, cy)
            int ox = cx - r.our_xoff, oy = cy - r.our_yoff;
            uint8_t our_v = (ox >= 0 && ox < r.our_w && oy >= 0 && oy < r.our_h)
                ? r.our_cov[oy * r.our_w + ox] : 0;
            
            // stb coverage at (cx, cy)
            int sx = cx - r.stb_xoff, sy = cy - stb_yoff_cell;
            uint8_t stb_v = (sx >= 0 && sx < r.stb_w && sy >= 0 && sy < r.stb_h)
                ? r.stb_cov[sy * r.stb_w + sx] : 0;
            
            int d = abs((int)our_v - (int)stb_v);
            r.diff[y * r.diff_w + x] = (uint8_t)d;
            
            // Only count pixels where at least one renderer has coverage
            if (our_v > 0 || stb_v > 0) {
                r.total_pixels++;
                sum_diff += d;
                if (d > 0) r.nonzero_pixels++;
                if (d > max_d) max_d = d;
            }
        }
    }
    
    r.mean_diff = r.total_pixels > 0 ? (double)sum_diff / r.total_pixels : 0;
    r.max_diff = max_d;
    r.pct_nonzero = r.total_pixels > 0 ? 100.0 * r.nonzero_pixels / r.total_pixels : 0;
    
    return r;
}

// Write heatmap as upscaled PNG with color coding:
// - Black: no diff (0)
// - Red channel: diff magnitude (bright = large diff)
// - Cyan overlay: where our renderer has coverage but stb doesn't
// - Yellow overlay: where stb has coverage but our doesn't
static void write_heatmap_png(const char *path, const HeatmapResult &hr, int upscale,
    const uint8_t *our_cov, int our_w, int our_h, int our_stride,
    const uint8_t *stb_cov, int stb_w, int stb_h) {
    int uw = hr.diff_w * upscale;
    int uh = hr.diff_h * upscale;
    uint8_t *rgb = (uint8_t*)calloc(uw * uh * 3, 1);  // black bg
    
    for (int y = 0; y < hr.diff_h; y++) {
        for (int x = 0; x < hr.diff_w; x++) {
            int d = hr.diff[y * hr.diff_w + x];
            
            // Figure out which renderer(s) have coverage at this pixel
            // (approximate — we already computed this in diff)
            // Use original coverage arrays for overlay info
            int cx = /* x0 + */ x;  // already in diff coordinates
            int cy = y;
            bool our_has = false, stb_has = false;
            
            // Just use the diff value and whether it's nonzero
            // For a cleaner heatmap: use a color ramp
            // 0 = black, low = blue, medium = green, high = red/yellow
            
            int r_c = 0, g_c = 0, b_c = 0;
            if (d == 0) {
                // No diff — dark gray if both have coverage, black if neither
                r_c = 20; g_c = 20; b_c = 20;
            } else if (d < 32) {
                // Low diff: blue
                r_c = 0; g_c = 0; b_c = 64 + d * 6;
            } else if (d < 96) {
                // Medium diff: cyan→green
                int t = (d - 32) * 255 / 64;
                r_c = 0; g_c = t; b_c = 255 - t;
            } else if (d < 192) {
                // High diff: green→yellow
                int t = (d - 96) * 255 / 96;
                r_c = t; g_c = 255; b_c = 0;
            } else {
                // Very high diff: yellow→red
                int t = (d - 192) * 255 / 63;
                r_c = 255; g_c = 255 - t; b_c = 0;
            }
            
            for (int dy = 0; dy < upscale; dy++) {
                for (int dx = 0; dx < upscale; dx++) {
                    int pi = ((y * upscale + dy) * uw + (x * upscale + dx)) * 3;
                    rgb[pi] = r_c;
                    rgb[pi+1] = g_c;
                    rgb[pi+2] = b_c;
                }
            }
        }
    }
    
    stbi_write_png(path, uw, uh, 3, rgb, uw * 3);
    free(rgb);
}

// Also write a combined 3-panel image: our | heatmap | stb
static void write_combined_png(const char *path, const HeatmapResult &hr, int upscale) {
    int panel_h = hr.diff_h * upscale;
    int panel_w = hr.diff_w * upscale;
    int gap = 4 * upscale;
    int total_w = panel_w * 3 + gap * 2;
    int total_h = panel_h;
    
    uint8_t *rgb = (uint8_t*)calloc(total_w * total_h * 3, 1);
    
    // Panel 1: our coverage (black on white, inverted)
    // We need to reconstruct our coverage from the diff coordinates...
    // Actually let's just use the raw diff data with overlays
    
    // For simplicity, write 3 panels:
    // Left: our coverage (inverted), Center: heatmap, Right: stb coverage (inverted)
    // But we don't have the aligned coverages easily here.
    // Let's just write the heatmap alone for now, and a separate "our + heatmap + stb" later.
    
    // Just write the heatmap panel
    write_heatmap_png(path, hr, upscale, nullptr, 0, 0, 0, nullptr, 0, 0);
}

int main() {
    const char *outdir = "/tmp/ttf-almanach/images";
    int px = 64, aa = 8, upscale = 8;
    
    size_t fl;
    uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF();
    cf->font.parse(fd, fl);
    cf->compile_all();
    
    stbtt_fontinfo stb;
    stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int stb_ascent, stb_desc, stb_lg;
    stbtt_GetFontVMetrics(&stb, &stb_ascent, &stb_desc, &stb_lg);
    float stb_asc_px = stb_ascent * stb_scale;
    
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50, "O"}, {37, "B"}, {19, "zero"}, {44, "I"}, {57, "V"}, {101, "e"},
    };
    
    for (auto &g : glyphs) {
        auto hr = compute_heatmap(cf, &stb, stb_scale, stb_asc_px, g.gid, px, aa);
        
        char path[512];
        snprintf(path, sizeof(path), "%s/heatmap-%s.png", outdir, g.name);
        write_heatmap_png(path, hr, upscale, hr.our_cov, hr.our_w, hr.our_h, hr.our_w,
            hr.stb_cov, hr.stb_w, hr.stb_h);
        
        printf("%s: diff=%dx%d mean=%.1f max=%.0f pct_nonzero=%.1f%%\n",
            g.name, hr.diff_w, hr.diff_h, hr.mean_diff, hr.max_diff, hr.pct_nonzero);
        
        free(hr.our_cov);
        stbtt_FreeBitmap(hr.stb_cov, nullptr);
        free(hr.diff);
    }
    
    // Also create a composite with all 6 heatmaps in a grid for the almanach page
    // 2 columns × 3 rows, fitting in 384px
    int cols = 2, rows = 3;
    int cell_w = (384 - 8) / cols;  // 188px each
    // Reload first to get dimensions
    // Actually, let me compute a grid image from the already-written heatmap PNGs
    // Simpler: use stb_image to load them back
    
    // Skip the grid for now — we'll use individual heatmap images in the almanach
    
    delete cf;
    free(fd);
    return 0;
}

// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap-gray2 ttmp/.../scripts/24-gen-heatmap-grid-gray.cpp -lm && /tmp/gen-heatmap-gray2

// Generate grayscale heatmap grid — fixed: mask pixels where neither renderer has coverage
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen-heatmap-gray2 /tmp/gen-heatmap-gray2.cpp -lm && /tmp/gen-heatmap-gray2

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
    uint8_t *our_cov; int our_w, our_h, our_xoff, our_yoff;
    uint8_t *stb_cov; int stb_w, stb_h, stb_xoff, stb_yoff_cell;
    uint8_t *diff; uint8_t *body_mask; int diff_w, diff_h;
    double mean_diff, pct_nonzero;
    int total_px, nonzero_px;
};

static AlignedDiff compute_aligned(CF *cf, stbtt_fontinfo *stb, float stb_scale, float stb_asc_px,
    uint16_t gid, int px, int aa) {
    AlignedDiff r = {};
    uint8_t our_buf[256*256] = {};
    CoverageMask m{our_buf, 256};
    cf->execute_and_rasterize(gid, px, aa, m, r.our_xoff, r.our_yoff, r.our_w, r.our_h);
    r.our_cov = (uint8_t*)malloc(r.our_w * r.our_h);
    for (int y = 0; y < r.our_h; y++)
        for (int x = 0; x < r.our_w; x++)
            r.our_cov[y * r.our_w + x] = our_buf[y * m.stride + x];
    int stb_yoff_raw;
    r.stb_cov = stbtt_GetGlyphBitmap(stb, stb_scale, stb_scale, gid,
        &r.stb_w, &r.stb_h, &r.stb_xoff, &stb_yoff_raw);
    r.stb_yoff_cell = (int)(stb_yoff_raw + stb_asc_px);
    int x0 = std::min(r.our_xoff, r.stb_xoff);
    int y0 = std::min(r.our_yoff, r.stb_yoff_cell);
    int x1 = std::max(r.our_xoff + r.our_w, r.stb_xoff + r.stb_w);
    int y1 = std::max(r.our_yoff + r.our_h, r.stb_yoff_cell + r.stb_h);
    r.diff_w = x1 - x0 + 2; r.diff_h = y1 - y0 + 2;
    if (r.diff_w > 256) r.diff_w = 256; if (r.diff_h > 256) r.diff_h = 256;
    r.diff = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    r.body_mask = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    long long sum = 0; int nz = 0, total = 0;
    for (int y = 0; y < r.diff_h; y++) {
        for (int x = 0; x < r.diff_w; x++) {
            int cx = x0 + x, cy = y0 + y;
            int ox = cx - r.our_xoff, oy = cy - r.our_yoff;
            uint8_t ov = (ox>=0&&ox<r.our_w&&oy>=0&&oy<r.our_h) ? r.our_cov[oy*r.our_w+ox] : 0;
            int sx = cx - r.stb_xoff, sy = cy - r.stb_yoff_cell;
            uint8_t sv = (sx>=0&&sx<r.stb_w&&sy>=0&&sy<r.stb_h) ? r.stb_cov[sy*r.stb_w+sx] : 0;
            int d = abs((int)ov - (int)sv);
            r.diff[y * r.diff_w + x] = (uint8_t)d;
            bool is_body = (ov > 0 || sv > 0);
            r.body_mask[y * r.diff_w + x] = is_body ? 255 : 0;
            if (is_body) { total++; sum += d; if (d > 0) nz++; }
        }
    }
    r.total_px = total; r.nonzero_px = nz;
    r.mean_diff = total > 0 ? (double)sum / total : 0;
    r.pct_nonzero = total > 0 ? 100.0 * nz / total : 0;
    return r;
}

static void paint_gray_heatmap(uint8_t *canvas, int canvas_w,
    int dst_x, int dst_y, int dst_w, int dst_h,
    const uint8_t *diff, const uint8_t *body_mask, int diff_w, int diff_h) {
    float scale_x = (float)dst_w / diff_w;
    float scale_y = (float)dst_h / diff_h;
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
            if (px < 0 || px >= canvas_w) continue;
            if (!is_body) {
                // Outside both glyphs — white background
                canvas[py * canvas_w + px] = 255;
            } else {
                // Body pixel: sqrt-stretched grayscale
                // dark (40) for 0 diff, bright (255) for max diff
                int v = 40 + (int)(215.0 * std::sqrt((double)d / 255.0));
                canvas[py * canvas_w + px] = (uint8_t)std::min(v, 255);
            }
        }
    }
}

int main() {
    const char *outdir = "/tmp/ttf-almanach/images";
    int px = 64, aa = 8;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
    float stb_asc_px = sa * stb_scale;
    
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50, "O"}, {37, "B"}, {19, "0"}, {44, "I"}, {57, "V"}, {101, "e"},
    };
    AlignedDiff diffs[6];
    for (int i = 0; i < 6; i++)
        diffs[i] = compute_aligned(cf, &stb, stb_scale, stb_asc_px, glyphs[i].gid, px, aa);
    
    int cols = 2, rows = 3, margin = 6, border = 2;
    int cell_w = (384 - margin * (cols + 1)) / cols;
    int cell_h = 160;
    int grid_w = 384, grid_h = margin + rows * (cell_h + margin);
    uint8_t *gray = (uint8_t*)malloc(grid_w * grid_h);
    memset(gray, 255, grid_w * grid_h);
    
    for (int i = 0; i < 6; i++) {
        int col = i % cols, row = i / cols;
        int cx = margin + col * (cell_w + margin);
        int cy = margin + row * (cell_h + margin);
        for (int x = cx; x < cx + cell_w && x < grid_w; x++)
            for (int b = 0; b < border; b++) {
                if (cy+b < grid_h) gray[(cy+b)*grid_w+x] = 0;
                if (cy+cell_h-1-b >= 0 && cy+cell_h-1-b < grid_h) gray[(cy+cell_h-1-b)*grid_w+x] = 0;
            }
        for (int y = cy; y < cy + cell_h && y < grid_h; y++)
            for (int b = 0; b < border; b++) {
                if (cx+b < grid_w) gray[y*grid_w+cx+b] = 0;
                if (cx+cell_w-1-b < grid_w) gray[y*grid_w+cx+cell_w-1-b] = 0;
            }
        paint_gray_heatmap(gray, grid_w,
            cx + border, cy + border, cell_w - 2*border, cell_h - 2*border,
            diffs[i].diff, diffs[i].body_mask, diffs[i].diff_w, diffs[i].diff_h);
        printf("%s: mean=%.1f pct_nonzero=%.1f%% (%d/%d body px)\n",
            glyphs[i].name, diffs[i].mean_diff, diffs[i].pct_nonzero,
            diffs[i].nonzero_px, diffs[i].total_px);
    }
    
    char path[512];
    snprintf(path, sizeof(path), "%s/heatmap-grid-gray.png", outdir);
    uint8_t *rgb = (uint8_t*)malloc(grid_w * grid_h * 3);
    for (int i = 0; i < grid_w * grid_h; i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=gray[i];
    stbi_write_png(path, grid_w, grid_h, 3, rgb, grid_w * 3);
    printf("Wrote %s (%dx%d)\n", path, grid_w, grid_h);
    
    for (int i = 0; i < 6; i++) { free(diffs[i].our_cov); free(diffs[i].diff); free(diffs[i].body_mask); stbtt_FreeBitmap(diffs[i].stb_cov, nullptr); }
    free(gray); free(rgb); delete cf; free(fd);
    return 0;
}

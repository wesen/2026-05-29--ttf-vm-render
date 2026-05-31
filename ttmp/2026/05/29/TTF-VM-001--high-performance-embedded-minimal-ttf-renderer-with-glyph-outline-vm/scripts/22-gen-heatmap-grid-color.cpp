// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -o /tmp/gen-heatmap-grid ttmp/.../scripts/22-gen-heatmap-grid-color.cpp -lm && /tmp/gen-heatmap-grid

// Generate a 2x3 grid of heatmap images fitting 384px thermal paper width
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -o /tmp/gen-heatmap-grid /tmp/gen-heatmap-grid.cpp -lm && /tmp/gen-heatmap-grid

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

struct AlignedDiff {
    uint8_t *our_cov; int our_w, our_h, our_xoff, our_yoff;
    uint8_t *stb_cov; int stb_w, stb_h, stb_xoff;
    int stb_yoff_cell;
    uint8_t *diff; int diff_w, diff_h;
    double mean_diff, pct_nonzero;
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
    
    r.stb_cov = stbtt_GetGlyphBitmap(stb, stb_scale, stb_scale, gid,
        &r.stb_w, &r.stb_h, &r.stb_xoff, &(int&)r.stb_yoff_cell);
    // Fix: stb yoff is from baseline, need cell-relative
    int stb_yoff_raw;
    r.stb_cov = stbtt_GetGlyphBitmap(stb, stb_scale, stb_scale, gid,
        &r.stb_w, &r.stb_h, &r.stb_xoff, &stb_yoff_raw);
    r.stb_yoff_cell = (int)(stb_yoff_raw + stb_asc_px);
    
    int x0 = std::min(r.our_xoff, r.stb_xoff);
    int y0 = std::min(r.our_yoff, r.stb_yoff_cell);
    int x1 = std::max(r.our_xoff + r.our_w, r.stb_xoff + r.stb_w);
    int y1 = std::max(r.our_yoff + r.our_h, r.stb_yoff_cell + r.stb_h);
    r.diff_w = x1 - x0 + 2;
    r.diff_h = y1 - y0 + 2;
    if (r.diff_w > 256) r.diff_w = 256;
    if (r.diff_h > 256) r.diff_h = 256;
    r.diff = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    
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
            if (ov > 0 || sv > 0) { total++; sum += d; if (d > 0) nz++; }
        }
    }
    r.mean_diff = total > 0 ? (double)sum / total : 0;
    r.pct_nonzero = total > 0 ? 100.0 * nz / total : 0;
    return r;
}

// Write one glyph's heatmap into a region of an RGB canvas
static void paint_heatmap(uint8_t *canvas, int canvas_w, int canvas_h,
    int dst_x, int dst_y, int dst_w, int dst_h,
    const uint8_t *diff, int diff_w, int diff_h) {
    // Scale diff to fit dst_w × dst_h, maintaining aspect ratio
    float scale_x = (float)dst_w / diff_w;
    float scale_y = (float)dst_h / diff_h;
    float scale = std::min(scale_x, scale_y);
    int rw = (int)(diff_w * scale);
    int rh = (int)(diff_h * scale);
    int ox = dst_x + (dst_w - rw) / 2;
    int oy = dst_y + (dst_h - rh) / 2;
    
    for (int y = 0; y < rh; y++) {
        int sy = (int)((float)y / scale);
        if (sy >= diff_h) sy = diff_h - 1;
        for (int x = 0; x < rw; x++) {
            int sx = (int)((float)x / scale);
            if (sx >= diff_w) sx = diff_w - 1;
            int d = diff[sy * diff_w + sx];
            
            int r = 0, g = 0, b = 0;
            if (d == 0) { r = 15; g = 15; b = 15; }
            else if (d < 32) { r = 0; g = 0; b = 64 + d * 6; }
            else if (d < 96) { int t = (d-32)*255/64; r=0; g=t; b=255-t; }
            else if (d < 192) { int t = (d-96)*255/96; r=t; g=255; b=0; }
            else { int t = (d-192)*255/63; r=255; g=255-t; b=0; }
            
            int px = ox + x, py = oy + y;
            if (px >= 0 && px < canvas_w && py >= 0 && py < canvas_h) {
                canvas[(py * canvas_w + px) * 3 + 0] = r;
                canvas[(py * canvas_w + px) * 3 + 1] = g;
                canvas[(py * canvas_w + px) * 3 + 2] = b;
            }
        }
    }
}

int main() {
    const char *outdir = "/tmp/ttf-almanach/images";
    int px = 64, aa = 8;
    
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    stbtt_fontinfo stb;
    stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
    float stb_asc_px = sa * stb_scale;
    
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50, "O"}, {37, "B"}, {19, "0"}, {44, "I"}, {57, "V"}, {101, "e"},
    };
    
    // Compute all aligned diffs
    AlignedDiff diffs[6];
    for (int i = 0; i < 6; i++)
        diffs[i] = compute_aligned(cf, &stb, stb_scale, stb_asc_px, glyphs[i].gid, px, aa);
    
    // Create 2×3 grid at 384px wide
    int cols = 2, rows = 3;
    int margin = 4;
    int label_h = 14;  // space for label text
    int cell_w = (384 - margin * (cols + 1)) / cols;  // ~188px
    int cell_h = 120;
    int grid_w = 384;
    int grid_h = margin + rows * (cell_h + label_h + margin);
    
    uint8_t *canvas = (uint8_t*)calloc(grid_w * grid_h * 3, 1);
    // White background
    for (int i = 0; i < grid_w * grid_h; i++) {
        canvas[i*3] = 255; canvas[i*3+1] = 255; canvas[i*3+2] = 255;
    }
    
    for (int i = 0; i < 6; i++) {
        int col = i % cols, row = i / cols;
        int cx = margin + col * (cell_w + margin);
        int cy = margin + row * (cell_h + label_h + margin);
        
        // Paint heatmap in the cell area (below the label)
        paint_heatmap(canvas, grid_w, grid_h,
            cx, cy + label_h, cell_w, cell_h - label_h,
            diffs[i].diff, diffs[i].diff_w, diffs[i].diff_h);
        
        // Black border around cell
        for (int x = cx; x < cx + cell_w && x < grid_w; x++) {
            if (cy < grid_h) { canvas[(cy*grid_w+x)*3]=0; canvas[(cy*grid_w+x)*3+1]=0; canvas[(cy*grid_w+x)*3+2]=0; }
            int by = cy + cell_h - 1;
            if (by < grid_h) { canvas[(by*grid_w+x)*3]=0; canvas[(by*grid_w+x)*3+1]=0; canvas[(by*grid_w+x)*3+2]=0; }
        }
        for (int y = cy; y < cy + cell_h && y < grid_h; y++) {
            if (cx < grid_w) { canvas[(y*grid_w+cx)*3]=0; canvas[(y*grid_w+cx)*3+1]=0; canvas[(y*grid_w+cx)*3+2]=0; }
            int bx = cx + cell_w - 1;
            if (bx < grid_w) { canvas[(y*grid_w+bx)*3]=0; canvas[(y*grid_w+bx)*3+1]=0; canvas[(y*grid_w+bx)*3+2]=0; }
        }
        
        printf("%s: mean=%.1f pct_nonzero=%.1f%%\n", glyphs[i].name, diffs[i].mean_diff, diffs[i].pct_nonzero);
    }
    
    char path[512];
    snprintf(path, sizeof(path), "%s/heatmap-grid.png", outdir);
    stbi_write_png(path, grid_w, grid_h, 3, canvas, grid_w * 3);
    printf("Wrote %s (%dx%d)\n", path, grid_w, grid_h);
    
    for (int i = 0; i < 6; i++) {
        free(diffs[i].our_cov); free(diffs[i].diff);
        stbtt_FreeBitmap(diffs[i].stb_cov, nullptr);
    }
    free(canvas); delete cf; free(fd);
    return 0;
}

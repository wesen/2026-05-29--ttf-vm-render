// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/precision-render ttmp/.../scripts/32-precision-render.cpp -lm && /tmp/precision-render

#include <string>
// Compare rendering precision: 26.6 at target size vs supersampled (4× size, downscale)
// This simulates what 28.8 or higher precision would look like
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/precision-render /tmp/precision-render.cpp -lm && /tmp/precision-render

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
    uint8_t *diff; uint8_t *body_mask; int diff_w, diff_h;
    double mean_diff, max_diff, pct_nonzero;
    int total_px, nonzero_px;
};

static AlignedDiff compute_diff(const uint8_t *a, int aw, int ah, int ax, int ay, int as,
                                const uint8_t *b, int bw, int bh, int bx, int by, int bs) {
    AlignedDiff r = {};
    int x0 = std::min(ax, bx), y0 = std::min(ay, by);
    int x1 = std::max(ax+aw, bx+bw), y1 = std::max(ay+ah, by+bh);
    r.diff_w = x1-x0+2; r.diff_h = y1-y0+2;
    if (r.diff_w > 512) r.diff_w = 512; if (r.diff_h > 512) r.diff_h = 512;
    r.diff = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    r.body_mask = (uint8_t*)calloc(r.diff_w * r.diff_h, 1);
    long long sum=0; int nz=0, total=0, max_d=0;
    for (int y = 0; y < r.diff_h; y++) {
        for (int x = 0; x < r.diff_w; x++) {
            int cx=x0+x, cy=y0+y;
            int axi=cx-ax, ayi=cy-ay;
            uint8_t av = (axi>=0&&axi<aw&&ayi>=0&&ayi<ah) ? a[ayi*as+axi] : 0;
            int bxi=cx-bx, byi=cy-by;
            uint8_t bv = (bxi>=0&&bxi<bw&&byi>=0&&byi<bh) ? b[byi*bs+bxi] : 0;
            int d = abs((int)av-(int)bv);
            r.diff[y*r.diff_w+x] = (uint8_t)d;
            bool is_body = (av>0||bv>0);
            r.body_mask[y*r.diff_w+x] = is_body ? 255 : 0;
            if (is_body) { total++; sum+=d; if(d>0)nz++; if(d>max_d)max_d=d; }
        }
    }
    r.total_px=total; r.nonzero_px=nz;
    r.mean_diff = total>0 ? (double)sum/total : 0;
    r.max_diff = max_d;
    r.pct_nonzero = total>0 ? 100.0*nz/total : 0;
    return r;
}

// Downscale coverage by factor (average blocks)
static uint8_t* downscale_cov(const uint8_t *src, int sw, int sh, int sstride, int factor,
    int &out_w, int &out_h, int &out_x, int &out_y, int in_x, int in_y) {
    out_w = (sw + factor - 1) / factor;
    out_h = (sh + factor - 1) / factor;
    out_x = in_x / factor;  // approximate
    out_y = in_y / factor;
    uint8_t *dst = (uint8_t*)calloc(out_w * out_h, 1);
    for (int y = 0; y < out_h; y++) {
        for (int x = 0; x < out_w; x++) {
            int sum = 0, count = 0;
            for (int dy = 0; dy < factor; dy++) {
                for (int dx = 0; dx < factor; dx++) {
                    int sy = y*factor+dy, sx = x*factor+dx;
                    if (sy < sh && sx < sw) { sum += src[sy*sstride+sx]; count++; }
                }
            }
            dst[y*out_w+x] = (uint8_t)(count > 0 ? sum/count : 0);
        }
    }
    return dst;
}

static void paint_cell(uint8_t *canvas, int canvas_w, int canvas_h,
    int dst_x, int dst_y, int dst_w, int dst_h,
    const uint8_t *diff, const uint8_t *body_mask, int diff_w, int diff_h) {
    float scale_x = (float)dst_w/diff_w, scale_y = (float)dst_h/diff_h;
    float scale = std::min(scale_x, scale_y);
    int rw=(int)(diff_w*scale), rh=(int)(diff_h*scale);
    int ox=dst_x+(dst_w-rw)/2, oy=dst_y+(dst_h-rh)/2;
    for (int y=0; y<rh; y++) {
        int sy=std::min((int)((float)y/scale), diff_h-1);
        for (int x=0; x<rw; x++) {
            int sx=std::min((int)((float)x/scale), diff_w-1);
            bool is_body = body_mask[sy*diff_w+sx]>0;
            int d = diff[sy*diff_w+sx];
            int px=ox+x, py=oy+y;
            if (px<0||px>=canvas_w||py<0||py>=canvas_h) continue;
            if (!is_body) canvas[py*canvas_w+px]=255;
            else { int v=40+(int)(215.0*std::sqrt((double)d/255.0)); canvas[py*canvas_w+px]=(uint8_t)std::min(v,255); }
        }
    }
}

static void draw_border(uint8_t *canvas, int cw, int ch, int cx, int cy, int cellw, int cellh, int bw) {
    for (int x=cx;x<cx+cellw&&x<cw;x++) for(int b=0;b<bw;b++) {
        if(cy+b<ch) canvas[(cy+b)*cw+x]=0;
        if(cy+cellh-1-b>=0&&cy+cellh-1-b<ch) canvas[(cy+cellh-1-b)*cw+x]=0;
    }
    for (int y=cy;y<cy+cellh&&y<ch;y++) for(int b=0;b<bw;b++) {
        if(cx+b<cw) canvas[y*cw+cx+b]=0;
        if(cx+cellw-1-b<cw) canvas[y*cw+cx+cellw-1-b]=0;
    }
}

static void write_gray_png(const char *path, const uint8_t *gray, int w, int h) {
    uint8_t *rgb=(uint8_t*)malloc(w*h*3);
    for(int i=0;i<w*h;i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=gray[i];
    stbi_write_png(path,w,h,3,rgb,w*3); free(rgb);
}

int main() {
    const char *outdir = "/tmp/ttf-almanach/images";
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    
    // Compare at 24px: 26.6 vs stb (float) vs supersampled (4×26.6 downscale)
    // The supersampled render simulates higher precision
    int target_px = 24, aa = 8, ss_factor = 4;
    uint16_t test_gids[] = {50, 37, 19, 44, 57, 101}; // O B 0 I V e
    const char *test_names[] = {"O", "B", "0", "I", "V", "e"};
    
    printf("=== Precision comparison at %dpx ===\n", target_px);
    printf("%-6s %-20s %-12s %-12s %-12s\n", "Glyph", "Variant", "MeanDiff", "MaxDiff", "PctNZ");
    printf("%s\n", std::string(68, '-').c_str());
    
    int cols=3, rows=2, margin=6, border=2;
    int cell_w=(384-margin*(cols+1))/cols, cell_h=160;
    int grid_w=384, grid_h=margin+rows*(cell_h+margin);
    uint8_t *grid=(uint8_t*)malloc(grid_w*grid_h);
    memset(grid, 255, grid_w*grid_h);
    
    for (int i = 0; i < 6; i++) {
        uint16_t gid = test_gids[i];
        
        // 1. Our 26.6 at target_px
        uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
        memset(our_buf, 0, 256*256);
        int ox, oy, ow, oh;
        cf->execute_and_rasterize(gid, target_px, aa, m, ox, oy, ow, oh);
        
        // 2. stb (float reference) at target_px
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)target_px);
        int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
        float stb_asc_px = sa * stb_scale;
        int sw,sh,sxoff,syoff;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, gid, &sw, &sh, &sxoff, &syoff);
        int stb_yoff_cell = (int)(syoff + stb_asc_px);
        
        // 3. Our 26.6 at 4× size, downscaled to target_px
        int ss_px = target_px * ss_factor;
        uint8_t ss_buf[512*512]; CoverageMask ssm{ss_buf, 512};
        memset(ss_buf, 0, 512*512);
        int ss_ox, ss_oy, ss_ow, ss_oh;
        cf->execute_and_rasterize(gid, ss_px, aa, ssm, ss_ox, ss_oy, ss_ow, ss_oh);
        int ds_w, ds_h, ds_x, ds_y;
        uint8_t *ds_bmp = downscale_cov(ss_buf, ss_ow, ss_oh, ssm.stride, ss_factor, ds_w, ds_h, ds_x, ds_y, ss_ox, ss_oy);
        
        // Diff: our vs stb
        auto d_stb = compute_diff(our_buf, ow, oh, ox, oy, m.stride,
                                   stb_bmp, sw, sh, sxoff, stb_yoff_cell, sw);
        printf("%-6s %-20s %-12.1f %-12.0f %-12.1f\n",
            test_names[i], "26.6 vs stb", d_stb.mean_diff, d_stb.max_diff, d_stb.pct_nonzero);
        
        // Diff: supersampled vs stb
        auto d_ss = compute_diff(ds_bmp, ds_w, ds_h, ds_x, ds_y, ds_w,
                                  stb_bmp, sw, sh, sxoff, stb_yoff_cell, sw);
        printf("%-6s %-20s %-12.1f %-12.0f %-12.1f\n",
            test_names[i], "4xSS vs stb", d_ss.mean_diff, d_ss.max_diff, d_ss.pct_nonzero);
        
        // Paint the supersampled diff into the grid
        int col=i%cols, row=i/cols;
        int cx=margin+col*(cell_w+margin), cy=margin+row*(cell_h+margin);
        draw_border(grid, grid_w, grid_h, cx, cy, cell_w, cell_h, border);
        paint_cell(grid, grid_w, grid_h, cx+border, cy+border, cell_w-2*border, cell_h-2*border,
            d_ss.diff, d_ss.body_mask, d_ss.diff_w, d_ss.diff_h);
        
        free(d_stb.diff); free(d_stb.body_mask);
        free(d_ss.diff); free(d_ss.body_mask);
        free(ds_bmp); stbtt_FreeBitmap(stb_bmp, nullptr);
    }
    
    char path[512];
    snprintf(path, sizeof(path), "%s/heatmap-precision-24px.png", outdir);
    write_gray_png(path, grid, grid_w, grid_h);
    printf("\nWrote %s (%dx%d)\n", path, grid_w, grid_h);
    free(grid);
    
    delete cf; free(fd);
    return 0;
}

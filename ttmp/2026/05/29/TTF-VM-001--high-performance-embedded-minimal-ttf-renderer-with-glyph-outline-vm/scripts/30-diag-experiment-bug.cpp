// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/diag-experiment-bug ttmp/.../scripts/30-diag-experiment-bug.cpp -lm && /tmp/diag-experiment-bug

// Quick check: reproduce the 100% nonzero bug in the experiment script
#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <algorithm>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    int aa = 8, px = 64;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    
    // Our render
    uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
    memset(our_buf, 0, 256*256);
    int ox, oy, ow, oh;
    cf->execute_and_rasterize(50, px, aa, m, ox, oy, ow, oh);
    printf("Our: off=(%d,%d) size=%dx%d stride=%d\n", ox, oy, ow, oh, m.stride);
    
    // stb render  
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
    float stb_asc_px = sa * stb_scale;
    int sw, sh, sxoff, syoff;
    uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, 50, &sw, &sh, &sxoff, &syoff);
    int stb_yoff_cell = (int)(syoff + stb_asc_px);
    printf("stb: off=(%d,%d) size=%dx%d (raw_yoff=%d asc_px=%.1f)\n", sxoff, stb_yoff_cell, sw, sh, syoff, stb_asc_px);
    
    // Now do what compute_diff_aligned does: copy with re-stride
    uint8_t *a_cov = (uint8_t*)malloc(ow * oh);
    for (int y = 0; y < oh; y++)
        for (int x = 0; x < ow; x++)
            a_cov[y * ow + x] = our_buf[y * m.stride + x];
    
    uint8_t *b_cov = (uint8_t*)malloc(sw * sh);
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            b_cov[y * sw + x] = stb_bmp[y * sw + x];
    
    // Compute diff
    int x0 = std::min(ox, sxoff), y0 = std::min(oy, stb_yoff_cell);
    int x1 = std::max(ox+ow, sxoff+sw), y1 = std::max(oy+oh, stb_yoff_cell+sh);
    int dw = x1-x0+2, dh = y1-y0+2;
    
    int total=0, nz=0; long long sum=0;
    for (int y = 0; y < dh; y++) {
        for (int x = 0; x < dw; x++) {
            int cx=x0+x, cy=y0+y;
            int ax=cx-ox, ay=cy-oy;
            uint8_t av = (ax>=0&&ax<ow&&ay>=0&&ay<oh) ? a_cov[ay*ow+ax] : 0;
            int bx=cx-sxoff, by=cy-stb_yoff_cell;
            uint8_t bv = (bx>=0&&bx<sw&&by>=0&&by<sh) ? b_cov[by*sw+bx] : 0;
            if (av>0||bv>0) { total++; int d=abs((int)av-(int)bv); sum+=d; if(d>0)nz++; }
        }
    }
    printf("Direct diff: total=%d nz=%d(%.0f%%) mean=%.1f\n", total, nz, 100.0*nz/total, (double)sum/total);
    
    // Now check: what does the experiment script's code path do differently?
    // In the experiment, render_our sets up CoverageMask with buffer 256 and then
    // the bitmap is flipped. Let me check if the flip is the issue.
    // Our render_our doesn't do the flip! execute_and_rasterize does it internally.
    // Let me check if the flip is happening...
    printf("\nOur first row: "); for(int x=0;x<std::min(ow,10);x++) printf("%d ", a_cov[0*ow+x]); printf("\n");
    printf("Our last row:  "); for(int x=0;x<std::min(ow,10);x++) printf("%d ", a_cov[(oh-1)*ow+x]); printf("\n");
    
    free(a_cov); free(b_cov); stbtt_FreeBitmap(stb_bmp, nullptr);
    delete cf; free(fd); return 0;
}

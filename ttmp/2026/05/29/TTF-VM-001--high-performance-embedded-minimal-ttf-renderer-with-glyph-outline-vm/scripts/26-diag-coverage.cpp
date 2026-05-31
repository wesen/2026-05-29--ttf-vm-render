// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/diag-coverage ttmp/.../scripts/26-diag-coverage.cpp -lm && /tmp/diag-coverage

#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    int px = 64, aa = 8;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    
    uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
    memset(our_buf, 0, sizeof(our_buf));
    int ox, oy, ow, oh;
    cf->execute_and_rasterize(50, px, aa, m, ox, oy, ow, oh);  // O
    
    printf("Our O: xoff=%d yoff=%d %dx%d\n", ox, oy, ow, oh);
    printf("Our coverage samples (first 10 px of row 20): ");
    for (int x = 0; x < 10 && x < ow; x++) printf("%d ", our_buf[20 * ow + x]);
    printf("\n");
    printf("Our coverage at center (row %d col %d): %d\n", oh/2, ow/2, our_buf[(oh/2)*ow + ow/2]);
    
    stbtt_fontinfo stb;
    stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int sw, sh, sxoff, syoff;
    uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, 50, &sw, &sh, &sxoff, &syoff);
    int sa, sd, sl; stbtt_GetFontVMetrics(&stb, &sa, &sd, &sl);
    float stb_asc_px = sa * stb_scale;
    int stb_yoff_cell = (int)(syoff + stb_asc_px);
    
    printf("stb O: xoff=%d yoff=%d (raw_yoff=%d asc_px=%.1f cell_yoff=%d) %dx%d\n", 
        sxoff, stb_yoff_cell, syoff, stb_asc_px, stb_yoff_cell, sw, sh);
    printf("stb coverage samples (first 10 px of row 20): ");
    for (int x = 0; x < 10 && x < sw; x++) printf("%d ", stb_bmp[20 * sw + x]);
    printf("\n");
    
    // Check: are they inverted? stb gives black=0 (uncovered), white=255 (covered)?
    // Our: 0=uncovered, 255=fully covered
    // stb: should be same — 0=uncovered, 255=covered
    printf("stb center (row %d col %d): %d\n", sh/2, sw/2, stb_bmp[(sh/2)*sw + sw/2]);
    
    delete cf; free(fd); return 0;
}

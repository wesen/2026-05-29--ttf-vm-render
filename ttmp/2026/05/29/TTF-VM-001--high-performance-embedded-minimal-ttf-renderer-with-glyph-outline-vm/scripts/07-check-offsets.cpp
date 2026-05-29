// 07-check-offsets.cpp — Print Y/X offsets from both renderers for alignment debugging
// Compile: g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o check_offsets 07-check-offsets.cpp
// Usage: ./check_offsets <font.ttf> <codepoint_hex> [<codepoint_hex> ...]

#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main(int argc, char **argv) {
    size_t fl; uint8_t *fd = read_file(argv[1], fl);
    using TF = CompiledFont<2048, 4096, 2048, 4096>;
    TF *cf = new TF(); cf->font.parse(fd, fl); cf->compile_all();
    
    printf("Font ascender=%d descender=%d unitsPerEm=%u\n",
           cf->font.ascender, cf->font.descender, cf->font.units_per_em);
    
    stbtt_fontinfo sfi;
    stbtt_InitFont(&sfi, fd, 0);
    float stb_scale = stbtt_ScaleForPixelHeight(&sfi, 48.0f);
    int stb_ascent, stb_descent, stb_linegap;
    stbtt_GetFontVMetrics(&sfi, &stb_ascent, &stb_descent, &stb_linegap);
    printf("stb ascender=%d descender=%d linegap=%d scale=%f\n",
           stb_ascent, stb_descent, stb_linegap, stb_scale);
    printf("stb ascent_px=%.2f descent_px=%.2f\n",
           stb_ascent * stb_scale, stb_descent * stb_scale);
    
    for (int i = 2; i < argc; i++) {
        uint32_t cp = (uint32_t)strtol(argv[i], nullptr, 0);
        uint16_t gid = cf->font.cmap_lookup(cp);
        
        int out_x, out_y, out_w, out_h;
        uint8_t mask_px[256*256];
        CoverageMask mask; mask.pixels = mask_px; mask.stride = 256; mask.width = 256; mask.height = 256;
        memset(mask_px, 0, sizeof(mask_px));
        cf->execute_and_rasterize(gid, 48, 8, mask, out_x, out_y, out_w, out_h);
        
        int stb_gid = stbtt_FindGlyphIndex(&sfi, cp);
        int sw, sh, sx, sy;
        unsigned char *sb = stbtt_GetGlyphBitmap(&sfi, stb_scale, stb_scale, stb_gid, &sw, &sh, &sx, &sy);
        
        printf("U+%04X: our out_x=%d out_y=%d %dx%d | stb xoff=%d yoff=%d %dx%d\n",
               cp, out_x, out_y, out_w, out_h, sx, sy, sw, sh);
        if (sb) stbtt_FreeBitmap(sb, nullptr);
    }
    delete cf; free(fd);
    return 0;
}

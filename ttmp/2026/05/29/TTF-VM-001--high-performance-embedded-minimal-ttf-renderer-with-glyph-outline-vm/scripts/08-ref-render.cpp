// 08-ref-render.cpp — Reference renderer using stb_truetype for side-by-side comparison
// Compile: g++ -std=c++17 -O2 -I. ref_render.cpp -lm -o ref_render
// Usage: ./ref_render <font.ttf> <codepoint_hex> <out.pgm> [pixel_size]

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <font.ttf> <codepoint_hex> <out.pgm> [pixel_size]\n", argv[0]);
        return 1;
    }

    const char *font_path = argv[1];
    uint32_t cp = (uint32_t)strtol(argv[2], nullptr, 0);
    const char *out_path = argv[3];
    float pixel_size = argc >= 5 ? atof(argv[4]) : 48.0f;

    // Read font file
    FILE *f = fopen(font_path, "rb");
    if (!f) { perror(font_path); return 1; }
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *font_buf = (unsigned char *)malloc(fsize);
    fread(font_buf, 1, fsize, f);
    fclose(f);

    // Init stb_truetype
    stbtt_fontinfo fi;
    if (!stbtt_InitFont(&fi, font_buf, 0)) {
        fprintf(stderr, "stbtt_InitFont failed\n");
        return 1;
    }

    float scale = stbtt_ScaleForPixelHeight(&fi, pixel_size);

    // Get glyph index
    int glyph = stbtt_FindGlyphIndex(&fi, cp);
    if (glyph == 0) {
        fprintf(stderr, "Glyph not found for U+%04X\n", cp);
        return 1;
    }

    // Get bitmap
    int w, h, xoff, yoff;
    unsigned char *bitmap = stbtt_GetGlyphBitmap(&fi, scale, scale, glyph, &w, &h, &xoff, &yoff);

    if (!bitmap || w == 0 || h == 0) {
        fprintf(stderr, "Empty bitmap for U+%04X\n", cp);
        return 1;
    }

    fprintf(stderr, "U+%04X: glyph=%d, %dx%d at (%d,%d), scale=%f\n",
            cp, glyph, w, h, xoff, yoff, scale);

    // Write PGM (black on white for visual clarity)
    FILE *pgm = fopen(out_path, "wb");
    if (!pgm) { perror(out_path); return 1; }
    fprintf(pgm, "P5\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            // Invert: stb gives coverage (0=bg, 255=fg)
            // We want black-on-white for display
            uint8_t v = 255 - bitmap[y * w + x];
            fwrite(&v, 1, 1, pgm);
        }
    }
    fclose(pgm);

    // Also write raw coverage PGM for diff
    char raw_path[256];
    snprintf(raw_path, sizeof(raw_path), "%s.raw.pgm", out_path);
    pgm = fopen(raw_path, "wb");
    fprintf(pgm, "P5\n%d %d\n255\n", w, h);
    fwrite(bitmap, 1, w * h, pgm);
    fclose(pgm);

    stbtt_FreeBitmap(bitmap, nullptr);
    free(font_buf);
    return 0;
}

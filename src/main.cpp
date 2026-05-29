// main.cpp — Test program: render glyphs from a TTF file to PGM images
#include "render.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;

// Write a coverage mask to a PGM (portable graymap) file
static void write_pgm(const char *filename, const CoverageMask &mask) {
    FILE *f = fopen(filename, "wb");
    if (!f) { perror("fopen"); return; }
    fprintf(f, "P5\n%d %d\n255\n", mask.width, mask.height);
    for (int y = 0; y < mask.height; y++) {
        fwrite(mask.pixels + y * mask.stride, 1, mask.width, f);
    }
    fclose(f);
    printf("Wrote %s (%dx%d)\n", filename, mask.width, mask.height);
}

// Read a file into a malloc'd buffer
static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return nullptr; }
    fseek(f, 0, SEEK_END);
    out_len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len);
    if (!buf) { fclose(f); return nullptr; }
    size_t read = fread(buf, 1, out_len, f);
    fclose(f);
    if (read != out_len) { free(buf); return nullptr; }
    return buf;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <font.ttf> [codepoint ...]\n", argv[0]);
        fprintf(stderr, "  Renders glyph(s) to PGM images.\n");
        fprintf(stderr, "  Default: renders 'A' (U+0041) at 32px\n");
        return 1;
    }

    const char *font_path = argv[1];

    size_t font_len;
    uint8_t *font_data = read_file(font_path, font_len);
    if (!font_data) {
        fprintf(stderr, "Failed to read %s\n", font_path);
        return 1;
    }

    // Allocate compiled font on the heap (it's ~256MB for 65536 glyphs × 4KB bytecode)
    // For testing, use a smaller glyph count
    using TestFont = CompiledFont<2048, 4096, 2048, 4096>;
    TestFont *cfont_ptr = new TestFont();
    TestFont &cfont = *cfont_ptr;

    int rc = cfont.font.parse(font_data, font_len);
    if (rc < 0) {
        fprintf(stderr, "Failed to parse font (rc=%d)\n", rc);
        delete cfont_ptr;
        free(font_data);
        return 1;
    }

    printf("Font parsed: %u glyphs, unitsPerEm=%u\n",
           cfont.font.num_glyphs, cfont.font.units_per_em);

    rc = cfont.compile_all();
    if (rc < 0) {
        fprintf(stderr, "Compile failed (rc=%d)\n", rc);
        delete cfont_ptr;
        free(font_data);
        return 1;
    }

    printf("Compiled %u glyphs\n", cfont.num_compiled);

    // Determine which codepoints to render
    uint32_t codepoints[64];
    int n_cp = 0;

    if (argc >= 3) {
        for (int i = 2; i < argc && n_cp < 64; i++) {
            codepoints[n_cp++] = (uint32_t)strtol(argv[i], nullptr, 0);
        }
    } else {
        // Default: render 'A'
        codepoints[n_cp++] = 0x41;
    }

    int pixel_size = 32;
    int aa_level = 4;

    // Coverage mask buffer (256x256 max)
    uint8_t mask_pixels[256 * 256];

    for (int i = 0; i < n_cp; i++) {
        uint32_t cp = codepoints[i];
        uint16_t gid = cfont.font.cmap_lookup(cp);

        printf("U+%04X → glyph %u: ", cp, gid);

        if (gid == 0) {
            printf("not found\n");
            continue;
        }

        CoverageMask mask;
        mask.pixels = mask_pixels;
        mask.stride = 256;
        mask.width = 256;
        mask.height = 256;
        memset(mask_pixels, 0, sizeof(mask_pixels));

        int out_x, out_y, out_w, out_h;
        rc = cfont.render_char(cp, pixel_size, aa_level,
                                mask, out_x, out_y, out_w, out_h);

        if (rc < 0) {
            printf("render failed (rc=%d)\n", rc);
            continue;
        }

        printf("bbox=(%d,%d %dx%d)\n", out_x, out_y, out_w, out_h);

        // Print some bytecode stats
        if (gid < cfont.num_compiled && cfont.glyphs[gid].valid) {
            printf("  bytecode: %zu bytes, advance=%d\n",
                   cfont.glyphs[gid].bytecode_len,
                   cfont.glyphs[gid].advance);
        }

        if (out_w > 0 && out_h > 0) {
            char filename[128];
            snprintf(filename, sizeof(filename), "glyph_U%04X.pgm", cp);
            write_pgm(filename, mask);
        }
    }

    delete cfont_ptr;
    free(font_data);
    return 0;
}

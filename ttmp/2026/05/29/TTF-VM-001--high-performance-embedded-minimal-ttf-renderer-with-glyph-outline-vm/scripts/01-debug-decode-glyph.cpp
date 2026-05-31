// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -fno-exceptions -fno-rtti -o /tmp/01-debug-decode-glyph ttmp/.../scripts/01-debug-decode-glyph.cpp -lm && /tmp/01-debug-decode-glyph

// Debug decoder: byte-by-byte trace for a single glyph
#include "ttf_parse.h"
#include "ttf_cmap.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); if (!f) return nullptr;
    fseek(f, 0, SEEK_END); out_len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len);
    fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Usage: %s font.ttf glyph_id\n", argv[0]); return 1; }
    size_t fl; auto *fd = read_file(argv[1], fl);
    if (!fd) return 1;
    int glyph_id = atoi(argv[2]);

    TTFont font;
    font.parse(fd, fl);

    uint32_t offset, length;
    if (!font.glyph_offset(glyph_id, offset, length)) {
        printf("Glyph %d: empty or not found\n", glyph_id);
        return 0;
    }

    const uint8_t *p = font.glyf + offset;
    const uint8_t *start = p;

    printf("Glyph %d at glyf+%u, %u bytes\n", glyph_id, offset, length);
    printf("Raw hex: ");
    for (uint32_t i = 0; i < length; i++) printf("%02x", start[i]);
    printf("\n\n");

    int16_t nc = read_i16(p); p += 2;
    int16_t xmin = read_i16(p); p += 2;
    int16_t ymin = read_i16(p); p += 2;
    int16_t xmax = read_i16(p); p += 2;
    int16_t ymax = read_i16(p); p += 2;
    printf("[%zu] n_contours=%d bbox=(%d,%d,%d,%d)\n", p-start-10, nc, xmin,ymin,xmax,ymax);

    if (nc <= 0) { printf("Compound or empty\n"); return 0; }

    // endPts
    uint16_t end_pts[64];
    int total_points = 0;
    for (int i = 0; i < nc; i++) {
        end_pts[i] = read_u16(p); p += 2;
        if (end_pts[i]+1 > total_points) total_points = end_pts[i]+1;
        printf("[%zu] endPts[%d]=%u\n", p-start-2, i, end_pts[i]);
    }
    printf("total_points=%d\n", total_points);

    // instructions
    uint16_t il = read_u16(p); p += 2;
    printf("[%zu] instructionLength=%u\n", p-start-2, il);
    printf("[%zu] instruction bytes:", p-start);
    for (uint16_t i = 0; i < il; i++) { printf(" %02x", *p); p++; }
    printf("\n");

    // flags
    printf("[%zu] Reading flags:\n", p-start);
    uint8_t flags[1024];
    int fi = 0;
    while (fi < total_points) {
        size_t fpos = p - start;
        uint8_t f = *p++;
        flags[fi++] = f;
        printf("  flag[%d] @%zu = 0x%02x", fi-1, fpos, f);
        if (f & 0x80) {
            uint8_t rep = *p++;
            printf(" REPEAT=%d", rep);
            while (rep-- > 0 && fi < total_points) {
                flags[fi++] = f;
            }
        }
        printf("\n");
    }
    printf("[%zu] After flags, %d points\n", p-start, fi);

    // X coordinates
    printf("[%zu] Reading X coordinates:\n", p-start);
    int32_t cx = 0;
    int32_t x[1024];
    for (int i = 0; i < total_points; i++) {
        size_t xpos = p - start;
        if (flags[i] & 0x02) {
            uint8_t d = *p++;
            cx += (flags[i] & 0x10) ? d : -d;
            printf("  x[%d] @%zu: 1-byte %s, val=%u, delta=%+d, cx=%d\n",
                   i, xpos, (flags[i]&0x10)?"pos":"neg", d,
                   (flags[i]&0x10)?(int)d:-(int)d, cx);
        } else {
            if (flags[i] & 0x10) {
                printf("  x[%d] @%zu: same, cx=%d\n", i, xpos, cx);
            } else {
                int16_t d = read_i16(p); p += 2;
                cx += d;
                printf("  x[%d] @%zu: 2-byte, val=%d, cx=%d\n", i, xpos, d, cx);
            }
        }
        x[i] = cx;
    }

    // Y coordinates
    printf("[%zu] Reading Y coordinates:\n", p-start);
    int32_t cy = 0;
    int32_t y[1024];
    for (int i = 0; i < total_points; i++) {
        size_t ypos = p - start;
        if (flags[i] & 0x04) {
            uint8_t d = *p++;
            cy += (flags[i] & 0x20) ? d : -d;
            printf("  y[%d] @%zu: 1-byte %s, val=%u, delta=%+d, cy=%d\n",
                   i, ypos, (flags[i]&0x20)?"pos":"neg", d,
                   (flags[i]&0x20)?(int)d:-(int)d, cy);
        } else {
            if (flags[i] & 0x20) {
                printf("  y[%d] @%zu: same, cy=%d\n", i, ypos, cy);
            } else {
                int16_t d = read_i16(p); p += 2;
                cy += d;
                printf("  y[%d] @%zu: 2-byte, val=%d, cy=%d\n", i, ypos, d, cy);
            }
        }
        y[i] = cy;
    }

    printf("[%zu] End of parsing, %zu bytes consumed of %u\n", p-start, (size_t)(p-start), length);

    // Print final coordinates
    printf("\nFinal coordinates:\n");
    for (int i = 0; i < total_points; i++) {
        printf("  pt[%d]: (%d, %d) oncurve=%d\n", i, x[i], y[i], flags[i]&1);
    }

    free(fd);
    return 0;
}

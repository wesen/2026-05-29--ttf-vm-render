// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/alignment-check ttmp/.../scripts/34-alignment-check.cpp -lm && /tmp/alignment-check

#include <string>
// Check if 32px has a favorable coordinate alignment
#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <initializer_list>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    int32_t fh = cf->font.ascender - cf->font.descender;
    
    printf("Scale alignment analysis (fh=%d):\n\n", fh);
    printf("%-6s %-12s %-12s %-12s %-12s\n", "Size", "Scale_26.6", "Scale_float", "Round_err", "GCD(64,scale)");
    printf("%s\n", std::string(60, '-').c_str());
    
    for (int px : {16, 20, 24, 32, 48, 64, 96, 128}) {
        double float_scale = (double)px / fh;
        int64_t scale_26_6 = ((int64_t)px * 64 * 64) / fh;
        double fp_scale = (double)scale_26_6 / 64.0;
        double err = fabs(float_scale - fp_scale) / float_scale * 100;
        // Check if scale is a multiple of common sub-pixel positions
        int gcd_val = 1;
        for (int g = 64; g >= 1; g--) { if (scale_26_6 % g == 0) { gcd_val = g; break; } }
        printf("%-6d %-12ld %-12.6f %-12.3f%% %-12d\n",
            px, scale_26_6, float_scale, err, gcd_val);
    }
    
    // Deeper: what fraction of coordinate positions are "on-grid" at each size?
    printf("\nOn-grid analysis for glyph O (gid 50):\n");
    const auto &ge = cf->glyphs[50];
    printf("  BBox: (%d,%d)-(%d,%d)\n", ge.x_min, ge.y_min, ge.x_max, ge.y_max);
    
    for (int px : {16, 20, 24, 32, 48, 64}) {
        int64_t scale = ((int64_t)px * 64 * 64) / fh;
        // Count how many of the bbox corners round to exact integer pixels
        int on_grid = 0;
        int32_t coords[] = {ge.x_min, ge.y_min, ge.x_max, ge.y_max};
        for (int16_t v : coords) {
            int64_t fp = ((int64_t)v * scale) >> 6;
            if (fp % 64 == 0) on_grid++;  // exactly on pixel boundary
        }
        printf("  %dpx: scale=%ld, on-grid corners: %d/4, sub-px residuals: (",
            px, scale, on_grid);
        for (int j = 0; j < 4; j++) {
            int64_t fp = ((int64_t)coords[j] * scale);
            int64_t frac = fp & 63;
            if (j > 0) printf(", ");
            printf("%lld/64", (long long)frac);
        }
        printf(")\n");
    }
    
    delete cf; free(fd);
    return 0;
}

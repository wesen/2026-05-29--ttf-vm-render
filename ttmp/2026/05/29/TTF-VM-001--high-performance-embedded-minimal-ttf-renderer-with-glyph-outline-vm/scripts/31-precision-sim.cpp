// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/precision-sim ttmp/.../scripts/31-precision-sim.cpp -lm && /tmp/precision-sim

// Compute coordinate quantization error at different FRAC_BITS values and pixel sizes
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/precision-sim /tmp/precision-sim.cpp -lm && /tmp/precision-sim

#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <initializer_list>
#include <string>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    size_t fl;
    uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF();
    cf->font.parse(fd, fl);
    cf->compile_all();
    
    int32_t fh = cf->font.ascender - cf->font.descender;
    printf("Font height: %d (asc=%d desc=%d)\n\n", fh, cf->font.ascender, cf->font.descender);
    
    // Scale truncation error
    printf("Scale truncation error (Go-Regular, fh=%d):\n", fh);
    printf("%-6s %-8s %-12s %-12s %-12s %-12s\n",
        "Size", "FracBits", "FloatScale", "FPScale", "Err(px/coord)", "Err%");
    printf("%s\n", std::string(68, '-').c_str());
    
    for (int px : {16, 20, 24, 32, 48, 64}) {
        for (int fb : {6, 8, 14}) {
            int64_t one = 1LL << fb;
            int64_t scale_fp = ((int64_t)px * one * one) / fh;
            double float_scale = (double)px / fh;
            double fp_scale_float = (double)scale_fp / one;
            double err = fabs(float_scale - fp_scale_float);
            double err_pct = 100.0 * err / float_scale;
            // Per-coordinate error at a typical font-unit value (1000)
            double coord_err = 1000.0 * err;
            printf("%-6d %-8d %-12.8f %-12.8f %-12.6f %-12.3f\n",
                px, fb, float_scale, fp_scale_float, coord_err, err_pct);
        }
        printf("\n");
    }
    
    // Coordinate quantization: for a range of font-unit values at 24px
    printf("\nCoordinate quantization at 24px (font-unit → pixel):\n");
    printf("%-8s %-12s %-12s %-12s %-12s %-12s\n",
        "FUnits", "Float", "26.6", "28.8", "Err26.6(px)", "Err28.8(px)");
    printf("%s\n", std::string(68, '-').c_str());
    
    int px = 24;
    double float_scale = (double)px / fh;
    int64_t scale_26_6 = ((int64_t)px * 64 * 64) / fh;
    int64_t scale_28_8 = ((int64_t)px * 256 * 256) / fh;
    int64_t scale_18_14 = ((int64_t)px * 16384 * 16384) / fh;
    
    for (int v : {1, 10, 50, 100, 200, 500, 1000, 1500, 2000}) {
        double fv = v * float_scale;
        int64_t fp26 = ((int64_t)v * scale_26_6) >> 6;
        int64_t fp28 = ((int64_t)v * scale_28_8) >> 8;
        double e26 = fabs(fv - (double)fp26 / 64.0);
        double e28 = fabs(fv - (double)fp28 / 256.0);
        printf("%-8d %-12.6f %-12ld %-12ld %-12.6f %-12.6f\n",
            v, fv, fp26, fp28, e26, e28);
    }
    
    // Key insight: what's the subpixel resolution?
    printf("\nSubpixel resolution at 24px:\n");
    printf("  26.6: 1/64 px = %.4f px  (subpixel granularity)\n", 1.0/64);
    printf("  28.8: 1/256 px = %.4f px\n", 1.0/256);
    printf("  18.14: 1/16384 px = %.6f px\n", 1.0/16384);
    printf("  Float: ~1/2^23 px = %.8f px (float32 mantissa)\n", 1.0/(1<<23));
    
    // Quantization per font-unit at 24px
    double fu_per_px_24 = (double)fh / px;
    printf("\n  %.1f font-units per pixel at 24px\n", fu_per_px_24);
    printf("  26.6: each font-unit maps to %.4f sub-pixels (1 coord = %.4f px)\n",
        64.0/fu_per_px_24, 1.0/fu_per_px_24 * 64.0 / 64.0);
    printf("  28.8: each font-unit maps to %.4f sub-pixels\n", 256.0/fu_per_px_24);
    
    delete cf;
    free(fd);
    return 0;
}

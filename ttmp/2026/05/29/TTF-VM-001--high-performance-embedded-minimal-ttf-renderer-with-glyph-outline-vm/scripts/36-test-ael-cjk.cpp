// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/test-ael-cjk ttmp/.../scripts/36-test-ael-cjk.cpp -lm && /tmp/test-ael-cjk

// Benchmark AEL vs Original with CJK font (IPA Gothic, ~6000 glyphs)
#include "rasterize.h"
#include "rasterize_ael.h"
#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>

using namespace ttfvm;
using CF = CompiledFont<65536, 8192, 4096, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

static void flip_mask(uint8_t *buf, int w, int h) {
    for (int y = 0; y < h/2; y++) {
        uint8_t *rt = buf + y*w, *rb = buf + (h-1-y)*w;
        for (int x = 0; x < w; x++) { uint8_t t=rt[x]; rt[x]=rb[x]; rb[x]=t; }
    }
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();

    printf("CJK font: %d glyphs\n\n", cf->num_compiled);

    // Edge count distribution
    int32_t font_height = cf->font.ascender - cf->font.descender;
    fixed_t scale48 = (fixed_t)(((int64_t)48 * FIXED_ONE * FIXED_ONE) / font_height);

    long long total_edges = 0;
    int max_edges = 0, glyph_count = 0;
    int hist[8] = {};  // 0-10, 10-25, 25-50, 50-100, 100-200, 200-400, 400-800, 800+

    for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
        if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
        EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
        vm.reset(); vm.scale=scale48; vm.pen.x=0; vm.pen.y=0;
        vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
        vm.execute(cf->glyphs[gid].bytecode);
        if (eb.count > 0) {
            total_edges += eb.count;
            if (eb.count > max_edges) max_edges = eb.count;
            glyph_count++;
            int b = (eb.count < 10) ? 0 : (eb.count < 25) ? 1 : (eb.count < 50) ? 2 :
                    (eb.count < 100) ? 3 : (eb.count < 200) ? 4 : (eb.count < 400) ? 5 :
                    (eb.count < 800) ? 6 : 7;
            hist[b]++;
        }
    }
    double avg_edges = glyph_count > 0 ? (double)total_edges / glyph_count : 0;

    printf("Edge distribution at 48px:\n");
    printf("  Avg: %.1f edges/glyph, Max: %d edges\n", avg_edges, max_edges);
    printf("  <10: %d, 10-25: %d, 25-50: %d, 50-100: %d, 100-200: %d, 200-400: %d, 400-800: %d, 800+: %d\n\n",
        hist[0], hist[1], hist[2], hist[3], hist[4], hist[5], hist[6], hist[7]);

    // Quick correctness sweep on first 100 glyphs
    printf("=== Correctness (first 100 glyphs, 48px) ===\n");
    int cjk_fail = 0;
    for (uint16_t gid = 0; gid < std::min((uint16_t)100, cf->num_compiled); gid++) {
        if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;

        const auto &ge = cf->glyphs[gid];
        fixed_t fx_min = scale_font_units(ge.x_min, scale48);
        fixed_t fy_min_font = scale_font_units(ge.y_min, scale48);
        fixed_t fx_max = scale_font_units(ge.x_max, scale48);
        fixed_t fy_max_font = scale_font_units(ge.y_max, scale48);
        int rw = ((fx_max-fx_min)>>FRAC_BITS)+2;
        int rh = ((fy_max_font-fy_min_font)>>FRAC_BITS)+2;
        if (rw<=0||rh<=0||rw>256||rh>256) continue;

        fixed_t pox = -(fx_min & ~63);
        fixed_t poy = -(fy_min_font & ~63);

        EdgeBuffer<4096> eb1; GlyphVM<4096> vm1(eb1);
        vm1.reset(); vm1.scale=scale48; vm1.pen.x=pox; vm1.pen.y=poy;
        vm1.xform=Transform::identity(); vm1.glyph_table=cf->glyph_bc; vm1.glyph_count=cf->num_compiled;
        vm1.execute(ge.bytecode);

        EdgeBuffer<4096> eb2; GlyphVM<4096> vm2(eb2);
        vm2.reset(); vm2.scale=scale48; vm2.pen.x=pox; vm2.pen.y=poy;
        vm2.xform=Transform::identity(); vm2.glyph_table=cf->glyph_bc; vm2.glyph_count=cf->num_compiled;
        vm2.execute(ge.bytecode);

        uint8_t b1[256*256]={}; CoverageMask m1{b1,256}; m1.width=rw; m1.height=rh; m1.stride=rw;
        rasterize<4096,4096>(eb1, rw, rh, 8, m1); flip_mask(b1,rw,rh);

        uint8_t b2[256*256]={}; CoverageMask m2{b2,256}; m2.width=rw; m2.height=rh; m2.stride=rw;
        rasterize_ael<4096>(eb2, rw, rh, 8, m2); flip_mask(b2,rw,rh);

        if (memcmp(b1, b2, rw*rh) != 0) cjk_fail++;
    }
    printf("Result: %d/%d glyphs have mismatches\n\n", cjk_fail, std::min((uint16_t)100, cf->num_compiled));

    // Benchmark
    printf("=== Benchmark: Original vs AEL (48px, 8xAA, 3 iters) ===\n");
    printf("%-8s %-20s %-12s\n", "Size", "Method", "µs/glyph");
    printf("%s\n", std::string(44, '-').c_str());

    for (int px : {24, 48, 96}) {
        fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / font_height);

        double orig_us = 0, ael_us = 0;

        {
            auto t0 = std::chrono::high_resolution_clock::now();
            for (int iter = 0; iter < 3; iter++) {
                for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
                    if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
                    const auto &ge = cf->glyphs[gid];
                    fixed_t fx_min = scale_font_units(ge.x_min, scale);
                    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
                    fixed_t fx_max = scale_font_units(ge.x_max, scale);
                    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
                    int rw = ((fx_max-fx_min)>>FRAC_BITS)+2;
                    int rh = ((fy_max_font-fy_min_font)>>FRAC_BITS)+2;
                    if (rw<=0||rh<=0||rw>256||rh>256) continue;
                    fixed_t pox = -(fx_min & ~63);
                    fixed_t poy = -(fy_min_font & ~63);

                    EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
                    vm.reset(); vm.scale=scale; vm.pen.x=pox; vm.pen.y=poy;
                    vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
                    vm.execute(ge.bytecode);

                    uint8_t buf[256*256]={}; CoverageMask m{buf,256}; m.width=rw; m.height=rh; m.stride=rw;
                    rasterize<4096,4096>(eb, rw, rh, 8, m); flip_mask(buf,rw,rh);
                }
            }
            auto t1 = std::chrono::high_resolution_clock::now();
            orig_us = std::chrono::duration<double, std::micro>(t1-t0).count() / (3 * glyph_count);
        }

        {
            auto t0 = std::chrono::high_resolution_clock::now();
            for (int iter = 0; iter < 3; iter++) {
                for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
                    if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
                    const auto &ge = cf->glyphs[gid];
                    fixed_t fx_min = scale_font_units(ge.x_min, scale);
                    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
                    fixed_t fx_max = scale_font_units(ge.x_max, scale);
                    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
                    int rw = ((fx_max-fx_min)>>FRAC_BITS)+2;
                    int rh = ((fy_max_font-fy_min_font)>>FRAC_BITS)+2;
                    if (rw<=0||rh<=0||rw>256||rh>256) continue;
                    fixed_t pox = -(fx_min & ~63);
                    fixed_t poy = -(fy_min_font & ~63);

                    EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
                    vm.reset(); vm.scale=scale; vm.pen.x=pox; vm.pen.y=poy;
                    vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
                    vm.execute(ge.bytecode);

                    uint8_t buf[256*256]={}; CoverageMask m{buf,256}; m.width=rw; m.height=rh; m.stride=rw;
                    rasterize_ael<4096>(eb, rw, rh, 8, m); flip_mask(buf,rw,rh);
                }
            }
            auto t1 = std::chrono::high_resolution_clock::now();
            ael_us = std::chrono::duration<double, std::micro>(t1-t0).count() / (3 * glyph_count);
        }

        double speedup = orig_us / ael_us;
        printf("%-8d %-20s %-12.1f\n", px, "Original", orig_us);
        printf("%-8d %-20s %-12.1f  %.2fx\n", px, "AEL", ael_us, speedup);
    }

    delete cf; free(fd);
    return 0;
}

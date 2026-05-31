// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/test-ael ttmp/.../scripts/35-test-ael.cpp -lm && /tmp/test-ael

// Test AEL rasterizer: correctness (pixel-exact vs original) + benchmark
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/test-ael /tmp/test-ael.cpp -lm && /tmp/test-ael

#include "rasterize.h"        // original rasterize (provides sort_edges_by_y)
#include "rasterize_ael.h"    // new AEL rasterize
#include "render.h"           // CompiledFont, execute_and_rasterize
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <chrono>
#include <string>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

// Compute pixel diff between two coverage masks
struct DiffResult {
    long long sum_diff;
    int max_diff, total, nonzero;
};

static DiffResult diff_masks(const uint8_t *a, int aw, int ah, int as,
                              const uint8_t *b, int bw, int bh, int bs) {
    DiffResult r = {0, 0, aw*ah, 0};
    for (int i = 0; i < aw*ah; i++) {
        int d = abs((int)a[i] - (int)b[i]);
        r.sum_diff += d;
        if (d > 0) r.nonzero++;
        if (d > r.max_diff) r.max_diff = d;
    }
    return r;
}

static void flip_mask(uint8_t *buf, int w, int h) {
    for (int y = 0; y < h/2; y++) {
        uint8_t *rt = buf + y*w, *rb = buf + (h-1-y)*w;
        for (int x = 0; x < w; x++) { uint8_t t=rt[x]; rt[x]=rb[x]; rb[x]=t; }
    }
}

// Render a glyph using a given rasterizer function
template<typename RasterFunc>
static void render_glyph(CF *cf, uint16_t gid, int px, int aa,
                         uint8_t *buf, int &out_w, int &out_h,
                         RasterFunc raster_func)
{
    const auto &ge = cf->glyphs[gid];
    int32_t font_height = cf->font.ascender - cf->font.descender;
    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / font_height);

    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);

    out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;
    if (out_w <= 0 || out_h <= 0 || out_w > 256 || out_h > 256) { out_w = out_h = 0; return; }

    fixed_t pen_offset_x = -(fx_min & ~63);
    fixed_t pen_offset_y = -(fy_min_font & ~63);

    EdgeBuffer<4096> eb;
    GlyphVM<4096> vm(eb);
    vm.reset(); vm.scale = scale; vm.pen.x = pen_offset_x; vm.pen.y = pen_offset_y;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc; vm.glyph_count = cf->num_compiled;
    vm.execute(ge.bytecode);

    memset(buf, 0, 256*256);
    CoverageMask m{buf, 256}; m.width = out_w; m.height = out_h; m.stride = out_w;
    raster_func(eb, out_w, out_h, aa, m);
    flip_mask(buf, out_w, out_h);
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();

    // === CORRECTNESS TEST ===
    printf("=== Correctness: AEL vs Original (pixel-exact match expected) ===\n\n");
    printf("%-6s %-8s %-12s %-12s %-12s %-12s %-12s\n",
        "Glyph", "Size", "Total", "Mismatch", "MaxDiff", "SumDiff", "Status");
    printf("%s\n", std::string(74, '-').c_str());

    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50,"O"}, {37,"B"}, {19,"0"}, {44,"I"}, {57,"V"}, {101,"e"},
        {0,".notdef"}, {36,"A"}, {68,"a"}, {10,"C"},
    };

    int total_mismatches = 0;

    for (int px : {24, 32, 48, 64, 96}) {
        for (auto &g : glyphs) {
            if (!cf->glyphs[g.gid].valid || cf->glyphs[g.gid].bytecode_len == 0) continue;

            uint8_t buf_orig[256*256], buf_ael[256*256];
            int ow, oh, aw, ah;

            render_glyph(cf, g.gid, px, 8, buf_orig, ow, oh,
                [](EdgeBuffer<4096> &eb, int w, int h, int aa, CoverageMask &m) {
                    rasterize<4096, 4096>(eb, w, h, aa, m);
                });

            render_glyph(cf, g.gid, px, 8, buf_ael, aw, ah,
                [](EdgeBuffer<4096> &eb, int w, int h, int aa, CoverageMask &m) {
                    rasterize_ael<4096>(eb, w, h, aa, m);
                });

            if (ow != aw || oh != ah) {
                printf("%-6s %-8d %-12s %-12s %-12s %-12s SIZE MISMATCH (%dx%d vs %dx%d)\n",
                    g.name, px, "-", "-", "-", "-", ow, oh, aw, ah);
                total_mismatches++;
                continue;
            }

            auto d = diff_masks(buf_orig, ow, oh, ow, buf_ael, aw, ah, aw);
            const char *status = (d.nonzero == 0) ? "PASS" : "FAIL";
            if (d.nonzero > 0) total_mismatches++;
            printf("%-6s %-8d %-12d %-12d %-12d %-12lld %s\n",
                g.name, px, d.total, d.nonzero, d.max_diff, d.sum_diff, status);
        }
        printf("\n");
    }

    // === ALL-GLYPH SWEEP ===
    printf("=== All-glyph sweep at 48px ===\n");
    int sweep_fail = 0, sweep_pass = 0;
    for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
        if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;

        uint8_t buf_orig[256*256], buf_ael[256*256];
        int ow, oh, aw, ah;

        render_glyph(cf, gid, 48, 8, buf_orig, ow, oh,
            [](EdgeBuffer<4096> &eb, int w, int h, int aa, CoverageMask &m) {
                rasterize<4096, 4096>(eb, w, h, aa, m);
            });

        render_glyph(cf, gid, 48, 8, buf_ael, aw, ah,
            [](EdgeBuffer<4096> &eb, int w, int h, int aa, CoverageMask &m) {
                rasterize_ael<4096>(eb, w, h, aa, m);
            });

        if (ow != aw || oh != ah || ow == 0) continue;
        bool match = (memcmp(buf_orig, buf_ael, ow*oh) == 0);
        if (!match) {
            sweep_fail++;
            if (sweep_fail <= 5) {
                auto d = diff_masks(buf_orig, ow, oh, ow, buf_ael, aw, ah, aw);
                printf("  FAIL gid=%d: %d mismatches, max=%d, sum=%lld\n",
                    gid, d.nonzero, d.max_diff, d.sum_diff);
            }
        } else {
            sweep_pass++;
        }
    }
    printf("Result: %d pass, %d fail (out of %d non-empty glyphs)\n",
        sweep_pass, sweep_fail, sweep_pass + sweep_fail);

    // === BENCHMARK ===
    printf("\n=== Benchmark: Original vs AEL (48px, 8xAA, 3 iters) ===\n");
    printf("%-8s %-20s %-12s %-12s %-8s\n", "Size", "Method", "µs/glyph", "Edges/glyph", "Speedup");
    printf("%s\n", std::string(66, '-').c_str());

    for (int px : {24, 48, 96}) {
        int32_t font_height = cf->font.ascender - cf->font.descender;
        fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / font_height);

        // Count edges
        long long total_edges = 0;
        int glyph_count = 0;
        for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
            if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
            EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
            vm.reset(); vm.scale=scale; vm.pen.x=0; vm.pen.y=0;
            vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
            vm.execute(cf->glyphs[gid].bytecode);
            if (eb.count > 0) { total_edges += eb.count; glyph_count++; }
        }
        double avg_edges = glyph_count > 0 ? (double)total_edges / glyph_count : 0;

        double orig_us = 0, ael_us = 0;

        // Benchmark original
        {
            auto t0 = std::chrono::high_resolution_clock::now();
            for (int iter = 0; iter < 3; iter++) {
                for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
                    if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
                    uint8_t buf[256*256]; int w,h;
                    render_glyph(cf, gid, px, 8, buf, w, h,
                        [](EdgeBuffer<4096> &eb, int ww, int hh, int aa, CoverageMask &m) {
                            rasterize<4096,4096>(eb, ww, hh, aa, m);
                        });
                }
            }
            auto t1 = std::chrono::high_resolution_clock::now();
            orig_us = std::chrono::duration<double, std::micro>(t1-t0).count() / (3 * glyph_count);
        }

        // Benchmark AEL
        {
            auto t0 = std::chrono::high_resolution_clock::now();
            for (int iter = 0; iter < 3; iter++) {
                for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
                    if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
                    uint8_t buf[256*256]; int w,h;
                    render_glyph(cf, gid, px, 8, buf, w, h,
                        [](EdgeBuffer<4096> &eb, int ww, int hh, int aa, CoverageMask &m) {
                            rasterize_ael<4096>(eb, ww, hh, aa, m);
                        });
                }
            }
            auto t1 = std::chrono::high_resolution_clock::now();
            ael_us = std::chrono::duration<double, std::micro>(t1-t0).count() / (3 * glyph_count);
        }

        double speedup = orig_us / ael_us;
        printf("%-8d %-20s %-12.1f %-12.1f %-8s\n", px, "Original", orig_us, avg_edges, "1.00x");
        printf("%-8d %-20s %-12.1f %-12.1f %.2fx\n", px, "AEL", ael_us, avg_edges, speedup);
    }

    delete cf; free(fd);
    return total_mismatches > 0 ? 1 : 0;
}

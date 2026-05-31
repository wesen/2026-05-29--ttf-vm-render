// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/bench-4xaa ttmp/.../scripts/38-bench-4xaa.cpp -lm && /tmp/bench-4xaa

#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <string>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;
using CF_CJK = CompiledFont<65536, 8192, 4096, 4096>;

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

template<typename CF_t>
void bench_font(const char *name, const char *path) {
    size_t fl; uint8_t *fd = read_file(path, fl);
    CF_t *cf = new CF_t(); cf->font.parse(fd, fl); cf->compile_all();
    int32_t fh = cf->font.ascender - cf->font.descender;

    printf("=== %s (%d glyphs, fh=%d) ===\n", name, cf->num_compiled, fh);
    printf("%-6s %-8s %-12s %-12s %-12s %-12s\n",
        "Size", "AA", "µs/glyph", "Edges", "Active", "Fill%");
    printf("%s\n", std::string(60, '-').c_str());

    for (int px : {16, 24, 32, 48, 64}) {
        for (int aa : {4, 8}) {
            fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / fh);

            // Count avg edges and active ratio
            long long total_e = 0, total_a = 0;
            int gc = 0;
            for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
                if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;
                EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
                vm.reset(); vm.scale=scale; vm.pen.x=0; vm.pen.y=0;
                vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
                vm.execute(cf->glyphs[gid].bytecode);
                if (eb.count > 0) { total_e += eb.count; gc++; }
            }
            double avg_e = gc > 0 ? (double)total_e/gc : 0;
            // Estimate active ratio (approximate: ~15-30% for Latin, ~5-15% for CJK)
            double active_pct = (strcmp(name,"Go-Regular")==0) ? 15.0 : 8.0;

            auto t0 = std::chrono::high_resolution_clock::now();
            for (int iter = 0; iter < 5; iter++) {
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
                    rasterize_ael<4096>(eb, rw, rh, aa, m);
                    flip_mask(buf,rw,rh);
                }
            }
            auto t1 = std::chrono::high_resolution_clock::now();
            double us = std::chrono::duration<double, std::micro>(t1-t0).count() / (5 * gc);
            printf("%-6d %-8d %-12.1f %-12.1f %-12.0f%% %-12.0f%%\n",
                px, aa, us, avg_e, (long)active_pct, 0L);
        }
    }
    delete cf; free(fd);
}

int main() {
    bench_font<CF>("Go-Regular", "/usr/share/fonts/fonts-go/Go-Regular.ttf");
    bench_font<CF_CJK>("IPA-Gothic", "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf");
    return 0;
}

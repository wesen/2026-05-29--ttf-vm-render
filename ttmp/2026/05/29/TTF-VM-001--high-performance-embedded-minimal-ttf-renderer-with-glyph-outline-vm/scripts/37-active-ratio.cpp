// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/active-ratio ttmp/.../scripts/37-active-ratio.cpp -lm && /tmp/active-ratio

#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>

using namespace ttfvm;
using CF = CompiledFont<65536, 8192, 4096, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    // Test both Go-Regular and IPA Gothic
    const char *fonts[] = {
        "/usr/share/fonts/fonts-go/Go-Regular.ttf",
        "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf"
    };
    const char *names[] = {"Go-Regular", "IPA-Gothic"};

    for (int fi = 0; fi < 2; fi++) {
        size_t fl; uint8_t *fd = read_file(fonts[fi], fl);
        CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();
        int32_t fh = cf->font.ascender - cf->font.descender;
        fixed_t scale = (fixed_t)(((int64_t)48 * FIXED_ONE * FIXED_ONE) / fh);

        printf("=== %s (%d glyphs) ===\n", names[fi], cf->num_compiled);
        printf("Active/Total edge ratio at each sub-row (48px, 8xAA):\n\n");

        // Sample a few representative glyphs
        struct Sample { uint16_t gid; const char *name; };
        Sample samples_go[] = {{50,"O"},{37,"B"},{44,"I"},{101,"e"}};
        Sample samples_cjk[] = {{0,"gid0"},{1,"gid1"},{100,"gid100"},{500,"gid500"}};
        Sample *samples = (fi == 0) ? samples_go : samples_cjk;
        int nsamples = (fi == 0) ? 4 : 4;

        for (int si = 0; si < nsamples; si++) {
            uint16_t gid = samples[si].gid;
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

            if (eb.count == 0) continue;

            // Sort by y0
            sort_edges_by_y(eb.items, eb.count);

            int total = eb.count;
            int height = rh;
            int aa = 8;
            fixed_t dy_step = FIXED_ONE / aa;

            // Find max active count and average
            long long sum_active = 0, sum_cursor_range = 0;
            int max_active = 0;
            int sub_rows = 0;

            size_t first_active = 0, last_active = 0;

            for (int py = 0; py < height; py++) {
                for (int sub = 0; sub < aa; sub++) {
                    fixed_t y_sub = (py << FRAC_BITS) + sub * dy_step;
                    fixed_t y_sub_next = y_sub + dy_step;

                    while (first_active < eb.count && eb.items[first_active].y1 <= y_sub)
                        first_active++;
                    while (last_active < eb.count && eb.items[last_active].y0 <= y_sub_next)
                        last_active++;

                    int cursor_range = last_active - first_active;

                    // Count truly active (spanning y_sub)
                    int active = 0;
                    for (size_t ei = first_active; ei < last_active; ei++) {
                        if (eb.items[ei].y1 > y_sub && (eb.items[ei].y1 - eb.items[ei].y0) >= dy_step)
                            active++;
                    }

                    sum_active += active;
                    sum_cursor_range += cursor_range;
                    if (active > max_active) max_active = active;
                    sub_rows++;
                }
            }

            double avg_active = (double)sum_active / sub_rows;
            double avg_cursor = (double)sum_cursor_range / sub_rows;
            double ratio = avg_active / total;

            printf("  %s: total=%d, max_active=%d, avg_active=%.1f, avg_cursor_range=%.1f, ratio=%.2f\n",
                samples[si].name, total, max_active, avg_active, avg_cursor, ratio);
        }

        delete cf; free(fd);
    }
    return 0;
}

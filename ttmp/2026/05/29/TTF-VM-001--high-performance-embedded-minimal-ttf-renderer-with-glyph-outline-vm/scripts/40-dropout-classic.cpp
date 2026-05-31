// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-unused-result -o /tmp/dropout-classic ttmp/.../scripts/40-dropout-classic.cpp -lm && /tmp/dropout-classic

#include <string>
#include <initializer_list>
// Classic dropout detection: find sub-rows where consecutive crossings
// with opposite winding fall within the same pixel
#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();

    struct { uint16_t gid; const char *name; } glyphs[] = {
        {44,"I"}, {47,"r"}, {84,"t"}, {36,"A"}, {57,"V"}, {101,"e"},
    };

    printf("=== Classic dropout: opposite-wind crossings within same pixel ===\n\n");
    printf("%-6s %-6s %-8s %-8s %-8s %-12s\n",
        "Glyph", "Size", "SubRows", "Dropouts", "Classic%", "Notes");
    printf("%s\n", std::string(60, '-').c_str());

    for (int px : {12, 16, 20, 24, 32, 48}) {
        for (auto &g : glyphs) {
            if (!cf->glyphs[g.gid].valid || cf->glyphs[g.gid].bytecode_len == 0) continue;

            const auto &ge = cf->glyphs[g.gid];
            int32_t fh = cf->font.ascender - cf->font.descender;
            fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / fh);

            fixed_t fx_min = scale_font_units(ge.x_min, scale);
            fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
            fixed_t fx_max = scale_font_units(ge.x_max, scale);
            fixed_t fy_max_font = scale_font_units(ge.y_max, scale);

            int out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
            int out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;
            if (out_w<=0||out_h<=0||out_w>256||out_h>256) continue;

            fixed_t pox = -(fx_min & ~63);
            fixed_t poy = -(fy_min_font & ~63);

            EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
            vm.reset(); vm.scale=scale; vm.pen.x=pox; vm.pen.y=poy;
            vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
            vm.execute(ge.bytecode);

            if (eb.count == 0) continue;
            sort_edges_by_y(eb.items, eb.count);

            int aa = 8;
            int total_subrows = out_h * aa;
            int classic_dropout = 0;  // sub-rows where opposite crossings share a pixel

            for (int py = 0; py < out_h; py++) {
                for (int sub = 0; sub < aa; sub++) {
                    fixed_t y_sub = (py << FRAC_BITS) + (sub * FIXED_ONE) / aa;
                    fixed_t y_sub_next = y_sub + FIXED_ONE / aa;

                    // Collect crossings
                    struct CX { fixed_t x; int w; };
                    CX cross[128];
                    int nc = 0;

                    for (size_t ei = 0; ei < eb.count; ei++) {
                        const Edge &e = eb.items[ei];
                        if (e.y0 > y_sub_next) break;
                        if (e.y1 <= y_sub) continue;
                        int32_t dy = e.y1 - e.y0;
                        if (dy == 0) continue;
                        fixed_t y_sample = (e.y0 > y_sub) ? e.y0 : y_sub;
                        int32_t x_int = e.x0 + (int32_t)(((int64_t)(y_sample - e.y0) * (e.x1 - e.x0)) / dy);
                        if (nc < 128) { cross[nc].x = x_int; cross[nc].w = e.winding; nc++; }
                    }

                    if (nc < 2) continue;

                    // Sort by x
                    for (int i = 1; i < nc; i++) {
                        CX key = cross[i]; int j = i;
                        while (j > 0 && cross[j-1].x > key.x) { cross[j] = cross[j-1]; j--; }
                        cross[j] = key;
                    }

                    // Check for classic dropout: consecutive opposite-sign crossings
                    // within the same pixel
                    for (int ci = 1; ci < nc; ci++) {
                        int px0 = cross[ci-1].x >> FRAC_BITS;
                        int px1 = cross[ci].x >> FRAC_BITS;
                        if (px0 == px1 && cross[ci-1].w != cross[ci].w) {
                            classic_dropout++;
                            break;  // one dropout per sub-row is enough
                        }
                    }
                }
            }

            double pct = 100.0 * classic_dropout / total_subrows;
            const char *note = classic_dropout > 0 ? "YES" : "no";
            printf("%-6s %-6d %-8d %-8d %-6.1f%%    %s\n",
                g.name, px, total_subrows, classic_dropout, pct, note);
        }
        printf("\n");
    }

    delete cf; free(fd);
    return 0;
}

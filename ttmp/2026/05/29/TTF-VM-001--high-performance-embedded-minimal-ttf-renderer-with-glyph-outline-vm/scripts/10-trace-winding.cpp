// 10-trace-winding.cpp — Trace winding at every crossing for a specific scanline
// Compile: g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o trace_winding 10-trace-winding.cpp
// Usage: ./trace_winding <font.ttf> <codepoint_hex> <pixel_row> [pixel_size]

#include "render.h"
#include <cstdio>
#include <cstdlib>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); size_t rd = fread(buf, 1, out_len, f); (void)rd; fclose(f); return buf;
}

int main(int argc, char **argv) {
    if (argc < 4) { fprintf(stderr, "Usage: %s <font.ttf> <cp_hex> <row> [px]\n", argv[0]); return 1; }
    size_t fl; uint8_t *fd = read_file(argv[1], fl);
    uint32_t cp = (uint32_t)strtol(argv[2], nullptr, 0);
    int target_row = atoi(argv[3]);
    int px = argc >= 5 ? atoi(argv[4]) : 48;

    using TF = CompiledFont<2048, 4096, 2048, 4096>;
    TF *cf = new TF(); cf->font.parse(fd, fl); cf->compile_all();
    uint16_t gid = cf->font.cmap_lookup(cp);
    const auto &ge = cf->glyphs[gid];

    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / cf->font.units_per_em);
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
    fixed_t pen_offset_x = -(fx_min) + (FIXED_HALF);

    int out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    int out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;

    EdgeBuffer<4096> edge_buf;
    GlyphVM<4096> vm(edge_buf);
    vm.reset(); vm.scale = scale; vm.pen.x = pen_offset_x; vm.pen.y = 0;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc; vm.glyph_count = cf->num_compiled;
    vm.execute(ge.bytecode);
    for (size_t ei = 0; ei < edge_buf.count; ei++) {
        Edge &e = edge_buf.items[ei];
        e.y0 = fy_max_font - e.y0; e.y1 = fy_max_font - e.y1;
        e.winding = -e.winding;
    }

    printf("U+%04X: %d edges, out_w=%d out_h=%d, tracing row %d\n", cp, edge_buf.count, out_w, out_h, target_row);

    // Normalize + sort
    for (size_t i = 0; i < edge_buf.count; i++) {
        Edge &e = edge_buf.items[i];
        if (e.y0 > e.y1) {
            fixed_t tmp; tmp = e.x0; e.x0 = e.x1; e.x1 = tmp;
            tmp = e.y0; e.y0 = e.y1; e.y1 = tmp;
        }
    }
    for (size_t i = 1; i < edge_buf.count; i++) {
        Edge key = edge_buf.items[i]; size_t j = i;
        while (j > 0 && edge_buf.items[j-1].y0 > key.y0) { edge_buf.items[j] = edge_buf.items[j-1]; j--; }
        edge_buf.items[j] = key;
    }

    // Trace each sub-row of the target pixel row
    for (int sub = 0; sub < 8; sub++) {
        fixed_t y_sub = (target_row << FRAC_BITS) + (sub * FIXED_ONE) / 8;
        fixed_t y_sub_next = (target_row << FRAC_BITS) + ((sub + 1) * FIXED_ONE) / 8;

        struct CX { fixed_t x; int w; int edge_idx; } crossings[64];
        int n_cross = 0;

        for (size_t ei = 0; ei < edge_buf.count; ei++) {
            const Edge &e = edge_buf.items[ei];
            if (e.y0 > y_sub_next) break;
            if (e.y1 <= y_sub) continue;
            int32_t dy = e.y1 - e.y0;
            if (dy == 0) continue;
            int32_t dx = e.x1 - e.x0;
            fixed_t xi = e.x0 + (int32_t)(((int64_t)(y_sub - e.y0) * dx) / dy);
            if (n_cross < 64) {
                crossings[n_cross].x = xi;
                crossings[n_cross].w = e.winding;
                crossings[n_cross].edge_idx = (int)ei;
                n_cross++;
            }
        }

        if (n_cross < 2) { printf("  sub %d: %d crossings (skip)\n", sub, n_cross); continue; }
        for (int i = 1; i < n_cross; i++) {
            CX k = crossings[i]; int j = i;
            while (j > 0 && crossings[j-1].x > k.x) { crossings[j] = crossings[j-1]; j--; }
            crossings[j] = k;
        }

        printf("  sub %d: %d crossings |", sub, n_cross);
        int winding = 0;
        for (int ci = 0; ci < n_cross; ci++) {
            winding += crossings[ci].w;
            printf(" x=%.2f w=%+d→%d%s", crossings[ci].x / 64.0, crossings[ci].w, winding,
                   winding != 0 ? " FILL" : " HOLE");
        }
        printf("\n");
    }

    delete cf; free(fd);
    return 0;
}

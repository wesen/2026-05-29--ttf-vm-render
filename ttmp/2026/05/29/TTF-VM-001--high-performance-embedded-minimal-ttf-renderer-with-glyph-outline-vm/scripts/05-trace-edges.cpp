// 05-trace-edges.cpp — Trace edge data for a specific glyph before/after normalization
// Compile: g++ -std=c++17 -O2 -Isrc -I. -Wall -Wextra -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o trace_edges 05-trace-edges.cpp
// Usage: ./trace_edges <font.ttf> <codepoint_hex>

#include "render.h"
#include <cstdio>
#include <cstdlib>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb");
    fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len);
    fread(buf, 1, out_len, f); fclose(f);
    return buf;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Usage: %s <font.ttf> <codepoint_hex>\n", argv[0]); return 1; }
    size_t font_len;
    uint8_t *font_data = read_file(argv[1], font_len);
    uint32_t cp = (uint32_t)strtol(argv[2], nullptr, 0);
    int pixel_size = 48;
    int aa_level = 8;

    using TestFont = CompiledFont<2048, 4096, 2048, 4096>;
    TestFont *cfont_ptr = new TestFont();
    TestFont &cfont = *cfont_ptr;
    cfont.font.parse(font_data, font_len);
    cfont.compile_all();

    uint16_t gid = cfont.font.cmap_lookup(cp);
    printf("U+%04X → glyph %u\n", cp, gid);

    const auto &ge = cfont.glyphs[gid];
    fixed_t scale = (fixed_t)(((int64_t)pixel_size * FIXED_ONE * FIXED_ONE) / cfont.font.units_per_em);

    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);

    fixed_t pen_offset_x = -(fx_min) + (FIXED_HALF);

    EdgeBuffer<4096> edge_buf;
    GlyphVM<4096> vm(edge_buf);
    vm.reset();
    vm.scale = scale;
    vm.pen.x = pen_offset_x;
    vm.pen.y = 0;
    vm.xform = Transform::identity();
    vm.glyph_table = cfont.glyph_bc;
    vm.glyph_count = cfont.num_compiled;
    vm.execute(ge.bytecode);

    // Flip edges
    for (size_t ei = 0; ei < edge_buf.count; ei++) {
        Edge &e = edge_buf.items[ei];
        e.y0 = fy_max_font - e.y0;
        e.y1 = fy_max_font - e.y1;
        e.winding = -e.winding;
    }

    printf("Edges before normalization (%zu):\n", edge_buf.count);
    for (size_t i = 0; i < edge_buf.count; i++) {
        const Edge &e = edge_buf.items[i];
        printf("  [%zu] (%.2f,%.2f)→(%.2f,%.2f) winding=%d\n", i,
               e.x0 / 64.0, e.y0 / 64.0, e.x1 / 64.0, e.y1 / 64.0, e.winding);
    }

    // Now normalize (same as rasterize)
    for (size_t i = 0; i < edge_buf.count; i++) {
        Edge &e = edge_buf.items[i];
        if (e.y0 > e.y1) {
            fixed_t tmp;
            tmp = e.x0; e.x0 = e.x1; e.x1 = tmp;
            tmp = e.y0; e.y0 = e.y1; e.y1 = tmp;
            // NOT negating winding (current code)
        }
    }
    // Sort by y0
    for (size_t i = 1; i < edge_buf.count; i++) {
        Edge key = edge_buf.items[i];
        size_t j = i;
        while (j > 0 && edge_buf.items[j-1].y0 > key.y0) {
            edge_buf.items[j] = edge_buf.items[j-1];
            j--;
        }
        edge_buf.items[j] = key;
    }

    printf("\nEdges after normalization (sorted by y0):\n");
    for (size_t i = 0; i < edge_buf.count; i++) {
        const Edge &e = edge_buf.items[i];
        printf("  [%zu] (%.2f,%.2f)→(%.2f,%.2f) winding=%d dy=%.2f\n", i,
               e.x0 / 64.0, e.y0 / 64.0, e.x1 / 64.0, e.y1 / 64.0,
               e.winding, (e.y1 - e.y0) / 64.0);
    }

    // Now trace a specific scanline at the top of the counter
    int out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;
    printf("\nImage height: %d px\n", out_h);
    printf("Looking for counter boundary...\n");

    // Find the top edge of the inner contour (smallest y1 among edges going up before normalization)
    // After normalization, this would be the edge with smallest y0 among inner contour edges
    // Heuristic: find rows with exactly 4 crossings (2 outer + 2 inner = counter)
    for (int py = 0; py < out_h; py++) {
        fixed_t y_mid = (py << FRAC_BITS) + FIXED_HALF;
        int n_cross = 0;
        for (size_t ei = 0; ei < edge_buf.count; ei++) {
            const Edge &e = edge_buf.items[ei];
            if (e.y0 <= y_mid && e.y1 > y_mid) n_cross++;
        }
        if (n_cross == 4 && py < out_h / 2) {
            printf("  Row %d has 4 crossings (counter boundary?)\n", py);
            // Trace the crossings
            struct CX { fixed_t x; int w; };
            CX cx[8]; int nc = 0;
            for (size_t ei = 0; ei < edge_buf.count; ei++) {
                const Edge &e = edge_buf.items[ei];
                if (e.y0 <= y_mid && e.y1 > y_mid) {
                    int32_t dy = e.y1 - e.y0;
                    int32_t dx = e.x1 - e.x0;
                    fixed_t xi = e.x0 + (int32_t)(((int64_t)(y_mid - e.y0) * dx) / dy);
                    cx[nc].x = xi;
                    cx[nc].w = e.winding;
                    nc++;
                }
            }
            // Sort by x
            for (int i = 1; i < nc; i++) {
                CX k = cx[i]; int j = i;
                while (j > 0 && cx[j-1].x > k.x) { cx[j] = cx[j-1]; j--; }
                cx[j] = k;
            }
            int w = 0;
            for (int i = 0; i < nc; i++) {
                w += cx[i].w;
                printf("    crossing x=%.2f winding=%d (cumul=%d) %s\n",
                       cx[i].x / 64.0, cx[i].w, w,
                       w != 0 ? "FILL" : "SKIP");
            }
            if (py > 5) break;  // just show a few
        }
    }

    delete cfont_ptr;
    free(font_data);
    return 0;
}

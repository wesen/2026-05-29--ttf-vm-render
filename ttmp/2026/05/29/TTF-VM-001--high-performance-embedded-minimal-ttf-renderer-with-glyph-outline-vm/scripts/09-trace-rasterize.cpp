// 09-trace-rasterize.cpp — Trace rasterizer coverage at specific scanlines
// Compile: g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o trace_rasterize 09-trace-rasterize.cpp
// Usage: ./trace_rasterize <font.ttf> <codepoint_hex> [pixel_size]

#include "render.h"
#include <cstdio>
#include <cstdlib>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); size_t rd = fread(buf, 1, out_len, f); (void)rd; fclose(f); return buf;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Usage: %s <font.ttf> <cp_hex> [px]\n", argv[0]); return 1; }
    size_t fl; uint8_t *fd = read_file(argv[1], fl);
    uint32_t cp = (uint32_t)strtol(argv[2], nullptr, 0);
    int px = argc >= 4 ? atoi(argv[3]) : 48;
    int aa = 8;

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

    int out_x, out_y, out_w, out_h;
    out_x = fx_min >> FRAC_BITS;
    fixed_t ascender_px = scale_font_units(cf->font.ascender, scale);
    out_y = (ascender_px - fy_max_font) >> FRAC_BITS;
    out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;

    // Execute VM + Y-flip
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

    printf("U+%04X: out_x=%d out_y=%d %dx%d\n", cp, out_x, out_y, out_w, out_h);
    printf("Edges: %zu\n", edge_buf.count);

    // Normalize + sort (same as rasterizer)
    for (size_t i = 0; i < edge_buf.count; i++) {
        Edge &e = edge_buf.items[i];
        if (e.y0 > e.y1) {
            fixed_t tmp;
            tmp = e.x0; e.x0 = e.x1; e.x1 = tmp;
            tmp = e.y0; e.y0 = e.y1; e.y1 = tmp;
        }
    }
    for (size_t i = 1; i < edge_buf.count; i++) {
        Edge key = edge_buf.items[i]; size_t j = i;
        while (j > 0 && edge_buf.items[j-1].y0 > key.y0) {
            edge_buf.items[j] = edge_buf.items[j-1]; j--;
        }
        edge_buf.items[j] = key;
    }

    // For each pixel row, trace the coverage calculation
    for (int py = 0; py < out_h; py++) {
        int32_t accum[256] = {};
        int n_sub_with_inner = 0;  // sub-rows where inner contour edges appear

        for (int sub = 0; sub < aa; sub++) {
            fixed_t y_sub = (py << FRAC_BITS) + (sub * FIXED_ONE) / aa;
            fixed_t y_sub_next = (py << FRAC_BITS) + ((sub + 1) * FIXED_ONE) / aa;

            // Count crossings
            int n_cross = 0;
            struct CX { fixed_t x; int w; } crossings[64];
            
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
                    n_cross++;
                }
            }

            if (n_cross < 2) continue;
            // Sort by x
            for (int i = 1; i < n_cross; i++) {
                CX k = crossings[i]; int j = i;
                while (j > 0 && crossings[j-1].x > k.x) { crossings[j] = crossings[j-1]; j--; }
                crossings[j] = k;
            }

            // Check if inner contour is present (4+ crossings)
            if (n_cross >= 4) n_sub_with_inner++;

            // Walk crossings
            int winding = 0;
            fixed_t prev_x = 0;
            for (int ci = 0; ci < n_cross; ci++) {
                if (winding != 0) {
                    int px0 = prev_x >> FRAC_BITS;
                    int px1 = crossings[ci].x >> FRAC_BITS;
                    if (px0 < 0) px0 = 0;
                    if (px1 > out_w) px1 = out_w;
                    for (int p = px0; p < px1; p++) {
                        fixed_t pixel_start = (int32_t)p << FRAC_BITS;
                        fixed_t pixel_end = pixel_start + FIXED_ONE;
                        fixed_t cov_start = prev_x > pixel_start ? prev_x : pixel_start;
                        fixed_t cov_end = crossings[ci].x < pixel_end ? crossings[ci].x : pixel_end;
                        if (cov_end > cov_start) accum[p] += cov_end - cov_start;
                    }
                }
                winding += crossings[ci].w;
                prev_x = crossings[ci].x;
            }
        }

        // Convert accum to coverage and print if there are gray pixels in what should be the counter
        int aa_shift = FRAC_BITS;
        for (int s = aa; s > 1; s >>= 1) aa_shift++;
        
        // Find gray pixels (partial coverage) in the counter region
        bool has_gray = false;
        bool has_fill = false;
        for (int p = 0; p < out_w; p++) {
            int32_t val = (accum[p] * 255) >> aa_shift;
            if (val > 0 && val < 255) has_gray = true;
            if (val >= 255) has_fill = true;
        }
        
        if (has_gray || (n_sub_with_inner > 0 && n_sub_with_inner < aa)) {
            printf("Row %2d: %d/%d subs have inner edges |", py, n_sub_with_inner, aa);
            // Print coverage values for counter region (middle of glyph)
            int mid = out_w / 2;
            for (int p = mid - 3; p < mid + 3 && p < out_w; p++) {
                if (p < 0) continue;
                int32_t val = (accum[p] * 255) >> aa_shift;
                if (val < 0) val = 0;
                if (val > 255) val = 255;
                printf(" %3d", val);
            }
            printf(" | full row:");
            for (int p = 0; p < out_w; p++) {
                int32_t val = (accum[p] * 255) >> aa_shift;
                if (val < 0) val = 0;
                if (val > 255) val = 255;
                if (val == 0) printf(" ");
                else if (val < 32) printf(".");
                else if (val < 96) printf("+");
                else if (val < 160) printf("#");
                else printf("@");
            }
            printf("\n");
        }
    }

    delete cf; free(fd);
    return 0;
}

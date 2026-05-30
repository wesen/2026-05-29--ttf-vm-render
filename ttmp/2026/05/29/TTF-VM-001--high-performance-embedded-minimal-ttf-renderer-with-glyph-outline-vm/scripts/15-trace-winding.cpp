// 15-trace-winding.cpp — Trace winding values for a glyph to debug rasterization
// Compile: g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o /tmp/trace_winding 15-trace-winding.cpp
#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "Usage: %s <font.ttf> <glyph_id>\n", argv[0]); return 1; }
    const char *font_path = argv[1];
    int gid = atoi(argv[2]);
    
    size_t font_len;
    uint8_t *font_data = read_file(font_path, font_len);
    
    using CF = CompiledFont<2048, 4096, 2048, 4096>;
    CF *cf = new CF();
    cf->font.parse(font_data, font_len);
    int rc = cf->font.parse(font_data, font_len);
    printf("Parse: rc=%d num_glyphs=%d\n", rc, (int)cf->font.num_glyphs);
    if (rc < 0) { fprintf(stderr, "Parse failed\n"); return 1; }
    rc = cf->compile_all();
    printf("Compiled: rc=%d %d glyphs\n", rc, (int)cf->num_compiled);
    
    int px_size = 64;
    uint8_t mask_buf[256*256];
    CoverageMask m{mask_buf, 256};
    memset(mask_buf, 0, sizeof(mask_buf));
    
    int out_x, out_y, out_w, out_h;
    
    // Manually do execute_and_rasterize to access edge buffer
    if (gid >= (int)cf->num_compiled || !cf->glyphs[gid].valid) {
        fprintf(stderr, "Glyph %d not valid\n", gid);
        return 1;
    }
    const CF::GlyphEntry &ge = cf->glyphs[gid];
    fixed_t scale = (fixed_t)(((int64_t)px_size * FIXED_ONE * FIXED_ONE) / cf->font.units_per_em);
    
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
    fixed_t ascender_px = scale_font_units(cf->font.ascender, scale);
    
    out_x = fx_min >> FRAC_BITS;
    out_y = (ascender_px - fy_max_font) >> FRAC_BITS;
    out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
    out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;
    
    fixed_t pen_offset_x = -(fx_min) + (FIXED_HALF);
    
    EdgeBuffer<4096> edge_buf;
    GlyphVM<4096> vm(edge_buf);
    vm.reset();
    vm.scale = scale;
    vm.pen.x = pen_offset_x;
    vm.pen.y = 0;
    vm.xform = Transform::identity();
    vm.glyph_table = cf->glyph_bc;
    vm.glyph_count = cf->num_compiled;
    
    vm.execute(ge.bytecode);
    
    printf("Edges before Y-flip: %zu\n", edge_buf.count);
    for (size_t i = 0; i < edge_buf.count && i < 40; i++) {
        Edge &e = edge_buf.items[i];
        printf("  [%zu] (%d,%d)→(%d,%d) w=%d dy=%d\n", i,
               e.x0 >> FRAC_BITS, e.y0 >> FRAC_BITS,
               e.x1 >> FRAC_BITS, e.y1 >> FRAC_BITS,
               e.winding, (e.y1 - e.y0) >> FRAC_BITS);
    }
    
    // Flip Y
    for (size_t ei = 0; ei < edge_buf.count; ei++) {
        Edge &e = edge_buf.items[ei];
        e.y0 = fy_max_font - e.y0;
        e.y1 = fy_max_font - e.y1;
        // Do NOT negate winding on Y-flip; sort_edges_by_y handles correction
        // e.winding = -e.winding;  // REMOVED
    }
    
    printf("\nEdges after Y-flip: %zu\n", edge_buf.count);
    for (size_t i = 0; i < edge_buf.count && i < 40; i++) {
        Edge &e = edge_buf.items[i];
        printf("  [%zu] (%d,%d)→(%d,%d) w=%d dy=%d\n", i,
               e.x0 >> FRAC_BITS, e.y0 >> FRAC_BITS,
               e.x1 >> FRAC_BITS, e.y1 >> FRAC_BITS,
               e.winding, (e.y1 - e.y0) >> FRAC_BITS);
    }
    
    // Sort and show
    sort_edges_by_y(edge_buf.items, edge_buf.count);
    printf("\nEdges after sort: %zu\n", edge_buf.count);
    for (size_t i = 0; i < edge_buf.count && i < 40; i++) {
        Edge &e = edge_buf.items[i];
        printf("  [%zu] (%d,%d)→(%d,%d) w=%d\n", i,
               e.x0 >> FRAC_BITS, e.y0 >> FRAC_BITS,
               e.x1 >> FRAC_BITS, e.y1 >> FRAC_BITS,
               e.winding);
    }
    
    // Simulate rasterizer for a single scanline at the middle
    int mid_row = out_h / 2;
    printf("\nSimulating scanline at row %d (of %d):\n", mid_row, out_h);
    
    int aa_level = 8;
    Crossing crossings[4096];
    
    for (int sub = 0; sub < aa_level; sub++) {
        fixed_t y_sub = (mid_row << FRAC_BITS) + (sub * FIXED_ONE) / aa_level;
        fixed_t y_sub_next = (mid_row << FRAC_BITS) + ((sub + 1) * FIXED_ONE) / aa_level;
        
        size_t n_cross = 0;
        fixed_t min_dy = FIXED_ONE / aa_level;
        
        for (size_t ei = 0; ei < edge_buf.count; ei++) {
            const Edge &e = edge_buf.items[ei];
            if (e.y0 > y_sub_next) break;
            if (e.y1 <= y_sub) continue;
            if ((e.y1 - e.y0) < min_dy) continue;
            
            int32_t dy = e.y1 - e.y0;
            int32_t dx = e.x1 - e.x0;
            if (dy == 0) continue;
            int32_t x_intersect = e.x0 + (int32_t)(((int64_t)(y_sub - e.y0) * dx) / dy);
            
            crossings[n_cross].x = x_intersect;
            crossings[n_cross].winding = e.winding;
            n_cross++;
        }
        
        sort_crossings_by_x(crossings, n_cross);
        
        // Merge near-coincident
        const fixed_t merge_threshold = FIXED_ONE >> 3;
        size_t merged = 0;
        for (size_t ci = 1; ci < n_cross; ci++) {
            if (crossings[ci].x - crossings[merged].x < merge_threshold) {
                crossings[merged].winding += crossings[ci].winding;
            } else {
                merged++;
                if (merged != ci) crossings[merged] = crossings[ci];
            }
        }
        n_cross = merged + 1;
        
        printf("  sub=%d: %zu crossings:", sub, n_cross);
        int winding = 0;
        for (size_t ci = 0; ci < n_cross; ci++) {
            winding += crossings[ci].winding;
            printf(" [x=%d w=%d→%d]", crossings[ci].x >> FRAC_BITS, crossings[ci].winding, winding);
        }
        printf("\n");
    }
    
    free(font_data);
    return 0;
}

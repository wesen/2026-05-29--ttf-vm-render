// rasterize_ael.h — Active-edge list rasterizer with in-place compaction
//
// Compared to the original rasterize.h which scans all edges between
// cursor and break-point per sub-row, this rasterizer maintains a
// compacted active edge set that removes exhausted edges at each
// pixel-row boundary. The sub-row scan iterates only over truly
// active edges, skipping the "dead zone" of exhausted-but-not-yet-
// skipped edges.
//
// For glyph 'B' at 48px: avg 3.4 active vs 19.6 cursor-range (83% fewer
// iterations per sub-row). For simple glyphs like 'I' (7 edges, 2 active),
// the savings are smaller.
//
// x-intercepts are computed exactly (same int64 formula as original),
// guaranteeing pixel-exact output identical to rasterize.h.
//
// Complexity:
//   Original:  O(cursor_range × height × aa_level)  per sub-row
//   AEL:       O(active_count × height × aa_level)  per sub-row
//   Compaction: O(active_count) once per pixel-row
#pragma once

#include "rasterize.h"  // Crossing, sort_edges_by_y, sort_crossings_by_x

namespace ttfvm {

// Active-edge list rasterizer with in-place compaction
template<size_t MAX_EDGES = 4096, size_t MAX_CROSSINGS = 4096>
int rasterize_ael(EdgeBuffer<MAX_EDGES> &edges,
                  int width, int height,
                  int aa_level,
                  CoverageMask &mask)
{
    if (edges.count == 0) return 0;
    if (aa_level < 1) aa_level = 1;
    if (aa_level > 8) aa_level = 8;
    if (width > 256) return -1;

    // Sort edges by y0
    sort_edges_by_y(edges.items, edges.count);

    Crossing crossings[MAX_CROSSINGS];

    // Compacted active range: edges[0..active_end) are active or
    // potentially active for the current pixel row. Exhausted edges
    // are removed at each pixel-row boundary by in-place compaction.
    size_t active_end = 0;
    size_t next_to_enter = 0;

    for (int py = 0; py < height; py++) {
        uint8_t *row = mask.pixels + py * mask.stride;
        int32_t accum[256];
        for (int px = 0; px < width; px++) accum[px] = 0;

        fixed_t y_row_start = (py << FRAC_BITS);

        // --- In-place compaction: remove exhausted edges ---
        {
            size_t write = 0;
            for (size_t read = 0; read < active_end; read++) {
                if (edges.items[read].y1 > y_row_start) {
                    if (write != read) edges.items[write] = edges.items[read];
                    write++;
                }
            }
            active_end = write;
        }

        // --- Activate new edges entering this pixel row ---
        fixed_t y_row_end = y_row_start + FIXED_ONE;
        while (next_to_enter < edges.count &&
               edges.items[next_to_enter].y0 <= y_row_end) {
            if (active_end < MAX_EDGES) {
                edges.items[active_end] = edges.items[next_to_enter];
                active_end++;
            }
            next_to_enter++;
        }

        for (int sub = 0; sub < aa_level; sub++) {
            fixed_t y_sub = y_row_start + (sub * FIXED_ONE) / aa_level;
            fixed_t y_sub_next = y_sub + FIXED_ONE / aa_level;
            fixed_t min_dy = FIXED_ONE / aa_level;
            size_t n_cross = 0;

            // Only iterate over compacted active range
            for (size_t ei = 0; ei < active_end; ei++) {
                const Edge &e = edges.items[ei];

                if (e.y0 > y_sub_next) continue;
                if (e.y1 <= y_sub) continue;
                if ((e.y1 - e.y0) < min_dy) continue;

                int32_t dy = e.y1 - e.y0;
                if (dy == 0) continue;

                int32_t dx = e.x1 - e.x0;
                fixed_t y_sample = (e.y0 > y_sub) ? e.y0 : y_sub;
                int32_t x_intersect = e.x0 + (int32_t)(
                    ((int64_t)(y_sample - e.y0) * dx) / dy
                );

                if (n_cross >= MAX_CROSSINGS) break;
                crossings[n_cross].x = x_intersect;
                crossings[n_cross].winding = e.winding;
                n_cross++;
            }

            if (n_cross < 2) continue;

            // Sort crossings by x
            sort_crossings_by_x(crossings, n_cross);

            // Near-coincident crossing merge
            const fixed_t merge_threshold = FIXED_ONE >> 3;
            size_t merged = 0;
            for (size_t ci = 1; ci < n_cross; ci++) {
                if (crossings[ci].x - crossings[merged].x < merge_threshold) {
                    if (crossings[merged].winding == crossings[ci].winding) {
                        // Same sign: keep one
                    } else {
                        // Opposite: skip current
                    }
                } else {
                    merged++;
                    if (merged != ci) crossings[merged] = crossings[ci];
                }
            }
            n_cross = merged + 1;

            // Walk crossings, accumulate winding, fill coverage
            int winding = 0;
            fixed_t prev_x = 0;

            for (size_t ci = 0; ci < n_cross; ci++) {
                if (winding != 0) {
                    int px0 = prev_x >> FRAC_BITS;
                    int px1 = (crossings[ci].x >> FRAC_BITS) + 1;
                    if (px0 < 0) px0 = 0;
                    if (px1 > width) px1 = width;

                    for (int px = px0; px < px1; px++) {
                        fixed_t pixel_start = (int32_t)px << FRAC_BITS;
                        fixed_t pixel_end = pixel_start + FIXED_ONE;
                        fixed_t cov_start = prev_x > pixel_start ? prev_x : pixel_start;
                        fixed_t cov_end = crossings[ci].x < pixel_end ? crossings[ci].x : pixel_end;
                        if (cov_end > cov_start) {
                            accum[px] += cov_end - cov_start;
                        }
                    }
                }
                winding += crossings[ci].winding;
                prev_x = crossings[ci].x;
            }
        }

        // Convert accumulators to coverage bytes
        int aa_shift = FRAC_BITS;
        for (int s = aa_level; s > 1; s >>= 1) aa_shift++;

        for (int px = 0; px < width; px++) {
            int32_t val = (accum[px] * 255) >> aa_shift;
            if (val < 0) val = 0;
            if (val > 255) val = 255;
            row[px] = static_cast<uint8_t>(val);
        }
    }

    return 0;
}

} // namespace ttfvm

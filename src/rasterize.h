// rasterize.h — Scanline rasterizer: edge list → coverage mask
#pragma once

#include "vm_types.h"

namespace ttfvm {

// Sort edges by their topmost Y (ascending) for rasterizer processing.
// We normalize edges so y0 <= y1, but we do NOT change the winding sign
// because the winding already encodes the correct fill direction after
// any Y-flip transformations applied earlier.
//
// IMPORTANT: after this normalize, the winding may not match the
// y-direction of the edge. This is intentional — the winding encodes
// the contour direction, not the edge direction.
inline void sort_edges_by_y(Edge *edges, size_t n) {
    // Normalize: ensure y0 <= y1.
    for (size_t i = 0; i < n; i++) {
        if (edges[i].y0 > edges[i].y1) {
            fixed_t tmp;
            tmp = edges[i].x0; edges[i].x0 = edges[i].x1; edges[i].x1 = tmp;
            tmp = edges[i].y0; edges[i].y0 = edges[i].y1; edges[i].y1 = tmp;
        }
    }
    // Insertion sort by y0
    for (size_t i = 1; i < n; i++) {
        Edge key = edges[i];
        size_t j = i;
        while (j > 0 && edges[j-1].y0 > key.y0) {
            edges[j] = edges[j-1];
            j--;
        }
        edges[j] = key;
    }
    // After normalization, all edges go from top (y0) to bottom (y1).
    // Negate winding on swap to preserve the original crossing direction.
    for (size_t i = 0; i < n; i++) {
        if (edges[i].y0 > edges[i].y1) {
            fixed_t tmp;
            tmp = edges[i].x0; edges[i].x0 = edges[i].x1; edges[i].x1 = tmp;
            tmp = edges[i].y0; edges[i].y0 = edges[i].y1; edges[i].y1 = tmp;
            edges[i].winding = -edges[i].winding;  // negate on swap
        }
    }
}

// Crossing record: x-position + winding at a scanline
struct Crossing {
    fixed_t x;
    int     winding;
};

// Sort crossings by x (insertion sort)
inline void sort_crossings_by_x(Crossing *crossings, size_t n) {
    for (size_t i = 1; i < n; i++) {
        Crossing key = crossings[i];
        size_t j = i;
        while (j > 0 && crossings[j-1].x > key.x) {
            crossings[j] = crossings[j-1];
            j--;
        }
        crossings[j] = key;
    }
}

// Rasterize an edge buffer into a coverage mask.
//
// Anti-aliasing: subdivide each pixel row into aa_level sub-rows
// and average the coverage. aa_level=1 means aliased, 4 or 8 for AA.
//
// Near-horizontal edges (dy < one sub-row) are dropped to avoid
// spurious single-sub-row crossings that create gray artifacts
// at counter boundaries.
//
// The mask must be pre-allocated with dimensions width × height,
// stride >= width.
//
// The edges are consumed (modified by sort). Caller should copy
// if the edge buffer must be preserved.

template<size_t MAX_EDGES = 4096, size_t MAX_CROSSINGS = 4096>
int rasterize(EdgeBuffer<MAX_EDGES> &edges,
              int width, int height,
              int aa_level,
              CoverageMask &mask)
{
    if (edges.count == 0) return 0;
    if (aa_level < 1) aa_level = 1;
    if (aa_level > 8) aa_level = 8;

    // Sort edges by y0
    sort_edges_by_y(edges.items, edges.count);

    // Allocate crossing array on the stack (static)
    Crossing crossings[MAX_CROSSINGS];

    // For each pixel row, compute coverage from sub-rows
    for (int py = 0; py < height; py++) {
        uint8_t *row = mask.pixels + py * mask.stride;
        int32_t accum[256];  // per-pixel accumulator, max width 256
        if (width > 256) return -1;  // width too large for static alloc

        for (int px = 0; px < width; px++) {
            accum[px] = 0;
        }

        for (int sub = 0; sub < aa_level; sub++) {
            // Sub-pixel y position in 26.6
            // Top of pixel row py = py << FRAC_BITS
            // Sub-row offset: sub * (FIXED_ONE / aa_level)
            fixed_t y_sub = (py << FRAC_BITS) + (sub * FIXED_ONE) / aa_level;
            fixed_t y_sub_next = (py << FRAC_BITS) + ((sub + 1) * FIXED_ONE) / aa_level;

            // Collect active edges at this sub-row
            // Minimum Y extent for an edge to contribute: one sub-row height.
            // Edges with smaller dy are nearly-horizontal artifacts from Bézier
            // flattening that cause spurious single-sub-row fill (gray lines).
            fixed_t min_dy = FIXED_ONE / aa_level;  // one sub-row in 26.6
            size_t n_cross = 0;

            for (size_t ei = 0; ei < edges.count; ei++) {
                const Edge &e = edges.items[ei];

                // Edge must intersect this sub-row
                if (e.y0 > y_sub_next) break;  // sorted by y0, no more relevant
                if (e.y1 <= y_sub) continue;    // edge ends above sub-row

                // Skip near-horizontal edges (dy < 1 sub-row)
                // These create single-sub-row spurious crossings
                if ((e.y1 - e.y0) < min_dy) continue;

                // Compute x-intersection at y_sub
                // x = x0 + (y_sub - y0) * (x1 - x0) / (y1 - y0)
                // Use 64-bit to avoid overflow
                int32_t dy = e.y1 - e.y0;
                int32_t dx = e.x1 - e.x0;
                int32_t x_intersect;
                if (dy == 0) continue;  // shouldn't happen (normalized)

                x_intersect = e.x0 + (int32_t)(
                    ((int64_t)(y_sub - e.y0) * dx) / dy
                );

                if (n_cross >= MAX_CROSSINGS) break;
                crossings[n_cross].x = x_intersect;
                crossings[n_cross].winding = e.winding;
                n_cross++;
            }

            if (n_cross < 2) continue;  // need at least 2 crossings for a span

            // Sort crossings by x
            sort_crossings_by_x(crossings, n_cross);

            // Merge near-coincident crossings (within 1/8 pixel in 26.6).
            // When two edges cross at nearly the same x, the thin sliver between
            // them creates a single-sub-row fill artifact (gray line at counter
            // boundaries). Merging them eliminates the spurious fill.
            const fixed_t merge_threshold = FIXED_ONE >> 3;  // 0.125 px in 26.6
            size_t merged = 0;
            for (size_t ci = 1; ci < n_cross; ci++) {
                if (crossings[ci].x - crossings[merged].x < merge_threshold) {
                    // Near-coincident: merge winding values, keep the leftmost x
                    crossings[merged].winding += crossings[ci].winding;
                    // Don't advance merged — next crossing also compares to it
                } else {
                    merged++;
                    if (merged != ci) crossings[merged] = crossings[ci];
                }
            }
            n_cross = merged + 1;

            // Walk crossings, accumulate winding, fill coverage
            // Using NON-ZERO winding fill rule.
            // TTF convention: outer contours CW, inner CCW (Y-down screen space),
            // so the hole gets winding=0 and the filled area gets winding=±1.
            int winding = 0;
            fixed_t prev_x = 0;

            for (size_t ci = 0; ci < n_cross; ci++) {
                if (winding != 0) {
                    // We're inside a fill region from prev_x to crossings[ci].x
                    // Convert to pixel coordinates
                    int px0 = prev_x >> FRAC_BITS;
                    int px1 = crossings[ci].x >> FRAC_BITS;

                    // Clamp to mask bounds
                    if (px0 < 0) px0 = 0;
                    if (px1 > width) px1 = width;

                    for (int px = px0; px < px1; px++) {
                        // Compute coverage for this pixel
                        // Start within pixel: max(0, prev_x - px*FIXED_ONE)
                        // End within pixel: min(FIXED_ONE, crossings[ci].x - px*FIXED_ONE)
                        fixed_t pixel_start = (int32_t)px << FRAC_BITS;
                        fixed_t pixel_end = pixel_start + FIXED_ONE;

                        fixed_t cov_start = prev_x > pixel_start ? prev_x : pixel_start;
                        fixed_t cov_end = crossings[ci].x < pixel_end ? crossings[ci].x : pixel_end;

                        if (cov_end > cov_start) {
                            int32_t coverage = cov_end - cov_start;  // in 26.6 fractional pixels
                            accum[px] += coverage;
                        }
                    }
                }
                winding += crossings[ci].winding;
                prev_x = crossings[ci].x;
            }
        }

        // Convert accumulators to coverage bytes
        // Max possible accumulation: aa_level * FIXED_ONE per pixel
        // We want output range 0..255
        // coverage_byte = (accum * 255) / (aa_level * FIXED_ONE)
        // = (accum * 255) >> (FRAC_BITS + log2(aa_level))
        // For simplicity: accum * 255 / (aa_level * 64)
        int aa_shift = FRAC_BITS;  // divide by 64 for 26.6 → integer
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

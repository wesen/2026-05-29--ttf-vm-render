// vm_types.h — Fixed-point types and constants for the TTF glyph-outline VM
#pragma once

#include <cstdint>
#include <cstddef>

namespace ttfvm {

// 26.6 fixed-point: 26 integer bits, 6 fractional bits
// Value V represents V / 64.0 in pixels
// Range: approximately ±33.5 million pixels
static constexpr int FRAC_BITS   = 6;
static constexpr int32_t FIXED_ONE  = 1 << FRAC_BITS;       // 64
static constexpr int32_t FIXED_HALF = 1 << (FRAC_BITS - 1); // 32

using fixed_t = int32_t;  // 26.6 fixed-point

// 16.16 fixed-point for transform matrix elements
static constexpr int MAT_FRAC_BITS = 16;
static constexpr int32_t MAT_ONE   = 1 << MAT_FRAC_BITS;    // 65536

using matfixed_t = int32_t;  // 16.16 fixed-point

// 2×2 affine transform + translation
struct Transform {
    matfixed_t a, b;    // | a  b |
    matfixed_t c, d;    // | c  d |
    fixed_t   tx, ty;   // translation in 26.6

    static constexpr Transform identity() {
        return {MAT_ONE, 0, 0, MAT_ONE, 0, 0};
    }

    bool is_identity() const {
        return a == MAT_ONE && b == 0 && c == 0 && d == MAT_ONE && tx == 0 && ty == 0;
    }

    bool is_offset_only() const {
        return a == MAT_ONE && b == 0 && c == 0 && d == MAT_ONE;
    }

    // Apply transform to a font-unit coordinate pair, producing 26.6 output
    void apply(fixed_t in_x, fixed_t in_y, fixed_t &out_x, fixed_t &out_y) const {
        // in_x, in_y are in font units (integers).
        // We need: out = M * [in_x, in_y]^T + [tx, ty]
        // a,b,c,d are in 16.16; in_x is integer.
        // a*in_x is in 16.16; shift right by 10 to get 26.6
        out_x = tx + (fixed_t)(((int64_t)a * in_x + (int64_t)b * in_y) >> (MAT_FRAC_BITS - FRAC_BITS));
        out_y = ty + (fixed_t)(((int64_t)c * in_x + (int64_t)d * in_y) >> (MAT_FRAC_BITS - FRAC_BITS));
    }
};

// Compose two transforms: result = parent ∘ child
inline Transform compose_transforms(const Transform &parent, const Transform &child) {
    Transform result;
    result.a = (matfixed_t)(((int64_t)parent.a * child.a + (int64_t)parent.b * child.c) >> MAT_FRAC_BITS);
    result.b = (matfixed_t)(((int64_t)parent.a * child.b + (int64_t)parent.b * child.d) >> MAT_FRAC_BITS);
    result.c = (matfixed_t)(((int64_t)parent.c * child.a + (int64_t)parent.d * child.c) >> MAT_FRAC_BITS);
    result.d = (matfixed_t)(((int64_t)parent.c * child.b + (int64_t)parent.d * child.d) >> MAT_FRAC_BITS);
    result.tx = parent.tx + (fixed_t)(((int64_t)parent.a * child.tx + (int64_t)parent.b * child.ty) >> (MAT_FRAC_BITS - FRAC_BITS));
    result.ty = parent.ty + (fixed_t)(((int64_t)parent.c * child.tx + (int64_t)parent.d * child.ty) >> (MAT_FRAC_BITS - FRAC_BITS));
    return result;
}

// Scale a font-unit integer to 26.6 fixed-point
inline fixed_t scale_font_units(int32_t font_units, fixed_t scale) {
    return (fixed_t)(((int64_t)font_units * scale) >> FRAC_BITS);
}

// Edge record: a single scanline edge
struct Edge {
    fixed_t x0, y0;   // start point (26.6), always y0 <= y1
    fixed_t x1, y1;   // end point (26.6)
    int     winding;   // +1 or -1

    void normalize() {
        if (y0 > y1) {
            fixed_t tmp;
            tmp = x0; x0 = x1; x1 = tmp;
            tmp = y0; y0 = y1; y1 = tmp;
            winding = -winding;
        }
    }
};

// Static edge buffer — no heap allocation
template<size_t MAX_EDGES = 4096>
struct EdgeBuffer {
    Edge items[MAX_EDGES];
    size_t count = 0;

    void clear() { count = 0; }

    bool push(const Edge &e) {
        if (count >= MAX_EDGES) return false;
        items[count++] = e;
        return true;
    }

    bool emit(fixed_t x0, fixed_t y0, fixed_t x1, fixed_t y1) {
        if (y0 == y1) return true;  // horizontal — skip
        Edge e{x0, y0, x1, y1, (y1 > y0) ? 1 : -1};
        // Do NOT normalize here — the rasterizer needs the original
        // winding direction for correct fill calculation.
        return push(e);
    }

    const Edge *begin() const { return items; }
    const Edge *end() const { return items + count; }
};

// Coverage mask — caller provides the pixel buffer
struct CoverageMask {
    uint8_t *pixels = nullptr;
    int      width  = 0;
    int      height = 0;
    int      stride = 0;   // bytes per row (>= width)

    void clear() {
        if (!pixels) return;
        for (int row = 0; row < height; row++) {
            uint8_t *r = pixels + row * stride;
            for (int col = 0; col < width; col++) {
                r[col] = 0;
            }
        }
    }
};

} // namespace ttfvm

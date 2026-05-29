// vm_exec.h — VM interpreter: execute bytecode and emit edges
#pragma once

#include "vm_types.h"
#include "vm_ops.h"

namespace ttfvm {

// VM pen state
struct PenState {
    fixed_t x, y;    // current position (26.6)
    fixed_t sx, sy;  // contour start position (26.6)
};

// The VM state for glyph execution
template<size_t MAX_EDGES = 4096, size_t MAX_XFORM_DEPTH = 8>
struct GlyphVM {
    PenState      pen;
    fixed_t       scale;         // font-units → 26.6 scale
    Transform     xform;
    Transform     xform_stack[MAX_XFORM_DEPTH];
    int           xform_depth = 0;
    EdgeBuffer<MAX_EDGES> &edges;
    const uint8_t *pc;           // program counter

    // Reference to compiled glyph bytecode table (for CALL ops)
    struct GlyphBytecode {
        const uint8_t *data;
        size_t         size;
    };
    const GlyphBytecode *glyph_table = nullptr;
    size_t                glyph_count = 0;

    explicit GlyphVM(EdgeBuffer<MAX_EDGES> &eb) : edges(eb) {}

    void reset() {
        pen = {0, 0, 0, 0};
        xform = Transform::identity();
        xform_depth = 0;
        edges.clear();
    }

    // Apply scale + 2×2 matrix (no translation) to a font-unit delta.
    // This gives a relative displacement in 26.6, suitable for adding to pen.
    void apply_relative_delta(int32_t dx, int32_t dy, fixed_t &out_dx, fixed_t &out_dy) const {
        fixed_t sx = scale_font_units(dx, scale);
        fixed_t sy = scale_font_units(dy, scale);
        if (xform.is_offset_only()) {
            out_dx = sx;
            out_dy = sy;
        } else {
            out_dx = (fixed_t)(((int64_t)xform.a * sx + (int64_t)xform.b * sy) >> MAT_FRAC_BITS);
            out_dy = (fixed_t)(((int64_t)xform.c * sx + (int64_t)xform.d * sy) >> MAT_FRAC_BITS);
        }
    }

    // Single-axis delta (HLINE/VLINE)
    fixed_t apply_relative_dx(int32_t dx) const {
        fixed_t sx = scale_font_units(dx, scale);
        if (xform.is_offset_only()) return sx;
        return (fixed_t)(((int64_t)xform.a * sx) >> MAT_FRAC_BITS);
    }

    fixed_t apply_relative_dy(int32_t dy) const {
        fixed_t sy = scale_font_units(dy, scale);
        if (xform.is_offset_only()) return sy;
        return (fixed_t)(((int64_t)xform.d * sy) >> MAT_FRAC_BITS);
    }

    // VM primitive: MOVE — start a new contour
    // MOVE uses delta from (0,0) in font-unit space, so we treat it
    // as an absolute position (origin + delta) with full transform.
    // But in our delta-encoded bytecode, MOVE_I16 dx dy means
    // move the pen by (dx, dy) font units from current position.
    void vm_move(int32_t dx, int32_t dy) {
        fixed_t ddx, ddy;
        apply_relative_delta(dx, dy, ddx, ddy);
        pen.x += ddx;
        pen.y += ddy;
        pen.sx = pen.x;
        pen.sy = pen.y;
    }

    // VM primitive: LINE — draw line, emit edge
    void vm_line(int32_t dx, int32_t dy) {
        fixed_t ddx, ddy;
        apply_relative_delta(dx, dy, ddx, ddy);
        fixed_t new_x = pen.x + ddx;
        fixed_t new_y = pen.y + ddy;
        edges.emit(pen.x, pen.y, new_x, new_y);
        pen.x = new_x;
        pen.y = new_y;
    }

    // VM primitive: HLINE — horizontal line (no edge)
    void vm_hline(int32_t dx) {
        pen.x += apply_relative_dx(dx);
    }

    // VM primitive: VLINE — vertical line (emit edge)
    void vm_vline(int32_t dy) {
        fixed_t new_y = pen.y + apply_relative_dy(dy);
        edges.emit(pen.x, pen.y, pen.x, new_y);
        pen.y = new_y;
    }

    // VM primitive: CLOSE — close contour (line back to start)
    void vm_close() {
        if (pen.x != pen.sx || pen.y != pen.sy) {
            edges.emit(pen.x, pen.y, pen.sx, pen.sy);
        }
        pen.x = pen.sx;
        pen.y = pen.sy;
    }

    // Forward declaration for recursive execution
    void execute(const uint8_t *bytecode);

    // VM primitive: CALL — execute sub-glyph
    void vm_call(uint16_t glyph_id) {
        if (xform_depth >= (int)MAX_XFORM_DEPTH) return;  // stack overflow guard
        xform_stack[xform_depth++] = xform;
        // xform stays the same for CALL (no offset/transform change)

        if (glyph_id < glyph_count && glyph_table[glyph_id].data) {
            execute(glyph_table[glyph_id].data);
        }

        xform = xform_stack[--xform_depth];
    }

    void vm_call_xy(uint16_t glyph_id, int32_t dx, int32_t dy) {
        if (xform_depth >= (int)MAX_XFORM_DEPTH) return;
        xform_stack[xform_depth++] = xform;
        // Add scaled offset to the transform's translation
        // The dx/dy are in font units, and the transform's tx/ty are in 26.6
        xform.tx += scale_font_units(dx, scale);
        xform.ty += scale_font_units(dy, scale);

        if (glyph_id < glyph_count && glyph_table[glyph_id].data) {
            execute(glyph_table[glyph_id].data);
        }

        xform = xform_stack[--xform_depth];
    }

    void vm_call_mat(uint16_t glyph_id, int16_t a, int16_t b,
                      int16_t c, int16_t d, int16_t dx, int16_t dy) {
        if (xform_depth >= (int)MAX_XFORM_DEPTH) return;
        xform_stack[xform_depth++] = xform;

        // Component transform in 2.14 → 16.16
        Transform comp{
            static_cast<matfixed_t>(a) << 2,
            static_cast<matfixed_t>(b) << 2,
            static_cast<matfixed_t>(c) << 2,
            static_cast<matfixed_t>(d) << 2,
            scale_font_units(dx, scale),
            scale_font_units(dy, scale)
        };
        xform = compose_transforms(xform, comp);

        if (glyph_id < glyph_count && glyph_table[glyph_id].data) {
            execute(glyph_table[glyph_id].data);
        }

        xform = xform_stack[--xform_depth];
    }
};

} // namespace ttfvm

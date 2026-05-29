// vm_quad.h — Quadratic Bézier flattening to edges
// + VM execute loop (ties vm_exec.h + vm_quad.h together)
#pragma once

#include "vm_exec.h"

namespace ttfvm {

// Flatten a quadratic Bézier curve into edges using adaptive
// recursive midpoint subdivision.
//
// The curve is defined by:
//   P0 = (x0, y0) — start (current point)
//   P1 = (cx, cy) — control point
//   P2 = (x2, y2) — end point
//
// All coordinates are in 26.6 fixed-point.
//
// Tolerance: if the control point's perpendicular distance from the
// line P0→P2 is less than ~0.5 pixel, approximate as a single edge.

static constexpr int QUAD_TOLERANCE_FRAC = 5;  // 0.5 pixel in 26.6 = 32 = 1<<5
static constexpr int QUAD_MAX_DEPTH = 8;       // prevent stack overflow

template<size_t MAX_EDGES>
void flatten_quad_to_edges(EdgeBuffer<MAX_EDGES> &buf,
                            fixed_t x0, fixed_t y0,
                            fixed_t cx, fixed_t cy,
                            fixed_t x2, fixed_t y2,
                            int depth = 0)
{
    // Compute deviation using cross product
    // |cross| = |(P1-P0) × (P2-P0)|
    // For the check: cross² < len_sq * tolerance²
    int64_t ddx = static_cast<int64_t>(x2) - x0;
    int64_t ddy = static_cast<int64_t>(y2) - y0;
    int64_t cross = (static_cast<int64_t>(cx) - x0) * ddy
                   - (static_cast<int64_t>(cy) - y0) * ddx;
    int64_t len_sq = ddx * ddx + ddy * ddy;

    // Tolerance: 0.5 pixel in 26.6 = 32 = (1 << FRAC_BITS) / 2
    // tolerance² = 32² = 1024 = (1 << 10)
    // cross² / len_sq < tolerance²
    // cross² < len_sq * tolerance²
    // Avoid division; compare cross² against len_sq * tolerance²
    int64_t tol_sq = 1 << (2 * (FRAC_BITS - 1));  // (FIXED_HALF)² = 1024

    if (depth >= QUAD_MAX_DEPTH || (len_sq > 0 && cross * cross < len_sq * tol_sq) || len_sq == 0) {
        // Nearly straight or max depth: emit single edge
        buf.emit(x0, y0, x2, y2);
        return;
    }

    // Subdivide at t=0.5 using midpoint de Casteljau
    // m01 = (P0 + P1) / 2
    // m12 = (P1 + P2) / 2
    // mm  = (m01 + m12) / 2 = midpoint on the curve at t=0.5
    fixed_t m01x = (x0 + cx) >> 1;
    fixed_t m01y = (y0 + cy) >> 1;
    fixed_t m12x = (cx + x2) >> 1;
    fixed_t m12y = (cy + y2) >> 1;
    fixed_t mmx  = (m01x + m12x) >> 1;
    fixed_t mmy  = (m01y + m12y) >> 1;

    // Recurse on left and right halves
    flatten_quad_to_edges(buf, x0, y0, m01x, m01y, mmx, mmy, depth + 1);
    flatten_quad_to_edges(buf, mmx, mmy, m12x, m12y, x2, y2, depth + 1);
}

// VM primitive: QUAD — flatten quadratic Bézier and emit edges
template<size_t MAX_EDGES, size_t MAX_XFORM_DEPTH>
void vm_quad(GlyphVM<MAX_EDGES, MAX_XFORM_DEPTH> &vm,
             int32_t dcx, int32_t dcy, int32_t dx, int32_t dy)
{
    // Deltas are relative to current pen, in font units.
    // Apply scale + 2×2 matrix (no translation) to get 26.6 deltas,
    // then add to current pen position.
    fixed_t delta_ctrl_x, delta_ctrl_y, delta_end_x, delta_end_y;
    vm.apply_relative_delta(dcx, dcy, delta_ctrl_x, delta_ctrl_y);
    vm.apply_relative_delta(dx, dy, delta_end_x, delta_end_y);

    fixed_t ctrl_x = vm.pen.x + delta_ctrl_x;
    fixed_t ctrl_y = vm.pen.y + delta_ctrl_y;
    fixed_t end_x  = vm.pen.x + delta_end_x;
    fixed_t end_y  = vm.pen.y + delta_end_y;

    flatten_quad_to_edges(vm.edges, vm.pen.x, vm.pen.y, ctrl_x, ctrl_y, end_x, end_y);

    vm.pen.x = end_x;
    vm.pen.y = end_y;
}

// --- VM Execute Loop ---

template<size_t MAX_EDGES, size_t MAX_XFORM_DEPTH>
void GlyphVM<MAX_EDGES, MAX_XFORM_DEPTH>::execute(const uint8_t *bytecode) {
    BytecodeReader reader(bytecode);

    while (true) {
        uint8_t op = reader.read_u8();

        switch (op) {
        case OP_END:
            return;

        case OP_MOVE_I16: {
            int16_t dx = reader.read_i16();
            int16_t dy = reader.read_i16();
            vm_move(dx, dy);
            break;
        }

        case OP_LINE_I16: {
            int16_t dx = reader.read_i16();
            int16_t dy = reader.read_i16();
            vm_line(dx, dy);
            break;
        }

        case OP_QUAD_I16: {
            int16_t dcx = reader.read_i16();
            int16_t dcy = reader.read_i16();
            int16_t dx  = reader.read_i16();
            int16_t dy  = reader.read_i16();
            ttfvm::vm_quad(*this, dcx, dcy, dx, dy);
            break;
        }

        case OP_HLINE_I16: {
            int16_t dx = reader.read_i16();
            vm_hline(dx);
            break;
        }

        case OP_VLINE_I16: {
            int16_t dy = reader.read_i16();
            vm_vline(dy);
            break;
        }

        case OP_MOVE_I8: {
            int8_t dx = reader.read_i8();
            int8_t dy = reader.read_i8();
            vm_move(dx, dy);
            break;
        }

        case OP_LINE_I8: {
            int8_t dx = reader.read_i8();
            int8_t dy = reader.read_i8();
            vm_line(dx, dy);
            break;
        }

        case OP_QUAD_I8: {
            int8_t dcx = reader.read_i8();
            int8_t dcy = reader.read_i8();
            int8_t dx  = reader.read_i8();
            int8_t dy  = reader.read_i8();
            ttfvm::vm_quad(*this, dcx, dcy, dx, dy);
            break;
        }

        case OP_HLINE_I8: {
            int8_t dx = reader.read_i8();
            vm_hline(dx);
            break;
        }

        case OP_VLINE_I8: {
            int8_t dy = reader.read_i8();
            vm_vline(dy);
            break;
        }

        case OP_CLOSE:
            vm_close();
            break;

        case OP_CALL: {
            uint16_t gid = reader.read_u16();
            vm_call(gid);
            break;
        }

        case OP_CALL_XY: {
            uint16_t gid = reader.read_u16();
            int16_t dx = reader.read_i16();
            int16_t dy = reader.read_i16();
            vm_call_xy(gid, dx, dy);
            break;
        }

        case OP_CALL_MAT: {
            uint16_t gid = reader.read_u16();
            int16_t a = reader.read_i16();
            int16_t b = reader.read_i16();
            int16_t c = reader.read_i16();
            int16_t d = reader.read_i16();
            int16_t dx = reader.read_i16();
            int16_t dy = reader.read_i16();
            vm_call_mat(gid, a, b, c, d, dx, dy);
            break;
        }

        default:
            // Unknown opcode — stop
            return;
        }
    }
}

} // namespace ttfvm

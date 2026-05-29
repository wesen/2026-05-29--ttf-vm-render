// vm_compile.h — Compile intermediate path representation into VM bytecode
#pragma once

#include "ttf_decode.h"
#include "vm_ops.h"

namespace ttfvm {

// Optimization passes
// All operate on a PathBuffer in-place.

template<size_t MAX_CMDS>
void opt_remove_zero_length(PathBuffer<MAX_CMDS> &path) {
    int32_t cur_x = 0, cur_y = 0;
    size_t write = 0;

    for (size_t i = 0; i < path.count; i++) {
        PathCmd &cmd = path.cmds[i];

        switch (cmd.op) {
        case PATH_MOVE:
            // Keep all moves
            cur_x = cmd.x; cur_y = cmd.y;
            path.cmds[write++] = cmd;
            break;

        case PATH_LINE:
            if (cmd.x != cur_x || cmd.y != cur_y) {
                cur_x = cmd.x; cur_y = cmd.y;
                path.cmds[write++] = cmd;
            }
            // else: zero-length line, drop
            break;

        case PATH_QUAD:
            // Keep all quads (even if endpoint == current, control might differ)
            cur_x = cmd.x; cur_y = cmd.y;
            path.cmds[write++] = cmd;
            break;

        case PATH_HLINE:
        case PATH_VLINE:
        case PATH_CLOSE:
        case PATH_COMPOUND_REF:
            path.cmds[write++] = cmd;
            if (cmd.op == PATH_HLINE) cur_x = cmd.x;
            else if (cmd.op == PATH_VLINE) cur_y = cmd.y;
            break;
        }
    }
    path.count = write;
}

template<size_t MAX_CMDS>
void opt_merge_collinear(PathBuffer<MAX_CMDS> &path) {
    // Track current point
    int32_t cur_x = 0, cur_y = 0;
    size_t write = 0;

    for (size_t i = 0; i < path.count; i++) {
        PathCmd &cmd = path.cmds[i];

        if (cmd.op == PATH_LINE && write > 0 && path.cmds[write-1].op == PATH_LINE) {
            // Check if two consecutive LINEs are collinear
            PathCmd &prev = path.cmds[write-1];
            // prev goes from some point to (prev.x, prev.y)
            // cmd goes from (prev.x, prev.y) to (cmd.x, cmd.y)
            // Direction of prev: (prev.x - cur_x_prev, prev.y - cur_y_prev)
            // But we don't track cur_x_prev easily here.
            // Simpler: check cross product of consecutive direction vectors.
            // We need the start point of prev. Let's track it differently.
            // For now, skip this optimization — it requires more bookkeeping.
            cur_x = cmd.x; cur_y = cmd.y;
            path.cmds[write++] = cmd;
        } else {
            if (cmd.op == PATH_MOVE)  { cur_x = cmd.x; cur_y = cmd.y; }
            else if (cmd.op == PATH_LINE || cmd.op == PATH_QUAD) { cur_x = cmd.x; cur_y = cmd.y; }
            else if (cmd.op == PATH_HLINE) { cur_x = cmd.x; }
            else if (cmd.op == PATH_VLINE) { cur_y = cmd.y; }

            path.cmds[write++] = cmd;
        }
    }
    path.count = write;
}

template<size_t MAX_CMDS>
void opt_detect_hv_lines(PathBuffer<MAX_CMDS> &path) {
    int32_t cur_x = 0, cur_y = 0;

    for (size_t i = 0; i < path.count; i++) {
        PathCmd &cmd = path.cmds[i];

        if (cmd.op == PATH_LINE) {
            int32_t dx = cmd.x - cur_x;
            int32_t dy = cmd.y - cur_y;

            if (dy == 0 && dx != 0) {
                cmd.op = PATH_HLINE;
            } else if (dx == 0 && dy != 0) {
                cmd.op = PATH_VLINE;
            }
        }

        // Update current point
        switch (cmd.op) {
        case PATH_MOVE:  cur_x = cmd.x; cur_y = cmd.y; break;
        case PATH_LINE:  cur_x = cmd.x; cur_y = cmd.y; break;
        case PATH_QUAD:  cur_x = cmd.x; cur_y = cmd.y; break;
        case PATH_HLINE: cur_x = cmd.x; break;
        case PATH_VLINE: cur_y = cmd.y; break;
        default: break;
        }
    }
}

// Compute the signed area of a contour.
// Positive = counterclockwise (Y-up), negative = clockwise (Y-up).
// Uses the shoelace formula on the path commands.
// Returns the signed area * 2 (avoids division by 2 until needed).
int64_t contour_signed_area_2x(const PathCmd *cmds, size_t start, size_t end) {
    int64_t area2x = 0;
    int32_t sx = 0, sy = 0;  // start of contour
    int32_t cx = 0, cy = 0;  // current point

    for (size_t i = start; i < end; i++) {
        const PathCmd &cmd = cmds[i];
        switch (cmd.op) {
        case PATH_MOVE:
            sx = cx = cmd.x; sy = cy = cmd.y;
            break;
        case PATH_LINE:
            // Shoelace contribution: (cx * cmd.y - cmd.x * cy)
            area2x += (int64_t)cx * cmd.y - (int64_t)cmd.x * cy;
            cx = cmd.x; cy = cmd.y;
            break;
        case PATH_QUAD: {
            // Approximate quadratic as line from (cx,cy) to (cmd.x,cmd.y)
            // This is good enough for winding direction determination.
            // For accuracy, we could subdivide, but the sign won't change.
            area2x += (int64_t)cx * cmd.y - (int64_t)cmd.x * cy;
            cx = cmd.x; cy = cmd.y;
            break;
        }
        case PATH_HLINE:
            cx = cmd.x;  // no area contribution (dy=0)
            break;
        case PATH_VLINE:
            area2x += (int64_t)cx * cmd.y - (int64_t)cmd.x * cy;
            cy = cmd.y;
            break;
        case PATH_CLOSE:
            // Close back to start
            if (cx != sx || cy != sy) {
                area2x += (int64_t)cx * sy - (int64_t)sx * cy;
            }
            cx = sx; cy = sy;
            break;
        default:
            break;
        }
    }
    return area2x;
}

// Normalize contour winding directions.
// TTF convention (Y-up): outer contours are counterclockwise (positive area),
// inner contours are clockwise (negative area).
// If a contour has the wrong winding, reverse it.
//
// Strategy: find contour boundaries (MOVE/CLOSE pairs), compute signed area
// for each, and reverse contours with the wrong sign.
// For TTF with Y-up:
//   - If the outermost contour has negative area (CW in Y-up = CCW in screen),
//     we consider that the base direction and reverse all inner contours.
//   - The convention depends on the font. We normalize so that the outermost
//     contour is CCW in Y-up (positive area) and inner contours are CW (negative).
template<size_t MAX_CMDS>
void opt_normalize_winding(PathBuffer<MAX_CMDS> &path) {
    // Find contour boundaries
    struct ContourRange { size_t start; size_t end; int64_t area2x; };
    ContourRange contours[64];
    int n_contours = 0;

    size_t contour_start = 0;
    for (size_t i = 0; i < path.count; i++) {
        if (path.cmds[i].op == PATH_CLOSE) {
            if (n_contours < 64) {
                contours[n_contours].start = contour_start;
                contours[n_contours].end = i + 1;  // include CLOSE
                contours[n_contours].area2x = contour_signed_area_2x(
                    path.cmds, contour_start, i + 1);
                n_contours++;
            }
            contour_start = i + 1;
        }
    }

    if (n_contours == 0) return;

    // For TTF (Y-up), the standard convention is:
    //   outer contour: counterclockwise = positive area (Y-up)
    //   inner contour: clockwise = negative area (Y-up)
    //
    // But many fonts use the opposite convention. The key invariant is:
    //   outer and inner contours must have OPPOSITE signs.
    //
    // We normalize: the first (outermost) contour sets the reference direction,
    // and all subsequent contours must have the opposite sign.
    // If they don't, we reverse them.

    // Actually, the simplest correct approach for non-zero winding:
    // Make all outer contours wind the same way (say positive area in Y-up)
    // and all inner contours wind the opposite way (negative area).
    //
    // Detection: a contour is "inner" if it's completely contained within
    // an outer contour. That's expensive to compute. Simpler heuristic:
    // the first contour is outer, and contours with opposite sign from the
    // first are inner. If they have the same sign as the first, reverse them.
    //
    // This works for most simple glyphs (O, A, etc.) but fails for
    // complex overlapping contours. Good enough for v1.

    int64_t outer_area2x = contours[0].area2x;

    for (int c = 1; c < n_contours; c++) {
        // Inner contours should have the opposite sign from the outer.
        // If they have the same sign, reverse them.
        if ((contours[c].area2x > 0 && outer_area2x > 0) ||
            (contours[c].area2x < 0 && outer_area2x < 0)) {
            // Reverse this contour's path commands
            // (excluding the MOVE at start and CLOSE at end)
            size_t s = contours[c].start;
            size_t e = contours[c].end - 1;  // index of CLOSE

            // The MOVE gives the start point. We need to reverse the
            // path between MOVE and CLOSE.
            // MOVE (sx, sy) → A → B → C → CLOSE
            // Reversed: MOVE (sx, sy) → C → B → A → CLOSE
            // But the coordinates need to be recalculated as absolute positions.

            // Collect absolute positions of all points in the contour
            int32_t pts[1024][2];  // x, y pairs
            int n_pts = 0;
            int32_t cx = path.cmds[s].x, cy = path.cmds[s].y;  // MOVE position

            pts[n_pts][0] = cx;
            pts[n_pts][1] = cy;
            n_pts++;

            for (size_t i = s + 1; i < e; i++) {
                // Skip MOVE (already handled), use LINE/QUAD/HLINE/VLINE endpoints
                PathCmd &cmd = path.cmds[i];
                switch (cmd.op) {
                case PATH_LINE:
                case PATH_QUAD:
                    cx = cmd.x; cy = cmd.y;
                    pts[n_pts][0] = cx;
                    pts[n_pts][1] = cy;
                    n_pts++;
                    break;
                case PATH_HLINE:
                    cx = cmd.x;
                    pts[n_pts][0] = cx;
                    pts[n_pts][1] = cy;
                    n_pts++;
                    break;
                case PATH_VLINE:
                    cy = cmd.y;
                    pts[n_pts][0] = cx;
                    pts[n_pts][1] = cy;
                    n_pts++;
                    break;
                default: break;
                }
            }

            // Reverse: visit points in reverse order
            // New MOVE is still the same start point
            // Then: pts[n_pts-1], pts[n_pts-2], ..., pts[1]
            // Then CLOSE back to pts[0]
            size_t wi = s + 1;  // write index (after MOVE)

            // The MOVE stays the same
            // path.cmds[s] is already MOVE (pts[0])

            for (int pi = n_pts - 1; pi >= 1 && wi < e; pi--, wi++) {
                PathCmd &cmd = path.cmds[wi];
                // Determine what type of segment to use
                // For simplicity, convert everything to LINE on reversal
                // (quadratics become approximated — we could preserve them
                // but that's complex for the reversal case)
                cmd.op = PATH_LINE;
                cmd.x = pts[pi][0];
                cmd.y = pts[pi][1];
                cmd.cx = 0;
                cmd.cy = 0;
            }

            // Fill any remaining slots with the CLOSE
            while (wi < e) {
                // Extra slots from QUAD→LINE conversion: just duplicate the last point
                path.cmds[wi] = path.cmds[wi - 1];
                wi++;
            }
        }
    }
}

// Compile a PathBuffer into bytecode
template<size_t MAX_CMDS = 2048, size_t MAX_BYTECODE = 4096>
int compile_glyph(const PathBuffer<MAX_CMDS> &path, BytecodeWriter<MAX_BYTECODE> &bc) {
    int32_t cur_x = 0, cur_y = 0;

    for (size_t i = 0; i < path.count; i++) {
        const PathCmd &cmd = path.cmds[i];

        switch (cmd.op) {
        case PATH_MOVE: {
            int32_t dx = cmd.x - cur_x;
            int32_t dy = cmd.y - cur_y;
            if (bc.fits_i8(dx) && bc.fits_i8(dy)) {
                bc.op(OP_MOVE_I8);
                bc.i8(static_cast<int8_t>(dx));
                bc.i8(static_cast<int8_t>(dy));
            } else {
                bc.op(OP_MOVE_I16);
                bc.i16(static_cast<int16_t>(dx));
                bc.i16(static_cast<int16_t>(dy));
            }
            cur_x = cmd.x; cur_y = cmd.y;
            break;
        }

        case PATH_LINE: {
            int32_t dx = cmd.x - cur_x;
            int32_t dy = cmd.y - cur_y;
            if (bc.fits_i8(dx) && bc.fits_i8(dy)) {
                bc.op(OP_LINE_I8);
                bc.i8(static_cast<int8_t>(dx));
                bc.i8(static_cast<int8_t>(dy));
            } else {
                bc.op(OP_LINE_I16);
                bc.i16(static_cast<int16_t>(dx));
                bc.i16(static_cast<int16_t>(dy));
            }
            cur_x = cmd.x; cur_y = cmd.y;
            break;
        }

        case PATH_QUAD: {
            int32_t dcx = cmd.cx - cur_x;
            int32_t dcy = cmd.cy - cur_y;
            int32_t dx  = cmd.x - cur_x;
            int32_t dy  = cmd.y - cur_y;
            if (bc.fits_i8(dcx) && bc.fits_i8(dcy) &&
                bc.fits_i8(dx)  && bc.fits_i8(dy)) {
                bc.op(OP_QUAD_I8);
                bc.i8(static_cast<int8_t>(dcx));
                bc.i8(static_cast<int8_t>(dcy));
                bc.i8(static_cast<int8_t>(dx));
                bc.i8(static_cast<int8_t>(dy));
            } else {
                bc.op(OP_QUAD_I16);
                bc.i16(static_cast<int16_t>(dcx));
                bc.i16(static_cast<int16_t>(dcy));
                bc.i16(static_cast<int16_t>(dx));
                bc.i16(static_cast<int16_t>(dy));
            }
            cur_x = cmd.x; cur_y = cmd.y;
            break;
        }

        case PATH_HLINE: {
            int32_t dx = cmd.x - cur_x;
            if (bc.fits_i8(dx)) {
                bc.op(OP_HLINE_I8);
                bc.i8(static_cast<int8_t>(dx));
            } else {
                bc.op(OP_HLINE_I16);
                bc.i16(static_cast<int16_t>(dx));
            }
            cur_x = cmd.x;
            break;
        }

        case PATH_VLINE: {
            int32_t dy = cmd.y - cur_y;
            if (bc.fits_i8(dy)) {
                bc.op(OP_VLINE_I8);
                bc.i8(static_cast<int8_t>(dy));
            } else {
                bc.op(OP_VLINE_I16);
                bc.i16(static_cast<int16_t>(dy));
            }
            cur_y = cmd.y;
            break;
        }

        case PATH_CLOSE: {
            bc.op(OP_CLOSE);
            break;
        }

        case PATH_COMPOUND_REF: {
            const Transform &xf = cmd.xform;
            if (xf.is_identity()) {
                bc.op(OP_CALL);
                bc.u16(cmd.glyph_id);
            } else if (xf.is_offset_only()) {
                bc.op(OP_CALL_XY);
                bc.u16(cmd.glyph_id);
                bc.i16(static_cast<int16_t>(xf.tx));
                bc.i16(static_cast<int16_t>(xf.ty));
            } else {
                bc.op(OP_CALL_MAT);
                bc.u16(cmd.glyph_id);
                // Convert 16.16 matrix elements back to int16 for encoding
                // (F2Dot14-ish representation)
                bc.i16(static_cast<int16_t>(xf.a >> 2));  // 16.16 → 2.14
                bc.i16(static_cast<int16_t>(xf.b >> 2));
                bc.i16(static_cast<int16_t>(xf.c >> 2));
                bc.i16(static_cast<int16_t>(xf.d >> 2));
                bc.i16(static_cast<int16_t>(xf.tx));
                bc.i16(static_cast<int16_t>(xf.ty));
            }
            break;
        }
        }
    }

    bc.op(OP_END);
    return 0;
}

// Full compile pipeline: decode → optimize → compile
template<size_t MAX_CMDS = 2048, size_t MAX_BYTECODE = 4096>
int compile_glyph_full(const TTFont &font, uint16_t glyph_id,
                        PathBuffer<MAX_CMDS> &path,
                        BytecodeWriter<MAX_BYTECODE> &bc) {
    path.clear();
    bc.reset();

    int rc = decode_glyph(font, glyph_id, path);
    if (rc < 0) return rc;

    // Run optimization passes
    opt_remove_zero_length(path);
    // NOTE: opt_normalize_winding is DISABLED.
    // The TTF spec already defines correct contour directions for
    // non-zero winding fill: outer contours wind one way, inner contours
    // wind the opposite way. The normalization was reversing separate
    // outer contours (e.g., the lower circle of '8') because they had
    // the same sign as the first contour, which is wrong for glyphs
    // with multiple disconnected outer contours.
    // opt_normalize_winding(path);
    opt_detect_hv_lines(path);

    // Compile to bytecode
    return compile_glyph(path, bc);
}

} // namespace ttfvm

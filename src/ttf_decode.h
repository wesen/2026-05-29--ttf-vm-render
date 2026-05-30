// ttf_decode.h — Decode glyph outlines from the glyf table into intermediate path commands
#pragma once

#include "ttf_parse.h"
#include "vm_types.h"

namespace ttfvm {

// Path operation types (intermediate representation, not VM opcodes)
enum PathOpType : uint8_t {
    PATH_MOVE,
    PATH_LINE,
    PATH_QUAD,
    PATH_HLINE,
    PATH_VLINE,
    PATH_CLOSE,
    PATH_COMPOUND_REF
};

// A single path command in the intermediate representation
struct PathCmd {
    PathOpType op;
    int32_t x, y;     // endpoint (absolute, font units)
    int32_t cx, cy;   // control point (QUAD only, absolute, font units)
    // For COMPOUND_REF:
    uint16_t glyph_id;
    Transform xform;
};

// Static path buffer
template<size_t MAX_CMDS = 2048>
struct PathBuffer {
    PathCmd cmds[MAX_CMDS];
    size_t  count = 0;

    int32_t advance = 0;  // advance width in font units
    int32_t lsb     = 0;

    // Bounding box in font units
    int32_t x_min = 0, y_min = 0, x_max = 0, y_max = 0;

    void clear() { count = 0; advance = 0; lsb = 0; x_min = y_min = x_max = y_max = 0; }

    bool push(const PathCmd &cmd) {
        if (count >= MAX_CMDS) return false;
        cmds[count++] = cmd;
        return true;
    }

    bool push_move(int32_t x, int32_t y) {
        PathCmd c{};
        c.op = PATH_MOVE;
        c.x = x; c.y = y;
        return push(c);
    }

    bool push_line(int32_t x, int32_t y) {
        PathCmd c{};
        c.op = PATH_LINE;
        c.x = x; c.y = y;
        return push(c);
    }

    bool push_quad(int32_t cx_, int32_t cy_, int32_t x, int32_t y) {
        PathCmd c{};
        c.op = PATH_QUAD;
        c.cx = cx_; c.cy = cy_;
        c.x = x; c.y = y;
        return push(c);
    }

    bool push_close() {
        PathCmd c{};
        c.op = PATH_CLOSE;
        return push(c);
    }

    bool push_compound(uint16_t gid, const Transform &xf) {
        PathCmd c{};
        c.op = PATH_COMPOUND_REF;
        c.glyph_id = gid;
        c.xform = xf;
        return push(c);
    }
};

// Decode a simple glyph outline from glyf data
// Returns 0 on success, negative on error
template<size_t MAX_CMDS = 2048>
int decode_simple_glyph(const uint8_t *glyf_entry, PathBuffer<MAX_CMDS> &path) {
    const uint8_t *p = glyf_entry;

    int16_t n_contours = read_i16(p); p += 2;
    // Bounding box
    path.x_min = read_i16(p); p += 2;
    path.y_min = read_i16(p); p += 2;
    path.x_max = read_i16(p); p += 2;
    path.y_max = read_i16(p); p += 2;

    if (n_contours <= 0) return -1;  // should not happen for simple glyphs

    // Read contour end-point indices
    uint16_t end_pts[64];  // max 64 contours per glyph (more than enough)
    int total_points = 0;
    if (n_contours > 64) return -2;  // too many contours

    for (int i = 0; i < n_contours; i++) {
        end_pts[i] = read_u16(p); p += 2;
        if (end_pts[i] + 1 > total_points)
            total_points = end_pts[i] + 1;
    }

    // Skip hinting instructions
    uint16_t instr_len = read_u16(p); p += 2;
    p += instr_len;

    // Read per-point flags
    // CRITICAL: The repeat flag is bit 3 (0x08), NOT bit 7 (0x80).
    // Bit 7 is reserved/overlap in some implementations.
    // This was a major bug — using 0x80 caused coordinate corruption
    // for any glyph with flag bytes that have bit 3 set (like glyph 'l').
    uint8_t flags[1024];
    if (total_points > 1024) return -3;  // too many points
    int fi = 0;
    while (fi < total_points) {
        uint8_t f = *p++;
        int repeat = 1;
        if (f & 0x08) {  // repeat flag (bit 3)
            repeat = *p++ + 1;
        }
        for (int k = 0; k < repeat && fi < total_points; k++) {
            flags[fi++] = f & ~0x08;  // store flag without repeat bit
        }
    }

    // Read X coordinates (delta-encoded)
    // Flag bits:
    //   bit 1 (0x02): 1-byte delta if set, else 2-byte
    //   bit 4 (0x10):
    //     If 1-byte: positive delta if bit 4 set, negative if clear
    //     If 2-byte: same as previous if bit 4 set, else signed 16-bit delta
    int32_t x[1024];
    int32_t cx = 0;
    for (int i = 0; i < total_points; i++) {
        if (flags[i] & 0x02) {
            // 1-byte delta: unsigned value, sign from bit 4
            uint8_t d = *p++;
            cx += (flags[i] & 0x10) ? d : -d;
        } else {
            if (flags[i] & 0x10) {
                // same as previous (delta = 0)
            } else {
                cx += read_i16(p); p += 2;
            }
        }
        x[i] = cx;
    }

    // Read Y coordinates (same pattern)
    // Flag bits:
    //   bit 2 (0x04): 1-byte delta if set, else 2-byte
    //   bit 5 (0x20): same interpretation as bit 4 for X
    int32_t y[1024];
    int32_t cy = 0;
    for (int i = 0; i < total_points; i++) {
        if (flags[i] & 0x04) {
            // 1-byte delta: unsigned value, sign from bit 5
            uint8_t d = *p++;
            cy += (flags[i] & 0x20) ? d : -d;
        } else {
            if (flags[i] & 0x20) {
                // same as previous
            } else {
                cy += read_i16(p); p += 2;
            }
        }
        y[i] = cy;
    }

    // Now convert to path commands, resolving implicit on-curve points
    // This is the trickiest part of the entire pipeline.
    //
    // Rules:
    // - Bit 0 of flags: on-curve (1) or off-curve control point (0)
    // - Two consecutive off-curve points imply an on-curve midpoint between them
    // - Contour wraps from last point back to first point
    // - If all points in a contour are off-curve, the starting point is the
    //   midpoint of the first and last off-curve points

    int start = 0;
    for (int c = 0; c < n_contours; c++) {
        int end = end_pts[c];
        int n_pts = end - start + 1;

        // Find first on-curve point in this contour
        int first_on = -1;
        for (int i = start; i <= end; i++) {
            if (flags[i] & 0x01) { first_on = i; break; }
        }

        // Determine the starting point for the contour
        if (first_on == -1) {
            // All points are off-curve: start at midpoint of first and last
            int32_t mx = (x[start] + x[end]) / 2;
            int32_t my = (y[start] + y[end]) / 2;
            path.push_move(mx, my);
        } else {
            path.push_move(x[first_on], y[first_on]);
        }

        // Walk the contour, emitting LINE and QUAD commands
        // We walk starting from first_on (or from start if all off-curve)
        // and wrap around back to the starting point.

        int walk_start;
        int walk_n;  // number of points to visit (including wrap)

        if (first_on == -1) {
            walk_start = start;
            walk_n = n_pts;
        } else {
            walk_start = first_on;
            walk_n = n_pts;
        }

        // Track the previous on-curve point for contour walking.
        // In this delta-based approach, we don't need 'prev' — the
        // path buffer stores absolute coordinates and the compiler
        // computes deltas. But we keep it for clarity in the walk logic.
        [[maybe_unused]] int prev = first_on >= 0 ? first_on : end;
        bool prev_was_off = (first_on == -1);  // if we started at implicit on-curve, prev was implicit

        for (int wi = 1; wi <= walk_n; wi++) {
            int idx = start + ((walk_start - start + wi) % n_pts);
            bool is_on = (flags[idx] & 0x01) != 0;

            if (is_on) {
                // On-curve point
                if (prev_was_off) {
                    // Previous was off-curve: the last cmd was a QUAD ending at
                    // either this point or an implicit midpoint. This on-curve
                    // point is the end of a QUAD or a LINE.
                    // Actually, if prev was off-curve and cur is on-curve,
                    // we need to check if we already emitted a QUAD.
                    // Let's restructure: just emit LINE for on-curve after on-curve,
                    // and QUAD for on-curve after off-curve pair.
                    path.push_line(x[idx], y[idx]);
                } else {
                    // Two consecutive on-curve points: LINE
                    path.push_line(x[idx], y[idx]);
                }
                prev = idx;
                prev_was_off = false;
            } else {
                // Off-curve (control point)
                int next_idx = start + ((idx - start + 1) % n_pts);
                bool next_is_on = (flags[next_idx] & 0x01) != 0;

                if (next_is_on) {
                    // Standard QUAD: control point here, endpoint at next
                    path.push_quad(x[idx], y[idx], x[next_idx], y[next_idx]);
                    prev = next_idx;
                    prev_was_off = false;
                    wi++;  // skip next point (it was the endpoint)
                } else {
                    // Two consecutive off-curve: implicit on-curve midpoint
                    int32_t mx = (x[idx] + x[next_idx]) / 2;
                    int32_t my = (y[idx] + y[next_idx]) / 2;
                    path.push_quad(x[idx], y[idx], mx, my);
                    prev = idx;
                    prev_was_off = false;
                    // Don't skip next — it will be the next control point
                    // (the implicit midpoint we just emitted serves as the on-curve)
                }
            }
        }

        path.push_close();
        start = end + 1;
    }

    return 0;
}

// Decode a compound glyph
template<size_t MAX_CMDS = 2048>
int decode_compound_glyph(const uint8_t *glyf_entry, PathBuffer<MAX_CMDS> &path) {
    const uint8_t *p = glyf_entry;

    // Skip header (n_contours=-1 is already checked by caller, + bbox)
    // n_contours = read_i16(p) — should be -1
    p += 2;
    path.x_min = read_i16(p); p += 2;
    path.y_min = read_i16(p); p += 2;
    path.x_max = read_i16(p); p += 2;
    path.y_max = read_i16(p); p += 2;

    bool has_more = true;
    while (has_more) {
        if (p + 4 > glyf_entry + 1024) return -1;  // safety: prevent reading past buffer

        uint16_t comp_flags = read_u16(p); p += 2;
        uint16_t glyph_id   = read_u16(p); p += 2;

        int32_t dx = 0, dy = 0;
        if (comp_flags & 0x0001) {  // ARG_1_AND_2_ARE_WORDS
            if (comp_flags & 0x0002) {  // ARGS_ARE_XY_VALUES
                dx = read_i16(p); dy = read_i16(p); p += 4;
            } else {
                // point-match: treat as offsets
                dx = read_u16(p); dy = read_u16(p); p += 4;
            }
        } else {
            if (comp_flags & 0x0002) {
                dx = static_cast<int8_t>(*p++);
                dy = static_cast<int8_t>(*p++);
            } else {
                dx = *p++; dy = *p++;
            }
        }

        // Build transform for this component
        // Note: a,b,c,d are in 2.14 fixed-point (F2Dot14)
        // We store them as 16.16 in the Transform struct
        Transform xf = Transform::identity();
        xf.tx = dx;  // font units (will be scaled at VM time)
        xf.ty = dy;

        if (comp_flags & 0x0008) {  // HAS_SCALE
            int16_t s = read_i16(p); p += 2;
            matfixed_t scale = static_cast<matfixed_t>(s) << 2;  // 2.14 → 16.16
            xf.a = scale;
            xf.d = scale;
        } else if (comp_flags & 0x0040) {  // HAS_XY_SCALE
            int16_t sx = read_i16(p); p += 2;
            int16_t sy = read_i16(p); p += 2;
            xf.a = static_cast<matfixed_t>(sx) << 2;
            xf.d = static_cast<matfixed_t>(sy) << 2;
        } else if (comp_flags & 0x0080) {  // HAS_TWO_BY_TWO
            xf.a = static_cast<matfixed_t>(read_i16(p)) << 2; p += 2;
            xf.b = static_cast<matfixed_t>(read_i16(p)) << 2; p += 2;
            xf.c = static_cast<matfixed_t>(read_i16(p)) << 2; p += 2;
            xf.d = static_cast<matfixed_t>(read_i16(p)) << 2; p += 2;
        }

        path.push_compound(glyph_id, xf);
        has_more = (comp_flags & 0x0020) != 0;  // MORE_COMPONENTS
    }

    return 0;
}

// Top-level decode: determine if simple or compound, dispatch
template<size_t MAX_CMDS = 2048>
int decode_glyph(const TTFont &font, uint16_t glyph_id, PathBuffer<MAX_CMDS> &path) {
    uint32_t offset, length;
    if (!font.glyph_offset(glyph_id, offset, length)) {
        // Empty glyph (space, etc.) — still has metrics from hmtx
        int16_t adv, lsb;
        font.glyph_metrics(glyph_id, adv, lsb);
        path.advance = adv;
        path.lsb = lsb;
        return 0;
    }

    const uint8_t *glyf_entry = font.glyf + offset;

    // Safety check
    if (offset + length > font.data_len) return -1;

    int16_t n_contours = read_i16(glyf_entry);

    // Get metrics
    int16_t adv, lsb;
    font.glyph_metrics(glyph_id, adv, lsb);
    path.advance = adv;
    path.lsb = lsb;

    if (n_contours > 0) {
        return decode_simple_glyph(glyf_entry, path);
    } else if (n_contours == -1) {
        return decode_compound_glyph(glyf_entry, path);
    } else {
        // n_contours == 0: empty glyph with bbox only
        return 0;
    }
}

} // namespace ttfvm

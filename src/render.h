// render.h — Top-level API: compile + render a glyph from a TTF font
#pragma once

#include "ttf_parse.h"
#include "ttf_cmap.h"
#include "ttf_decode.h"
#include "vm_compile.h"
#include "vm_quad.h"
#include "rasterize.h"

namespace ttfvm {

// Compiled font: holds parsed TTF + bytecode for all glyphs
template<size_t MAX_GLYPHS = 65536,
         size_t MAX_BYTECODE_PER_GLYPH = 4096,
         size_t MAX_CMDS = 2048,
         size_t MAX_EDGES = 4096>
struct CompiledFont {
    TTFont font;

    // Per-glyph bytecode (statically allocated)
    struct GlyphEntry {
        uint8_t bytecode[MAX_BYTECODE_PER_GLYPH];
        size_t  bytecode_len;
        int32_t advance;   // font units
        int32_t lsb;       // font units
        int32_t x_min, y_min, x_max, y_max;  // font units
        bool    valid;
    };

    GlyphEntry glyphs[MAX_GLYPHS];
    uint16_t   num_compiled = 0;

    // For VM CALL operations
    typename GlyphVM<MAX_EDGES>::GlyphBytecode glyph_bc[MAX_GLYPHS];

    int compile_all() {
        num_compiled = 0;
        for (uint16_t gid = 0; gid < font.num_glyphs && gid < MAX_GLYPHS; gid++) {
            PathBuffer<MAX_CMDS> path;
            BytecodeWriter<MAX_BYTECODE_PER_GLYPH> bc;

            int rc = compile_glyph_full(font, gid, path, bc);
            if (rc < 0) {
                glyphs[gid].valid = false;
                glyphs[gid].bytecode_len = 0;
                continue;
            }

            // Copy bytecode into glyph entry
            size_t len = bc.size();
            if (len > MAX_BYTECODE_PER_GLYPH) len = MAX_BYTECODE_PER_GLYPH;
            for (size_t i = 0; i < len; i++) {
                glyphs[gid].bytecode[i] = bc.data()[i];
            }
            glyphs[gid].bytecode_len = len;
            glyphs[gid].advance = path.advance;
            glyphs[gid].lsb = path.lsb;
            glyphs[gid].x_min = path.x_min;
            glyphs[gid].y_min = path.y_min;
            glyphs[gid].x_max = path.x_max;
            glyphs[gid].y_max = path.y_max;
            glyphs[gid].valid = true;

            // Set up glyph bytecode pointer for VM CALL
            glyph_bc[gid].data = glyphs[gid].bytecode;
            glyph_bc[gid].size = glyphs[gid].bytecode_len;

            num_compiled = gid + 1;
        }
        return 0;
    }

    // Render a single glyph to a coverage mask.
    // pixel_size: desired size in pixels.
    // mask: pre-allocated output buffer.
    // aa_level: anti-aliasing level (1, 4, or 8).
    //
    // Returns the glyph's bounding box in pixels via out_x, out_y, out_w, out_h.
    // The mask should be at least out_w × out_h pixels.
    int render_glyph(uint16_t glyph_id, int pixel_size,
                      int aa_level,
                      EdgeBuffer<MAX_EDGES> &edge_buf,
                      CoverageMask &mask,
                      int &out_x, int &out_y, int &out_w, int &out_h) const
    {
        if (glyph_id >= num_compiled || !glyphs[glyph_id].valid) {
            out_x = out_y = out_w = out_h = 0;
            return -1;
        }

        const GlyphEntry &ge = glyphs[glyph_id];

        // Compute scale: font units → 26.6 → pixels
        // scale = (pixel_size * 64) / units_per_em
        fixed_t scale = (fixed_t)(((int64_t)pixel_size * FIXED_ONE * FIXED_ONE)
                                   / font.units_per_em);

        // Compute bounding box in pixels (26.6)
        fixed_t fx_min = scale_font_units(ge.x_min, scale);
        fixed_t fy_min = scale_font_units(ge.y_min, scale);
        fixed_t fx_max = scale_font_units(ge.x_max, scale);
        fixed_t fy_max = scale_font_units(ge.y_max, scale);

        // Include LSB offset
        fixed_t fadvance = scale_font_units(ge.advance, scale);

        // Pixel bounds
        out_x = fx_min >> FRAC_BITS;
        out_y = fy_min >> FRAC_BITS;
        out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;  // +2 for rounding/AA
        out_h = ((fy_max - fy_min) >> FRAC_BITS) + 2;

        if (out_w < 0) out_w = 0;
        if (out_h < 0) out_h = 0;
        if (out_w > 256) out_w = 256;
        if (out_h > 256) out_h = 256;

        if (out_w == 0 || out_h == 0) return 0;

        // Execute VM
        // We need a mutable VM, but we're in a const method.
        // The actual VM execution is done externally.
        // This method just computes the dimensions.
        // The caller should use execute_and_rasterize() instead.
        return 0;
    }

    // Full render: execute VM + rasterize
    int execute_and_rasterize(uint16_t glyph_id, int pixel_size,
                               int aa_level,
                               CoverageMask &mask,
                               int &out_x, int &out_y,
                               int &out_w, int &out_h)
    {
        if (glyph_id >= num_compiled || !glyphs[glyph_id].valid) {
            out_x = out_y = out_w = out_h = 0;
            mask.clear();
            return -1;
        }

        const GlyphEntry &ge = glyphs[glyph_id];

        // Scale: font units → 26.6 pixels
        // IMPORTANT: TTF Y-axis points UP, screen Y-axis points DOWN.
        // We negate the Y scale to flip the glyph vertically.
        // This means scale_font_units with a positive dy produces a negative
        // 26.6 value (upward in screen space = toward row 0).
        //
        // However, our VM uses a single scale for both X and Y.
        // Instead of making scale negative (which would break many computations),
        // we apply the Y-flip in the pen offset calculation: we set up the pen
        // so that font-unit Y coordinates map to screen rows with Y inverted.
        //
        // Strategy: compute edges in font-unit space (Y up), then flip all
        // edge Y coordinates before rasterizing so they're in screen space (Y down).
        fixed_t scale = (fixed_t)(((int64_t)pixel_size * FIXED_ONE * FIXED_ONE)
                                   / font.units_per_em);

        // Bounding box in pixels (after Y-flip for screen coordinates)
        fixed_t fx_min = scale_font_units(ge.x_min, scale);
        fixed_t fy_max_font = scale_font_units(ge.y_max, scale);  // top of glyph in font space
        fixed_t fx_max = scale_font_units(ge.x_max, scale);
        fixed_t fy_min_font = scale_font_units(ge.y_min, scale);  // bottom in font space

        // In screen space, the glyph height = y_max - y_min (font units)
        // Screen row 0 = top of glyph = font y_max
        // Screen row H = bottom of glyph = font y_min
        //
        // Cell-relative Y position: the glyph's top (yMax) should be at
        //   cell_y = ascender_px - yMax_px_from_baseline
        // In font units: the ascender is above the baseline, yMax is also above.
        //   cell_y_from_top = ascender - yMax (in font units, then scaled)
        fixed_t ascender_px = scale_font_units(font.ascender, scale);
        out_x = fx_min >> FRAC_BITS;
        out_y = (ascender_px - fy_max_font) >> FRAC_BITS;  // cell-relative Y
        out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
        out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;

        if (out_w <= 0 || out_h <= 0) {
            mask.clear();
            out_w = out_h = 0;
            return 0;
        }
        if (out_w > 256) out_w = 256;
        if (out_h > 256) out_h = 256;

        // Pen starts at (0, 0) in font-unit-scaled space.
        // After Y-flip, we need to translate so that:
        //   font y_max → screen y = 0 (top of image)
        //   font y_min → screen y = height (bottom of image)
        // The flip is: screen_y = fy_max_font - font_y
        // So we set pen.y such that all edges are computed in font space,
        // then flip before rasterizing.
        fixed_t pen_offset_x = -(fx_min) + (FIXED_HALF);
        // pen_offset_y stays 0; we'll flip edges later

        // Execute VM
        EdgeBuffer<MAX_EDGES> edge_buf;
        GlyphVM<MAX_EDGES> vm(edge_buf);
        vm.reset();
        vm.scale = scale;
        vm.pen.x = pen_offset_x;
        vm.pen.y = 0;  // font-space origin
        vm.xform = Transform::identity();
        vm.glyph_table = glyph_bc;
        vm.glyph_count = num_compiled;

        vm.execute(ge.bytecode);

        // Flip all edges from font space (Y-up) to screen space (Y-down):
        //   screen_y = fy_max_font - font_y
        //
        // The Y-flip reverses the direction of every edge. An edge that
        // went DOWN (positive Y) now goes UP and vice versa. Since the
        // winding sign encodes the direction, we negate it.
        for (size_t ei = 0; ei < edge_buf.count; ei++) {
            Edge &e = edge_buf.items[ei];
            e.y0 = fy_max_font - e.y0;
            e.y1 = fy_max_font - e.y1;
            e.winding = -e.winding;
        }

        // Rasterize
        mask.width = out_w;
        mask.height = out_h;
        mask.stride = out_w;
        mask.clear();

        if (edge_buf.count > 0) {
            rasterize<MAX_EDGES, 4096>(edge_buf, out_w, out_h, aa_level, mask);
        }

        return 0;
    }

    // Render by Unicode codepoint
    int render_char(uint32_t codepoint, int pixel_size,
                     int aa_level,
                     CoverageMask &mask,
                     int &out_x, int &out_y,
                     int &out_w, int &out_h)
    {
        uint16_t gid = font.cmap_lookup(codepoint);
        return execute_and_rasterize(gid, pixel_size, aa_level,
                                      mask, out_x, out_y, out_w, out_h);
    }
};

} // namespace ttfvm

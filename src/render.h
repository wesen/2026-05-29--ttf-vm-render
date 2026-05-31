// render.h — Top-level API: compile + render a glyph from a TTF font
#pragma once

#include "ttf_parse.h"
#include "ttf_cmap.h"
#include "ttf_decode.h"
#include "vm_compile.h"
#include "vm_quad.h"
#include "rasterize.h"
#include "rasterize_ael.h"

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

            glyph_bc[gid].data = glyphs[gid].bytecode;
            glyph_bc[gid].size = glyphs[gid].bytecode_len;

            num_compiled = gid + 1;
        }
        return 0;
    }

    // Full render: execute VM + rasterize (using active-edge list)
    //
    // Strategy for Y-flip:
    //   We rasterize in font-space (Y-up) where the winding values
    //   from emit() are correct for non-zero winding fill.
    //   After rasterization, we vertically flip the coverage mask
    //   to produce screen-space (Y-down) output.
    //
    //   This avoids the winding corruption that occurs when
    //   Y-flipping edges, which makes all windings the same sign
    //   and breaks holes in glyphs like '0', 'B', '8'.
    //
    // Rasterizer selection:
    //   By default, uses the active-edge list (AEL) rasterizer which
    //   skips exhausted edges per pixel row. To use the simpler
    //   original rasterizer instead, call execute_and_rasterize_impl
    //   with use_ael=false.
    //
    int execute_and_rasterize(uint16_t glyph_id, int pixel_size,
                               int aa_level,
                               CoverageMask &mask,
                               int &out_x, int &out_y,
                               int &out_w, int &out_h,
                               bool use_ael = true)
    {
        if (glyph_id >= num_compiled || !glyphs[glyph_id].valid) {
            out_x = out_y = out_w = out_h = 0;
            mask.clear();
            return -1;
        }

        const GlyphEntry &ge = glyphs[glyph_id];

        // Scale: pixel_size is the visible height (ascender to descender).
        // This matches stbtt_ScaleForPixelHeight and FreeType conventions.
        // Using units_per_em would make glyphs ~15% too large for Go-Regular
        // (ascender-descender = 2367 vs unitsPerEm = 2048).
        int32_t font_height = font.ascender - font.descender;
        if (font_height <= 0) font_height = font.units_per_em;
        fixed_t scale = (fixed_t)(((int64_t)pixel_size * FIXED_ONE * FIXED_ONE)
                                   / font_height);

        // Bounding box in 26.6 fixed-point (font-space, Y-up)
        fixed_t fx_min = scale_font_units(ge.x_min, scale);
        fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
        fixed_t fx_max = scale_font_units(ge.x_max, scale);
        fixed_t fy_max_font = scale_font_units(ge.y_max, scale);

        // Cell-relative position (screen space)
        fixed_t ascender_px = scale_font_units(font.ascender, scale);
        out_x = fx_min >> FRAC_BITS;
        out_y = (ascender_px - fy_max_font) >> FRAC_BITS;
        out_w = ((fx_max - fx_min) >> FRAC_BITS) + 2;
        out_h = ((fy_max_font - fy_min_font) >> FRAC_BITS) + 2;

        if (out_w <= 0 || out_h <= 0) {
            mask.clear();
            out_w = out_h = 0;
            return 0;
        }
        if (out_w > 256) out_w = 256;
        if (out_h > 256) out_h = 256;

        // Execute VM in font-space coordinates (Y-up)
        // Pen offset: shift edges so bounding box maps to the mask area.
        //
        // For X: we shift so that fx_min maps to pixel 0 in the mask.
        // The fractional part of fx_min (fx_min & 63) is preserved —
        // this gives correct subpixel positioning that matches
        // stb_truetype's float-precision edge placement.
        // Previously we used -(fx_min) + 0.5 which added an arbitrary
        // 0.5px offset, causing systematic AA differences.
        fixed_t pen_offset_x = -(fx_min & ~63);
        //   fx_min = (int_part << 6) + frac_part
        //   -(fx_min & ~63) = -int_part << 6
        //   After offset: edge at fx_min becomes fx_min - (int_part << 6) = frac_part
        //   The fractional part is preserved, giving correct subpixel position.

        // For Y: rasterize in font-space (Y-up), then flip output.
        // Pen offset: shift so that fy_min_font → row 0.
        // Preserve the fractional part for accurate subpixel Y positioning.
        fixed_t pen_offset_y = -(fy_min_font & ~63);

        EdgeBuffer<MAX_EDGES> edge_buf;
        GlyphVM<MAX_EDGES> vm(edge_buf);
        vm.reset();
        vm.scale = scale;
        vm.pen.x = pen_offset_x;
        vm.pen.y = pen_offset_y;
        vm.xform = Transform::identity();
        vm.glyph_table = glyph_bc;
        vm.glyph_count = num_compiled;

        vm.execute(ge.bytecode);

        if (edge_buf.count == 0) {
            mask.width = out_w;
            mask.height = out_h;
            mask.stride = out_w;
            mask.clear();
            return 0;
        }

        // Rasterize in font-space (Y-up)
        // The rasterizer will produce coverage with row 0 = y_min (bottom)
        // and row H-1 = y_max (top). We need to flip vertically.
        mask.width = out_w;
        mask.height = out_h;
        mask.stride = out_w;
        mask.clear();

        if (use_ael) {
            rasterize_ael<MAX_EDGES, 4096>(edge_buf, out_w, out_h, aa_level, mask);
        } else {
            rasterize<MAX_EDGES, 4096>(edge_buf, out_w, out_h, aa_level, mask);
        }

        // Flip the coverage mask vertically
        for (int y = 0; y < out_h / 2; y++) {
            uint8_t *row_top = mask.pixels + y * mask.stride;
            uint8_t *row_bot = mask.pixels + (out_h - 1 - y) * mask.stride;
            for (int x = 0; x < out_w; x++) {
                uint8_t tmp = row_top[x];
                row_top[x] = row_bot[x];
                row_bot[x] = tmp;
            }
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

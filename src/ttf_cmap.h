// ttf_cmap.h — Character-to-glyph mapping
#pragma once

#include "ttf_parse.h"

namespace ttfvm {

inline uint16_t TTFont::cmap_lookup(uint32_t codepoint) const {
    if (!cmap) return 0;

    uint16_t num_subtables = read_u16(cmap + 2);

    // Strategy: find the best subtable.
    // Prefer: platform 3 (Windows), encoding 1 (Unicode BMP) or 10 (Unicode full)
    //         platform 0 (Unicode), any encoding
    const uint8_t *best_subtable = nullptr;
    int best_score = 0;

    for (uint16_t i = 0; i < num_subtables; i++) {
        const uint8_t *st_entry = cmap + 4 + i * 8;
        uint16_t platform = read_u16(st_entry);
        uint16_t encoding = read_u16(st_entry + 2);
        uint32_t offset   = read_u32(st_entry + 4);

        if (offset >= data_len) continue;
        const uint8_t *subtable = cmap + offset;

        int score = 0;
        if (platform == 3 && encoding == 1) score = 10;     // Windows Unicode BMP
        else if (platform == 3 && encoding == 10) score = 9; // Windows Unicode full
        else if (platform == 0) score = 5;                   // Unicode platform
        else if (platform == 1 && encoding == 0) score = 2; // Mac Roman

        if (score > best_score) {
            best_score = score;
            best_subtable = subtable;
        }
    }

    if (!best_subtable) return 0;

    uint16_t format = read_u16(best_subtable);

    if (format == 4) {
        // Format 4: Segment mapping to delta values (BMP only, codepoints ≤ 0xFFFF)
        if (codepoint > 0xFFFF) return 0;

        uint16_t seg_count = read_u16(best_subtable + 6) / 2;
        const uint8_t *end_codes   = best_subtable + 14;
        const uint8_t *start_codes = end_codes + seg_count * 2 + 2;  // +2 for reservedPad
        const uint8_t *id_deltas   = start_codes + seg_count * 2;
        const uint8_t *id_range_offsets = id_deltas + seg_count * 2;

        // Binary search through segments
        uint16_t lo = 0, hi = seg_count;
        while (lo < hi) {
            uint16_t mid = lo + (hi - lo) / 2;
            uint16_t end_code = read_u16(end_codes + mid * 2);
            if (codepoint <= end_code) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }

        if (lo >= seg_count) return 0;

        uint16_t seg = lo;
        uint16_t start_code = read_u16(start_codes + seg * 2);
        if (codepoint < start_code) return 0;

        uint16_t id_delta = read_u16(id_deltas + seg * 2);
        uint16_t id_range_offset = read_u16(id_range_offsets + seg * 2);

        if (id_range_offset == 0) {
            return static_cast<uint16_t>(codepoint + id_delta);
        } else {
            // Offset into glyphIdArray
            const uint8_t *glyph_id_ptr = id_range_offsets + seg * 2
                + id_range_offset
                + (codepoint - start_code) * 2;
            // Check bounds
            if (glyph_id_ptr + 2 > data + data_len) return 0;
            uint16_t glyph_id = read_u16(glyph_id_ptr);
            if (glyph_id == 0) return 0;
            return static_cast<uint16_t>(glyph_id + id_delta);
        }
    }

    if (format == 12) {
        // Format 12: Segmented coverage (full Unicode)
        uint32_t num_groups = read_u32(best_subtable + 12);
        const uint8_t *groups = best_subtable + 16;

        // Linear search (could binary search for large group counts)
        for (uint32_t g = 0; g < num_groups; g++) {
            const uint8_t *grp = groups + g * 12;
            uint32_t start_char   = read_u32(grp);
            uint32_t end_char     = read_u32(grp + 4);
            uint32_t start_glyph  = read_u32(grp + 8);

            if (codepoint >= start_char && codepoint <= end_char) {
                return static_cast<uint16_t>(start_glyph + (codepoint - start_char));
            }
        }
        return 0;
    }

    // Unsupported format
    return 0;
}

} // namespace ttfvm

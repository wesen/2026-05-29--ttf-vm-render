// ttf_parse.h — TTF binary table parser
#pragma once

#include "vm_types.h"
#include <cstdint>
#include <cstddef>

namespace ttfvm {

// Tag helper: construct a 4-byte table tag at compile time
static constexpr uint32_t make_tag(char a, char b, char c, char d) {
    return (uint32_t(a) << 24) | (uint32_t(b) << 16) | (uint32_t(c) << 8) | uint32_t(d);
}

// Read helpers from raw byte data (big-endian)
inline uint16_t read_u16(const uint8_t *p) {
    return (uint16_t(p[0]) << 8) | p[1];
}
inline int16_t read_i16(const uint8_t *p) {
    return static_cast<int16_t>(read_u16(p));
}
inline uint32_t read_u32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}
inline int32_t read_i32(const uint8_t *p) {
    return static_cast<int32_t>(read_u32(p));
}

struct TTFont {
    const uint8_t *data     = nullptr;
    size_t         data_len = 0;

    // Direct pointers into the font data (no copy)
    const uint8_t *head = nullptr;
    const uint8_t *maxp = nullptr;
    const uint8_t *loca = nullptr;
    const uint8_t *glyf = nullptr;
    const uint8_t *cmap = nullptr;
    const uint8_t *hhea = nullptr;
    const uint8_t *hmtx = nullptr;

    // Parsed header fields
    uint16_t num_glyphs      = 0;
    uint16_t units_per_em    = 0;
    int      loca_long_format = 0;  // 0=short (uint16 offsets/2), 1=long (uint32 offsets)
    uint16_t num_hmetrics    = 0;
    int16_t  ascender         = 0;  // hhea ascender (font units, positive)
    int16_t  descender        = 0;  // hhea descender (font units, negative)

    // Parse the font from raw bytes. Returns 0 on success.
    int parse(const uint8_t *font_data, size_t font_len);

    // Get the byte offset and length of a glyph in the glyf table
    // Returns false if glyph_id is out of range or glyph is empty (zero-length)
    bool glyph_offset(uint16_t glyph_id, uint32_t &offset, uint32_t &length) const;

    // Get advance width and left side bearing for a glyph
    void glyph_metrics(uint16_t glyph_id, int16_t &advance, int16_t &lsb) const;

    // Look up a Unicode codepoint in the cmap table
    uint16_t cmap_lookup(uint32_t codepoint) const;
};

inline int TTFont::parse(const uint8_t *font_data, size_t font_len) {
    data = font_data;
    data_len = font_len;

    if (font_len < 12) return -1;

    // Offset table
    uint16_t num_tables = read_u16(data + 4);

    // Table directory: starts at offset 12, 16 bytes per entry
    for (uint16_t i = 0; i < num_tables && (12u + i * 16u + 16u <= font_len); i++) {
        const uint8_t *entry = data + 12 + i * 16;
        uint32_t tag    = read_u32(entry);
        uint32_t offset = read_u32(entry + 8);
        // uint32_t length = read_u32(entry + 12); // not needed for parsing

        if (offset >= font_len) continue;

        switch (tag) {
        case make_tag('h','e','a','d'): head = data + offset; break;
        case make_tag('m','a','x','p'): maxp = data + offset; break;
        case make_tag('l','o','c','a'): loca = data + offset; break;
        case make_tag('g','l','y','f'): glyf = data + offset; break;
        case make_tag('c','m','a','p'): cmap = data + offset; break;
        case make_tag('h','h','e','a'): hhea = data + offset; break;
        case make_tag('h','m','t','x'): hmtx = data + offset; break;
        }
    }

    // Validate essential tables
    if (!head || !maxp || !loca || !glyf) return -2;

    // Parse header fields
    units_per_em     = read_u16(head + 18);
    num_glyphs       = read_u16(maxp + 4);
    loca_long_format = read_i16(head + 50);  // indexToLocFormat

    if (hhea) {
        num_hmetrics = read_u16(hhea + 34);
        ascender     = read_i16(hhea + 4);   // hhea.ascender
        descender    = read_i16(hhea + 6);   // hhea.descender
    }

    return 0;
}

inline bool TTFont::glyph_offset(uint16_t glyph_id, uint32_t &offset, uint32_t &length) const {
    if (glyph_id >= num_glyphs) return false;
    if (!loca || !glyf) return false;

    uint32_t off1, off2;
    if (loca_long_format) {
        // Long format: uint32 offsets, direct byte offset into glyf
        const uint8_t *p1 = loca + glyph_id * 4;
        const uint8_t *p2 = loca + (glyph_id + 1) * 4;
        off1 = read_u32(p1);
        off2 = read_u32(p2);
    } else {
        // Short format: uint16 offsets × 2 = byte offset into glyf
        const uint8_t *p1 = loca + glyph_id * 2;
        const uint8_t *p2 = loca + (glyph_id + 1) * 2;
        off1 = read_u16(p1) * 2u;
        off2 = read_u16(p2) * 2u;
    }

    offset = off1;
    length = off2 - off1;

    // Zero-length glyph = empty (space, etc.)
    return (length > 0);
}

inline void TTFont::glyph_metrics(uint16_t glyph_id, int16_t &advance, int16_t &lsb) const {
    advance = 0;
    lsb = 0;
    if (!hmtx) return;

    if (glyph_id < num_hmetrics) {
        const uint8_t *entry = hmtx + glyph_id * 4;
        advance = read_i16(entry);
        lsb     = read_i16(entry + 2);
    } else {
        // Last advance width applies to all remaining glyphs
        if (num_hmetrics > 0) {
            const uint8_t *last_entry = hmtx + (num_hmetrics - 1) * 4;
            advance = read_i16(last_entry);
        }
        // LSB for non-hmetric glyphs: uint16 offset
        const uint8_t *lsb_entry = hmtx + num_hmetrics * 4 + (glyph_id - num_hmetrics) * 2;
        lsb = read_i16(lsb_entry);
    }
}

} // namespace ttfvm

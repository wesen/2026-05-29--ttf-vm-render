// batch_render.cpp — Render glyph atlas + disassembly + reference comparison
#include "render.h"

#define STB_TRUETYPE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_truetype.h"
#include "stb_image_write.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace ttfvm;

// ── Disassembler ──────────────────────────────────────────────────────────────

static const char *op_name(uint8_t op) {
    switch (op) {
    case OP_END:       return "END";
    case OP_MOVE_I16:  return "MOVE_I16";
    case OP_LINE_I16:  return "LINE_I16";
    case OP_QUAD_I16:  return "QUAD_I16";
    case OP_HLINE_I16: return "HLINE_I16";
    case OP_VLINE_I16: return "VLINE_I16";
    case OP_MOVE_I8:   return "MOVE_I8";
    case OP_LINE_I8:   return "LINE_I8";
    case OP_QUAD_I8:   return "QUAD_I8";
    case OP_HLINE_I8:  return "HLINE_I8";
    case OP_VLINE_I8:  return "VLINE_I8";
    case OP_CLOSE:     return "CLOSE";
    case OP_CALL:      return "CALL";
    case OP_CALL_XY:   return "CALL_XY";
    case OP_CALL_MAT:  return "CALL_MAT";
    default:           return "???";
    }
}

struct DisasmLine {
    int offset;
    std::string text;
};

static std::vector<DisasmLine> disassemble(const uint8_t *bc, size_t len) {
    std::vector<DisasmLine> lines;
    BytecodeReader reader(bc);
    int offset = 0;
    int pen_x = 0, pen_y = 0;

    while (offset < (int)len) {
        DisasmLine line;
        line.offset = offset;
        uint8_t op = reader.read_u8();
        offset++;

        char buf[256];
        switch (op) {
        case OP_END:
            snprintf(buf, sizeof(buf), "%-12s", op_name(op));
            break;
        case OP_MOVE_I16: case OP_LINE_I16: {
            int16_t dx = reader.read_i16(); offset += 2;
            int16_t dy = reader.read_i16(); offset += 2;
            int nx = pen_x + dx, ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s dx=%-5d dy=%-5d  → (%d,%d)",
                     op_name(op), dx, dy, nx, ny);
            pen_x = nx; pen_y = ny;
            break;
        }
        case OP_QUAD_I16: {
            int16_t dcx = reader.read_i16(); offset += 2;
            int16_t dcy = reader.read_i16(); offset += 2;
            int16_t dx  = reader.read_i16(); offset += 2;
            int16_t dy  = reader.read_i16(); offset += 2;
            int cx_ = pen_x + dcx, cy_ = pen_y + dcy;
            int nx = pen_x + dx, ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s ctrl=(%d,%d) → (%d,%d)",
                     op_name(op), cx_, cy_, nx, ny);
            pen_x = nx; pen_y = ny;
            break;
        }
        case OP_HLINE_I16: {
            int16_t dx = reader.read_i16(); offset += 2;
            int nx = pen_x + dx;
            snprintf(buf, sizeof(buf), "%-12s dx=%-5d           → (%d,%d)",
                     op_name(op), dx, nx, pen_y);
            pen_x = nx;
            break;
        }
        case OP_VLINE_I16: {
            int16_t dy = reader.read_i16(); offset += 2;
            int ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s dy=%-5d           → (%d,%d)",
                     op_name(op), dy, pen_x, ny);
            pen_y = ny;
            break;
        }
        case OP_MOVE_I8: case OP_LINE_I8: {
            int8_t dx = reader.read_i8(); offset++;
            int8_t dy = reader.read_i8(); offset++;
            int nx = pen_x + dx, ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s dx=%-4d dy=%-4d   → (%d,%d)",
                     op_name(op), dx, dy, nx, ny);
            pen_x = nx; pen_y = ny;
            break;
        }
        case OP_QUAD_I8: {
            int8_t dcx = reader.read_i8(); offset++;
            int8_t dcy = reader.read_i8(); offset++;
            int8_t dx  = reader.read_i8(); offset++;
            int8_t dy  = reader.read_i8(); offset++;
            int cx_ = pen_x + dcx, cy_ = pen_y + dcy;
            int nx = pen_x + dx, ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s ctrl=(%d,%d) → (%d,%d)",
                     op_name(op), cx_, cy_, nx, ny);
            pen_x = nx; pen_y = ny;
            break;
        }
        case OP_HLINE_I8: {
            int8_t dx = reader.read_i8(); offset++;
            int nx = pen_x + dx;
            snprintf(buf, sizeof(buf), "%-12s dx=%-4d            → (%d,%d)",
                     op_name(op), dx, nx, pen_y);
            pen_x = nx;
            break;
        }
        case OP_VLINE_I8: {
            int8_t dy = reader.read_i8(); offset++;
            int ny = pen_y + dy;
            snprintf(buf, sizeof(buf), "%-12s dy=%-4d            → (%d,%d)",
                     op_name(op), dy, pen_x, ny);
            pen_y = ny;
            break;
        }
        case OP_CLOSE:
            snprintf(buf, sizeof(buf), "%-12s", op_name(op));
            break;
        case OP_CALL: {
            uint16_t gid = reader.read_u16(); offset += 2;
            snprintf(buf, sizeof(buf), "%-12s glyph=%u", op_name(op), gid);
            break;
        }
        case OP_CALL_XY: {
            uint16_t gid = reader.read_u16(); offset += 2;
            int16_t dx = reader.read_i16(); offset += 2;
            int16_t dy = reader.read_i16(); offset += 2;
            snprintf(buf, sizeof(buf), "%-12s glyph=%u offset=(%d,%d)",
                     op_name(op), gid, dx, dy);
            break;
        }
        case OP_CALL_MAT: {
            uint16_t gid = reader.read_u16(); offset += 2;
            int16_t a = reader.read_i16(); offset += 2;
            int16_t b = reader.read_i16(); offset += 2;
            int16_t c = reader.read_i16(); offset += 2;
            int16_t d = reader.read_i16(); offset += 2;
            int16_t tx = reader.read_i16(); offset += 2;
            int16_t ty = reader.read_i16(); offset += 2;
            snprintf(buf, sizeof(buf), "%-12s glyph=%u mat=[%d,%d,%d,%d]+(%d,%d)",
                     op_name(op), gid, a, b, c, d, tx, ty);
            break;
        }
        default:
            snprintf(buf, sizeof(buf), "UNKNOWN_0x%02X", op);
            break;
        }
        line.text = buf;
        lines.push_back(line);
        if (op == OP_END) break;
    }
    return lines;
}

// ── Image helpers ─────────────────────────────────────────────────────────────

// Upscale a grayscale image by integer factor using nearest-neighbor
static std::vector<uint8_t> upscale_nn(const uint8_t *src, int w, int h, int scale) {
    std::vector<uint8_t> dst(w * scale * h * scale);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t v = src[y * w + x];
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    dst[(y * scale + dy) * (w * scale) + (x * scale + dx)] = v;
                }
            }
        }
    }
    return dst;
}

// Create a side-by-side comparison PNG (RGB):
// Left: our renderer (inverted: black on white), Right: stb_truetype (black on white)
// Both upscaled, with a 2px red divider
static void write_comparison_png(const char *path,
                                  const uint8_t *our_img, int our_w, int our_h,
                                  const uint8_t *ref_img, int ref_w, int ref_h,
                                  int upscale) {
    // Upscale both
    auto our_up = upscale_nn(our_img, our_w, our_h, upscale);
    auto ref_up = upscale_nn(ref_img, ref_w, ref_h, upscale);

    int uw = our_w * upscale, uh = our_h * upscale;
    int rw = ref_w * upscale, rh = ref_h * upscale;

    // Normalize heights: pad shorter image with white
    int max_h = std::max(uh, rh);
    int total_w = uw + 2 + rw;  // 2px divider

    std::vector<uint8_t> rgb(total_w * max_h * 3, 255);  // white bg

    // Draw our renderer (left side) — invert to black-on-white
    for (int y = 0; y < uh; y++) {
        for (int x = 0; x < uw; x++) {
            uint8_t v = 255 - our_up[y * uw + x];  // invert
            int idx = (y * total_w + x) * 3;
            rgb[idx + 0] = v;
            rgb[idx + 1] = v;
            rgb[idx + 2] = v;
        }
    }

    // Draw red divider
    for (int y = 0; y < max_h; y++) {
        for (int x = uw; x < uw + 2; x++) {
            int idx = (y * total_w + x) * 3;
            rgb[idx + 0] = 200;
            rgb[idx + 1] = 50;
            rgb[idx + 2] = 50;
        }
    }

    // Draw stb_truetype reference (right side) — invert to black-on-white
    for (int y = 0; y < rh; y++) {
        for (int x = 0; x < rw; x++) {
            uint8_t v = 255 - ref_up[y * rw + x];  // invert
            int idx = (y * total_w + (uw + 2 + x)) * 3;
            rgb[idx + 0] = v;
            rgb[idx + 1] = v;
            rgb[idx + 2] = v;
        }
    }

    stbi_write_png(path, total_w, max_h, 3, rgb.data(), total_w * 3);
}

// Write a single glyph PNG (inverted, upscaled)
static void write_glyph_png(const char *path, const uint8_t *img, int w, int h, int upscale) {
    auto up = upscale_nn(img, w, h, upscale);
    int uw = w * upscale, uh = h * upscale;
    // Invert: coverage mask (white=fg) → black-on-white for display
    std::vector<uint8_t> display(uw * uh);
    for (int i = 0; i < uw * uh; i++)
        display[i] = 255 - up[i];
    stbi_write_png(path, uw, uh, 1, display.data(), uw);
}

// ── File reader ───────────────────────────────────────────────────────────────

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return nullptr; }
    fseek(f, 0, SEEK_END);
    out_len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len);
    if (!buf) { fclose(f); return nullptr; }
    size_t rd = fread(buf, 1, out_len, f); (void)rd;
    fclose(f);
    return buf;
}

// ── Main ──────────────────────────────────────────────────────────────────────

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <font.ttf> <output_dir> [pixel_size] [upscale]\n", argv[0]);
        return 1;
    }

    const char *font_path = argv[1];
    const char *out_dir = argv[2];
    int pixel_size = argc >= 4 ? atoi(argv[3]) : 48;
    int upscale = argc >= 5 ? atoi(argv[4]) : 8;
    int aa_level = 8;

    size_t font_len;
    uint8_t *font_data = read_file(font_path, font_len);
    if (!font_data) return 1;

    // ── Init our renderer ──
    using TestFont = CompiledFont<2048, 4096, 2048, 4096>;
    TestFont *cfont_ptr = new TestFont();
    TestFont &cfont = *cfont_ptr;

    int rc = cfont.font.parse(font_data, font_len);
    if (rc < 0) { fprintf(stderr, "Parse failed\n"); return 1; }
    printf("Font: %u glyphs, unitsPerEm=%u\n", cfont.font.num_glyphs, cfont.font.units_per_em);

    rc = cfont.compile_all();
    if (rc < 0) { fprintf(stderr, "Compile failed\n"); return 1; }
    printf("Compiled %u glyphs\n", cfont.num_compiled);

    // ── Init stb_truetype reference ──
    stbtt_fontinfo stbfi;
    if (!stbtt_InitFont(&stbfi, font_data, 0)) {
        fprintf(stderr, "stbtt_InitFont failed\n");
        return 1;
    }
    float stb_scale = stbtt_ScaleForPixelHeight(&stbfi, (float)pixel_size);

    // ── Glyph selection ──
    struct GlyphReq {
        uint32_t cp;
        const char *label;
        const char *category;
    };

    std::vector<GlyphReq> glyphs = {
        // Uppercase
        {0x41, "A", "uppercase"}, {0x42, "B", "uppercase"}, {0x43, "C", "uppercase"},
        {0x44, "D", "uppercase"}, {0x45, "E", "uppercase"}, {0x46, "F", "uppercase"},
        {0x47, "G", "uppercase"}, {0x48, "H", "uppercase"}, {0x49, "I", "uppercase"},
        {0x4A, "J", "uppercase"}, {0x4B, "K", "uppercase"}, {0x4C, "L", "uppercase"},
        {0x4D, "M", "uppercase"}, {0x4E, "N", "uppercase"}, {0x4F, "O", "uppercase"},
        {0x50, "P", "uppercase"}, {0x51, "Q", "uppercase"}, {0x52, "R", "uppercase"},
        {0x53, "S", "uppercase"}, {0x54, "T", "uppercase"}, {0x55, "U", "uppercase"},
        {0x56, "V", "uppercase"}, {0x57, "W", "uppercase"}, {0x58, "X", "uppercase"},
        {0x59, "Y", "uppercase"}, {0x5A, "Z", "uppercase"},

        // Lowercase
        {0x61, "a", "lowercase"}, {0x62, "b", "lowercase"}, {0x63, "c", "lowercase"},
        {0x64, "d", "lowercase"}, {0x65, "e", "lowercase"}, {0x66, "f", "lowercase"},
        {0x67, "g", "lowercase"}, {0x68, "h", "lowercase"}, {0x69, "i", "lowercase"},
        {0x6A, "j", "lowercase"}, {0x6B, "k", "lowercase"}, {0x6C, "l", "lowercase"},
        {0x6D, "m", "lowercase"}, {0x6E, "n", "lowercase"}, {0x6F, "o", "lowercase"},
        {0x70, "p", "lowercase"}, {0x71, "q", "lowercase"}, {0x72, "r", "lowercase"},
        {0x73, "s", "lowercase"}, {0x74, "t", "lowercase"}, {0x75, "u", "lowercase"},
        {0x76, "v", "lowercase"}, {0x77, "w", "lowercase"}, {0x78, "x", "lowercase"},
        {0x79, "y", "lowercase"}, {0x7A, "z", "lowercase"},

        // Digits
        {0x30, "0", "digit"}, {0x31, "1", "digit"}, {0x32, "2", "digit"},
        {0x33, "3", "digit"}, {0x34, "4", "digit"}, {0x35, "5", "digit"},
        {0x36, "6", "digit"}, {0x37, "7", "digit"}, {0x38, "8", "digit"},
        {0x39, "9", "digit"},

        // Punctuation
        {0x21, "!", "punct"}, {0x2E, ".", "punct"}, {0x2C, ",", "punct"},
        {0x3B, ";", "punct"}, {0x3A, ":", "punct"}, {0x3F, "?", "punct"},
        {0x40, "@", "punct"}, {0x23, "#", "punct"}, {0x24, "$", "punct"},
        {0x25, "%", "punct"}, {0x26, "&", "punct"}, {0x2A, "*", "punct"},
        {0x28, "(", "punct"}, {0x29, ")", "punct"}, {0x2D, "-", "punct"},
        {0x5F, "_", "punct"}, {0x2B, "+", "punct"}, {0x3D, "=", "punct"},
        {0x7B, "{", "punct"}, {0x7D, "}", "punct"}, {0x5B, "[", "punct"},
        {0x5D, "]", "punct"}, {0x7C, "|", "punct"}, {0x5C, "\\", "punct"},
        {0x2F, "/", "punct"}, {0x3C, "<", "punct"}, {0x3E, ">", "punct"},

        // Accented / compound
        {0xE9, "é", "compound"}, {0xE8, "è", "compound"}, {0xFC, "ü", "compound"},
        {0xF6, "ö", "compound"}, {0xE4, "ä", "compound"}, {0xF1, "ñ", "compound"},
        {0xC9, "É", "compound"}, {0xD6, "Ö", "compound"}, {0xDC, "Ü", "compound"},
    };

    // Create output directories
    char cmd_buf[1024];
    snprintf(cmd_buf, sizeof(cmd_buf), "mkdir -p %s/images %s/compare", out_dir, out_dir);
    if (system(cmd_buf)) {}

    // ── Build report ──
    std::string report;
    report += "---\ntitle: Glyph Atlas & VM Disassembly\ndoc_type: reference\n";
    report += "ticket: TTF-VM-001\ntopics: [ttf-vm, rendering, disassembly]\n";
    report += "created: 2026-05-29\n---\n\n";

    report += "# TTF-VM Renderer — Glyph Atlas & Comparison\n\n";
    report += "> Font: `Go-Regular.ttf` | Pixel size: ";
    report += std::to_string(pixel_size);
    report += "px | AA: ";
    report += std::to_string(aa_level);
    report += "× subpixel | Upscale: ";
    report += std::to_string(upscale);
    report += "× | Compiled: ";
    report += std::to_string(cfont.num_compiled);
    report += " glyphs\n\n";

    report += "**Display convention**: Black on white (inverted from coverage mask). ";
    report += "Left = TTF-VM renderer, Right = stb_truetype reference. ";
    report += "Red line = divider.\n\n";

    report += "## Opcode Reference\n\n";
    report += "| Opcode | Value | Operands | Description |\n";
    report += "|--------|-------|----------|-------------|\n";
    report += "| END | 0x00 | — | Stop execution |\n";
    report += "| MOVE_I16 | 0x01 | dx:i16, dy:i16 | Move pen, start contour |\n";
    report += "| LINE_I16 | 0x02 | dx:i16, dy:i16 | Line to |\n";
    report += "| QUAD_I16 | 0x03 | dcx:i16, dcy:i16, dx:i16, dy:i16 | Quadratic Bézier |\n";
    report += "| HLINE_I16 | 0x04 | dx:i16 | Horizontal line |\n";
    report += "| VLINE_I16 | 0x05 | dy:i16 | Vertical line |\n";
    report += "| MOVE_I8 | 0x06 | dx:i8, dy:i8 | Move pen (compact) |\n";
    report += "| LINE_I8 | 0x07 | dx:i8, dy:i8 | Line (compact) |\n";
    report += "| QUAD_I8 | 0x08 | dcx:i8, dcy:i8, dx:i8, dy:i8 | Quadratic (compact) |\n";
    report += "| HLINE_I8 | 0x09 | dx:i8 | Horizontal line (compact) |\n";
    report += "| VLINE_I8 | 0x0A | dy:i8 | Vertical line (compact) |\n";
    report += "| CLOSE | 0x0B | — | Close current contour |\n";
    report += "| CALL | 0x0C | glyph_id:u16 | Execute sub-glyph (no transform) |\n";
    report += "| CALL_XY | 0x0D | glyph_id:u16, dx:i16, dy:i16 | Sub-glyph with offset |\n";
    report += "| CALL_MAT | 0x0E | glyph_id:u16, a,b,c,d:i16, dx:i16, dy:i16 | Sub-glyph with 2×2 matrix |\n\n";

    report += "## Pipeline\n\n";
    report += "```\n";
    report += "TTF binary → ttf_parse → ttf_cmap → ttf_decode → PathBuffer\n";
    report += "  → opt_remove_zero_length → opt_normalize_winding → opt_detect_hv_lines\n";
    report += "  → BytecodeWriter → VM bytecode (compact, delta-encoded)\n";
    report += "  → GlyphVM::execute → EdgeBuffer → rasterize → CoverageMask → PNG\n";
    report += "```\n\n";

    // Stats
    size_t total_bytecode = 0;
    size_t max_bytecode = 0;
    int n_simple = 0, n_compound = 0, n_empty = 0;
    for (uint16_t gid = 0; gid < cfont.num_compiled; gid++) {
        if (!cfont.glyphs[gid].valid) { n_empty++; continue; }
        total_bytecode += cfont.glyphs[gid].bytecode_len;
        if (cfont.glyphs[gid].bytecode_len > max_bytecode)
            max_bytecode = cfont.glyphs[gid].bytecode_len;
        bool has_call = false;
        for (size_t b = 0; b < cfont.glyphs[gid].bytecode_len; b++) {
            uint8_t op = cfont.glyphs[gid].bytecode[b];
            if (op == OP_CALL || op == OP_CALL_XY || op == OP_CALL_MAT) {
                has_call = true; break;
            }
        }
        if (has_call) n_compound++; else n_simple++;
    }

    report += "## Font Statistics\n\n";
    report += "| Metric | Value |\n";
    report += "|--------|------|\n";
    report += "| Total glyphs | " + std::to_string(cfont.num_compiled) + " |\n";
    report += "| Simple glyphs | " + std::to_string(n_simple) + " |\n";
    report += "| Compound glyphs | " + std::to_string(n_compound) + " |\n";
    report += "| Empty/invalid | " + std::to_string(n_empty) + " |\n";
    report += "| Total bytecode | " + std::to_string(total_bytecode) + " bytes |\n";
    report += "| Avg bytecode | " + std::to_string(total_bytecode / std::max((size_t)1, (size_t)cfont.num_compiled)) + " bytes/glyph |\n";
    report += "| Max bytecode | " + std::to_string(max_bytecode) + " bytes |\n\n";

    // Coverage mask buffer
    uint8_t mask_pixels[256 * 256];

    // Per-category sections
    std::string current_category;
    int total_diff_pixels = 0;
    int total_ref_pixels = 0;

    for (auto &gr : glyphs) {
        uint16_t gid = cfont.font.cmap_lookup(gr.cp);

        // Category header
        if (gr.category != current_category) {
            current_category = gr.category;
            report += "## ";
            if (current_category == "uppercase") report += "Uppercase Letters";
            else if (current_category == "lowercase") report += "Lowercase Letters";
            else if (current_category == "digit") report += "Digits";
            else if (current_category == "punct") report += "Punctuation";
            else if (current_category == "compound") report += "Compound / Accented Characters";
            report += "\n\n";
        }

        if (gid == 0 || gid >= cfont.num_compiled || !cfont.glyphs[gid].valid) {
            report += "### ";
            report += gr.label;
            report += " (U+";
            char hex2[8]; snprintf(hex2, sizeof(hex2), "%04X", gr.cp);
            report += hex2;
            report += ") — not in font\n\n";
            continue;
        }

        const auto &ge = cfont.glyphs[gid];

        // ── Render with our engine ──
        CoverageMask mask;
        mask.pixels = mask_pixels;
        mask.stride = 256;
        mask.width = 256;
        mask.height = 256;
        memset(mask_pixels, 0, sizeof(mask_pixels));

        int out_x, out_y, out_w, out_h;
        rc = cfont.execute_and_rasterize(gid, pixel_size, aa_level,
                                          mask, out_x, out_y, out_w, out_h);

        // ── Render with stb_truetype ──
        int stb_gid = stbtt_FindGlyphIndex(&stbfi, (int)gr.cp);
        int stb_w = 0, stb_h = 0, stb_xoff = 0, stb_yoff = 0;
        unsigned char *stb_bitmap = nullptr;
        if (stb_gid != 0) {
            stb_bitmap = stbtt_GetGlyphBitmap(&stbfi, stb_scale, stb_scale,
                                               stb_gid, &stb_w, &stb_h,
                                               &stb_xoff, &stb_yoff);
        }

        // Paths
        char img_path[256], cmp_path[256], img_rel[256], cmp_rel[256];
        snprintf(img_path, sizeof(img_path), "%s/images/glyph_%04X.png", out_dir, gr.cp);
        snprintf(cmp_path, sizeof(cmp_path), "%s/compare/glyph_%04X.png", out_dir, gr.cp);
        snprintf(img_rel, sizeof(img_rel), "images/glyph_%04X.png", gr.cp);
        snprintf(cmp_rel, sizeof(cmp_rel), "compare/glyph_%04X.png", gr.cp);

        // Write our glyph PNG (inverted, upscaled)
        if (out_w > 0 && out_h > 0) {
            write_glyph_png(img_path, mask_pixels, out_w, out_h, upscale);
        }

        // Write side-by-side comparison — aligned by glyph origin
        if (out_w > 0 && out_h > 0 && stb_bitmap && stb_w > 0 && stb_h > 0) {
            // Both renderers produce bitmaps offset from the glyph cell origin.
            // Our renderer: mask starts at (out_x, out_y) in the cell.
            //   out_y = ascender_px - yMax_px (distance from cell top to glyph top)
            // stb_truetype: bitmap at (stb_xoff, stb_yoff) from BASELINE.
            //   stb_yoff is NEGATIVE when the bitmap extends above the baseline.
            //   To convert to cell-relative: cell_y = stb_yoff + ascent_px
            //   where ascent_px = stb_ascender * stb_scale
            int stb_ascent_i, stb_descent_i, stb_linegap_i;
            stbtt_GetFontVMetrics(&stbfi, &stb_ascent_i, &stb_descent_i, &stb_linegap_i);
            int stb_ascent_px = (int)(stb_ascent_i * stb_scale + 0.5f);

            int our_ox = out_x;   // our x-offset in cell (from cell left)
            int our_oy = out_y;   // our y-offset in cell (from cell top)
            int stb_ox = stb_xoff;  // stb x-offset in cell (from cell left)
            int stb_oy = stb_yoff + stb_ascent_px;  // convert baseline→cell-top relative

            int canvas_x0 = std::min(our_ox, stb_ox);
            int canvas_y0 = std::min(our_oy, stb_oy);
            int canvas_x1 = std::max(our_ox + out_w, stb_ox + stb_w);
            int canvas_y1 = std::max(our_oy + out_h, stb_oy + stb_h);
            int cw = canvas_x1 - canvas_x0;
            int ch = canvas_y1 - canvas_y0;

            // Create two aligned grayscale canvases
            std::vector<uint8_t> our_canvas(cw * ch, 0);
            std::vector<uint8_t> stb_canvas(cw * ch, 0);

            for (int y = 0; y < out_h; y++)
                for (int x = 0; x < out_w; x++)
                    our_canvas[(y + our_oy - canvas_y0) * cw + (x + our_ox - canvas_x0)] = mask_pixels[y * mask.stride + x];

            for (int y = 0; y < stb_h; y++)
                for (int x = 0; x < stb_w; x++)
                    stb_canvas[(y + stb_oy - canvas_y0) * cw + (x + stb_ox - canvas_x0)] = stb_bitmap[y * stb_w + x];

            write_comparison_png(cmp_path,
                                our_canvas.data(), cw, ch,
                                stb_canvas.data(), cw, ch,
                                upscale);

            // Compute pixel difference on aligned canvases
            int diff_pixels = 0;
            int overlap_pixels = 0;
            for (int y = 0; y < ch; y++) {
                for (int x = 0; x < cw; x++) {
                    int our_v = our_canvas[y * cw + x];
                    int stb_v = stb_canvas[y * cw + x];
                    overlap_pixels++;
                    if (abs(our_v - stb_v) > 20)
                        diff_pixels++;
                }
            }
            total_diff_pixels += diff_pixels;
            total_ref_pixels += overlap_pixels;
        }

        // Report header
        report += "### ";
        report += gr.label;
        report += " (U+";
        char hex_buf[8]; snprintf(hex_buf, sizeof(hex_buf), "%04X", gr.cp);
        report += hex_buf;
        report += ", glyph ";
        report += std::to_string(gid);
        report += ")\n\n";

        // Comparison image
        if (stb_bitmap && stb_w > 0) {
            report += "**Left**: TTF-VM | **Right**: stb_truetype\n\n";
            report += "!["; report += gr.label; report += " comparison](";
            report += cmp_rel; report += ")\n\n";
        } else if (out_w > 0 && out_h > 0) {
            report += "!["; report += gr.label; report += "](";
            report += img_rel; report += ")\n\n";
        }

        // Metadata
        report += "- **Bounding box**: (";
        report += std::to_string(ge.x_min) + ", " + std::to_string(ge.y_min);
        report += ") → (" + std::to_string(ge.x_max) + ", " + std::to_string(ge.y_max);
        report += ") font units\n";
        report += "- **Advance**: " + std::to_string(ge.advance) + " font units\n";
        report += "- **LSB**: " + std::to_string(ge.lsb) + " font units\n";
        report += "- **Bytecode**: " + std::to_string(ge.bytecode_len) + " bytes\n";
        report += "- **Rendered**: " + std::to_string(out_w) + "×" + std::to_string(out_h);
        report += " px → " + std::to_string(out_w * upscale) + "×" + std::to_string(out_h * upscale);
        report += " (upscaled)\n";
        if (stb_bitmap) {
            report += "- **stb_truetype**: " + std::to_string(stb_w) + "×" + std::to_string(stb_h);
            report += " px (offset " + std::to_string(stb_xoff) + "," + std::to_string(stb_yoff) + ")\n";
        }
        report += "\n";

        // Disassembly
        report += "<details><summary>VM Bytecode Disassembly</summary>\n\n";
        report += "```\n";
        auto lines = disassemble(ge.bytecode, ge.bytecode_len);
        for (auto &line : lines) {
            char offbuf[16];
            snprintf(offbuf, sizeof(offbuf), "%3d | ", line.offset);
            report += offbuf;
            report += line.text;
            report += "\n";
        }
        report += "```\n\n";
        report += "</details>\n\n";

        if (stb_bitmap) stbtt_FreeBitmap(stb_bitmap, nullptr);
    }

    // Summary diff
    if (total_ref_pixels > 0) {
        float diff_pct = 100.0f * (float)total_diff_pixels / (float)total_ref_pixels;
        char diff_str[64];
        snprintf(diff_str, sizeof(diff_str), "%.2f%%", diff_pct);
        report += "## Rendering Comparison Summary\n\n";
        report += "| Metric | Value |\n";
        report += "|--------|------|\n";
        report += "| Total compared pixels | " + std::to_string(total_ref_pixels) + " |\n";
        report += "| Differing pixels (>20 gray diff) | " + std::to_string(total_diff_pixels) + " |\n";
        report += "| Difference ratio | " + std::string(diff_str) + " |\n\n";
        report += "> Note: pixel difference includes subpixel positioning differences ";
        report += "between our renderer and stb_truetype. The two renderers use ";
        report += "different scanline rasterization algorithms and may differ by ";
        report += "±1 pixel in edge placement. A difference ratio under 5% is ";
        report += "considered acceptable for a v1 renderer.\n\n";
    }

    // Write report
    char report_path[256];
    snprintf(report_path, sizeof(report_path), "%s/glyph-atlas.md", out_dir);
    FILE *rf = fopen(report_path, "w");
    if (rf) {
        fwrite(report.c_str(), 1, report.size(), rf);
        fclose(rf);
        printf("Wrote report: %s (%zu bytes)\n", report_path, report.size());
    }

    printf("Comparison: %d / %d pixels differ (%.2f%%)\n",
           total_diff_pixels, total_ref_pixels,
           100.0f * (float)total_diff_pixels / (float)std::max(1, total_ref_pixels));

    delete cfont_ptr;
    free(font_data);
    return 0;
}

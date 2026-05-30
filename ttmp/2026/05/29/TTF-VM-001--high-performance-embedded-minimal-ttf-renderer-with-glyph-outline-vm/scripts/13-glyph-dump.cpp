// 13-glyph-dump.cpp — Dump per-glyph decoded data for SQLite validation
// Compile: g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -fno-threadsafe-statics -DVM_STATIC_ALLOC -Wno-missing-field-initializers -o glyph_dump 13-glyph-dump.cpp
// Usage: ./glyph_dump <font.ttf> [glyph_id_min] [glyph_id_max]
//   Outputs JSONL (one JSON object per line) for each glyph

#include "render.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return nullptr; }
    fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len);
    size_t rd = fread(buf, 1, out_len, f); (void)rd;
    fclose(f); return buf;
}

// Write a JSON-escaped string
static void json_str(const char *s) {
    putchar('"');
    for (; *s; s++) {
        if (*s == '"') printf("\\\"");
        else if (*s == '\\') printf("\\\\");
        else putchar(*s);
    }
    putchar('"');
}

// Write a JSON array of ints
template<typename T, size_t N>
static void json_int_array(T (&arr)[N], int count) {
    putchar('[');
    for (int i = 0; i < count; i++) {
        if (i) putchar(',');
        printf("%d", (int)arr[i]);
    }
    putchar(']');
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <font.ttf> [gid_min] [gid_max]\n", argv[0]);
        return 1;
    }

    size_t font_len;
    uint8_t *font_data = read_file(argv[1], font_len);
    if (!font_data) return 1;

    int gid_min = argc >= 3 ? atoi(argv[2]) : 0;
    int gid_max = argc >= 4 ? atoi(argv[3]) : 65535;

    using TF = CompiledFont<2048, 4096, 2048, 4096>;
    TF *cf = new TF();
    int rc = cf->font.parse(font_data, font_len);
    if (rc < 0) { fprintf(stderr, "Parse failed\n"); return 1; }
    rc = cf->compile_all();
    if (rc < 0) { fprintf(stderr, "Compile failed\n"); return 1; }

    if (gid_max >= (int)cf->font.num_glyphs) gid_max = cf->font.num_glyphs - 1;

    // Dump each glyph
    PathBuffer<2048> path;
    BytecodeWriter<4096> bc;

    for (int gid = gid_min; gid <= gid_max; gid++) {
        path.clear();
        bc.reset();

        rc = decode_glyph(cf->font, (uint16_t)gid, path);

        printf("{");
        printf("\"gid\":%d", gid);
        printf(",\"valid\":%s", rc >= 0 ? "true" : "false");
        if (rc < 0) {
            printf(",\"error\":%d", rc);
        }

        // Count contours by counting MOVE commands
        int n_contours = 0;
        for (size_t i = 0; i < path.count; i++) {
            if (path.cmds[i].op == PATH_MOVE) n_contours++;
        }
        printf(",\"num_contours\":%d", n_contours);
        printf(",\"num_points\":%zu", path.count);
        printf(",\"advance\":%d", path.advance);
        printf(",\"lsb\":%d", path.lsb);
        printf(",\"x_min\":%d", path.x_min);
        printf(",\"y_min\":%d", path.y_min);
        printf(",\"x_max\":%d", path.x_max);
        printf(",\"y_max\":%d", path.y_max);

        // Count on-curve points
        int oncurve = 0;
        for (size_t i = 0; i < path.count; i++) {
            if (path.cmds[i].op == PATH_MOVE || path.cmds[i].op == PATH_LINE ||
                path.cmds[i].op == PATH_HLINE || path.cmds[i].op == PATH_VLINE)
                oncurve++;
        }

        // Output per-point data: [op, x, y] for each point
        printf(",\"points\":[");
        bool first = true;
        int32_t cx = 0, cy = 0;
        for (size_t i = 0; i < path.count; i++) {
            const PathCmd &cmd = path.cmds[i];
            if (!first) putchar(',');
            first = false;

            int32_t px, py;
            switch (cmd.op) {
            case PATH_MOVE:  px = cmd.x; py = cmd.y; cx = px; cy = py; break;
            case PATH_LINE:  px = cmd.x; py = cmd.y; cx = px; cy = py; break;
            case PATH_QUAD:  px = cmd.x; py = cmd.y; cx = px; cy = py; break;
            case PATH_HLINE: px = cmd.x; py = cy; cx = px; break;
            case PATH_VLINE: px = cx; py = cmd.y; cy = py; break;
            case PATH_CLOSE: px = 0; py = 0; break;
            default: px = 0; py = 0; break;
            }

            const char *op_str = "???";
            switch (cmd.op) {
            case PATH_MOVE:  op_str = "M"; break;
            case PATH_LINE:  op_str = "L"; break;
            case PATH_QUAD:  op_str = "Q"; break;
            case PATH_HLINE: op_str = "H"; break;
            case PATH_VLINE: op_str = "V"; break;
            case PATH_CLOSE: op_str = "Z"; break;
            case PATH_COMPOUND_REF: op_str = "C"; break;
            }

            printf("[%d,%d,\"%s\"]", px, py, op_str);
        }
        printf("]");

        // Bytecode size
        // Re-compile to get bytecode
        path.clear();
        bc.reset();
        decode_glyph(cf->font, (uint16_t)gid, path);
        opt_remove_zero_length(path);
        opt_detect_hv_lines(path);
        compile_glyph(path, bc);
        printf(",\"bytecode_size\":%zu", bc.size());

        // Bytecode hex dump (first 64 bytes)
        printf(",\"bytecode_hex\":\"");
        size_t hex_len = bc.size() > 64 ? 64 : bc.size();
        for (size_t i = 0; i < hex_len; i++)
            printf("%02x", bc.data()[i]);
        if (bc.size() > 64) printf("...");
        printf("\"");

        // Compiled glyph info from CompiledFont
        if (gid < (int)cf->num_compiled && cf->glyphs[gid].valid) {
            printf(",\"compiled_bytecode_size\":%zu", cf->glyphs[gid].bytecode_len);
            printf(",\"compiled_advance\":%d", cf->glyphs[gid].advance);
        }

        printf("}\n");
    }

    delete cf;
    free(font_data);
    return 0;
}

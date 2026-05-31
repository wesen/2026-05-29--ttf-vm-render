// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/dropout-detect ttmp/.../scripts/39-dropout-detect.cpp -lm && /tmp/dropout-detect

// Detect dropout: pixels where stb_truetype has coverage but our renderer doesn't
// This reveals thin stems that vanish because both edges land in the same pixel
#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <algorithm>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

static void flip_mask(uint8_t *buf, int w, int h) {
    for (int y = 0; y < h/2; y++) {
        uint8_t *rt = buf + y*w, *rb = buf + (h-1-y)*w;
        for (int x = 0; x < w; x++) { uint8_t t=rt[x]; rt[x]=rb[x]; rb[x]=t; }
    }
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));

    // Test glyphs that are prone to dropout: thin strokes, serifs
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {44,"I"}, {47,"r"}, {84,"t"}, {85,"u"}, {95,"l"},  // thin stems
        {36,"A"}, {49,"M"}, {57,"V"},  // diagonal thin strokes
        {68,"a"}, {101,"e"},  // small counters
    };

    printf("=== Dropout detection: pixels where stb has coverage but we don't ===\n\n");
    printf("%-6s %-6s %-8s %-8s %-8s %-8s %-8s %-8s\n",
        "Glyph", "Size", "stb_px", "our_px", "dropped", "stb_only", "our_only", "drop%");
    printf("%s\n", std::string(72, '-').c_str());

    for (int px : {12, 16, 20, 24, 32}) {
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
        int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
        float stb_asc_px = sa * stb_scale;

        for (auto &g : glyphs) {
            if (!cf->glyphs[g.gid].valid || cf->glyphs[g.gid].bytecode_len == 0) continue;

            // Our render
            uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
            memset(our_buf, 0, 256*256);
            int ox,oy,ow,oh;
            cf->execute_and_rasterize(g.gid, px, 8, m, ox, oy, ow, oh);

            // stb render
            int sw,sh,sxoff,syoff;
            uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, g.gid,
                &sw, &sh, &sxoff, &syoff);
            int stb_yoff_cell = (int)(syoff + stb_asc_px);

            // Compare: count dropout pixels
            int x0 = std::min(ox, sxoff), y0 = std::min(oy, stb_yoff_cell);
            int x1 = std::max(ox+ow, sxoff+sw), y1 = std::max(oy+oh, stb_yoff_cell+sh);

            int stb_total=0, our_total=0, dropped=0, stb_only=0, our_only=0;
            for (int y = y0; y < y1; y++) {
                for (int x = x0; x < x1; x++) {
                    int ax=x-ox, ay=y-oy;
                    uint8_t av = (ax>=0&&ax<ow&&ay>=0&&ay<oh) ? our_buf[ay*m.stride+ax] : 0;
                    int bx=x-sxoff, by=y-stb_yoff_cell;
                    uint8_t bv = (bx>=0&&bx<sw&&by>=0&&by<sh) ? stb_bmp[by*sw+bx] : 0;

                    if (av > 0) our_total++;
                    if (bv > 0) stb_total++;
                    if (bv > 0 && av == 0) { dropped++; stb_only++; }
                    if (av > 0 && bv == 0) { our_only++; }
                }
            }

            double drop_pct = stb_total > 0 ? 100.0 * dropped / stb_total : 0;
            printf("%-6s %-6d %-8d %-8d %-8d %-8d %-8d %-6.1f%%\n",
                g.name, px, stb_total, our_total, dropped, stb_only, our_only, drop_pct);

            stbtt_FreeBitmap(stb_bmp, nullptr);
        }
        printf("\n");
    }

    // Generate dropout visualization at 16px
    printf("Generating dropout visualization at 16px...\n");
    int px = 16;
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
    float stb_asc_px = sa * stb_scale;

    // 8× upscale for visibility
    int scale = 8;
    int cols = 4, rows = 3;
    int cell_w = 384 / cols;
    int grid_w = 384, grid_h = rows * cell_w;
    uint8_t *grid = (uint8_t*)calloc(grid_w * grid_h, 1);
    memset(grid, 255, grid_w * grid_h);

    int gi = 0;
    for (auto &g : glyphs) {
        if (!cf->glyphs[g.gid].valid || cf->glyphs[g.gid].bytecode_len == 0) continue;
        if (gi >= cols*rows) break;

        uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
        memset(our_buf, 0, 256*256);
        int ox,oy,ow,oh;
        cf->execute_and_rasterize(g.gid, px, 8, m, ox, oy, ow, oh);

        int sw,sh,sxoff,syoff;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, g.gid,
            &sw, &sh, &sxoff, &syoff);
        int stb_yoff_cell = (int)(syoff + stb_asc_px);

        int col = gi % cols, row = gi / cols;
        int cx = col * cell_w + cell_w/2, cy = row * cell_w + cell_w/2;

        // Render dropout map (3 colors): stb_only=red(180), both=dark(40), our_only=blue(180), neither=white(255)
        // Upscale 8× into the grid
        int x0 = std::min(ox, sxoff), y0 = std::min(oy, stb_yoff_cell);
        int x1 = std::max(ox+ow, sxoff+sw), y1 = std::max(oy+oh, stb_yoff_cell+sh);
        int cw = x1-x0+2, ch = y1-y0+2;

        // Center the glyph in the cell
        int dst_x = cx - (cw*scale)/2;
        int dst_y = cy - (ch*scale)/2;

        for (int y = 0; y < ch; y++) {
            for (int x = 0; x < cw; x++) {
                int gx = x0+x, gy = y0+y;
                int ax=gx-ox, ay=gy-oy;
                uint8_t av = (ax>=0&&ax<ow&&ay>=0&&ay<oh) ? our_buf[ay*m.stride+ax] : 0;
                int bx=gx-sxoff, by=gy-stb_yoff_cell;
                uint8_t bv = (bx>=0&&bx<sw&&by>=0&&by<sh) ? stb_bmp[by*sw+bx] : 0;

                // Grayscale for thermal: dropout=bright, match=dark, neither=white
                uint8_t v;
                if (av > 0 && bv > 0) v = 40;         // both have coverage — dark
                else if (bv > 0 && av == 0) v = 200;   // DROPOUT — bright!
                else if (av > 0 && bv == 0) v = 120;   // our only — medium
                else v = 255;                            // neither — white

                for (int dy = 0; dy < scale; dy++) {
                    for (int dx = 0; dx < scale; dx++) {
                        int px2 = dst_x + x*scale + dx;
                        int py2 = dst_y + y*scale + dy;
                        if (px2>=0&&px2<grid_w&&py2>=0&&py2<grid_h)
                            grid[py2*grid_w+px2] = v;
                    }
                }
            }
        }

        stbtt_FreeBitmap(stb_bmp, nullptr);
        gi++;
    }

    // Write grayscale PNG
    uint8_t *rgb = (uint8_t*)malloc(grid_w*grid_h*3);
    for (int i=0;i<grid_w*grid_h;i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=grid[i];
    stbi_write_png("/tmp/dropout-16px.png", grid_w, grid_h, 3, rgb, grid_w*3);
    printf("Wrote /tmp/dropout-16px.png\n");

    free(rgb); free(grid);
    delete cf; free(fd);
    return 0;
}

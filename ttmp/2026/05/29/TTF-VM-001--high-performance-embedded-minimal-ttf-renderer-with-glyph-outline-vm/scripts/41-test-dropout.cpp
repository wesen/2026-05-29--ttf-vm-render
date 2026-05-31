// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/test-dropout ttmp/.../scripts/41-test-dropout.cpp -lm && /tmp/test-dropout

// Test dropout control: compare rendering quality with and without
// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/test-dropout /tmp/test-dropout.cpp -lm && /tmp/test-dropout

#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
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

struct DiffResult {
    long long sum_diff;
    int max_diff, total, nonzero, dropped;
};

static DiffResult diff_aligned(const uint8_t *a, int aw, int ah, int as, int ax, int ay,
                               const uint8_t *b, int bw, int bh, int bs, int bx, int by) {
    DiffResult r = {0, 0, 0, 0, 0};
    int x0 = std::min(ax, bx), y0 = std::min(ay, by);
    int x1 = std::max(ax+aw, bx+bw), y1 = std::max(ay+ah, by+bh);
    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            int axi=x-ax, ayi=y-ay;
            uint8_t av = (axi>=0&&axi<aw&&ayi>=0&&ayi<ah) ? a[ayi*as+axi] : 0;
            int bxi=x-bx, byi=y-by;
            uint8_t bv = (bxi>=0&&bxi<bw&&byi>=0&&byi<bh) ? b[byi*bs+bxi] : 0;
            if (av>0||bv>0) {
                r.total++;
                int d = abs((int)av-(int)bv);
                r.sum_diff += d;
                if (d > 0) r.nonzero++;
                if (d > r.max_diff) r.max_diff = d;
                // Dropout: stb has coverage but we don't
                if (bv > 0 && av == 0) r.dropped++;
            }
        }
    }
    return r;
}

static void render_our(CF *cf, uint16_t gid, int px, int aa, bool dropout,
                       uint8_t *buf, int &ow, int &oh) {
    const auto &ge = cf->glyphs[gid];
    int32_t fh = cf->font.ascender - cf->font.descender;
    fixed_t scale = (fixed_t)(((int64_t)px * FIXED_ONE * FIXED_ONE) / fh);
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min_font = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max_font = scale_font_units(ge.y_max, scale);
    ow = ((fx_max-fx_min)>>FRAC_BITS)+2;
    oh = ((fy_max_font-fy_min_font)>>FRAC_BITS)+2;
    if (ow<=0||oh<=0||ow>256||oh>256) { ow=oh=0; return; }
    fixed_t pox = -(fx_min & ~63);
    fixed_t poy = -(fy_min_font & ~63);
    EdgeBuffer<4096> eb; GlyphVM<4096> vm(eb);
    vm.reset(); vm.scale=scale; vm.pen.x=pox; vm.pen.y=poy;
    vm.xform=Transform::identity(); vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
    vm.execute(ge.bytecode);
    memset(buf, 0, 256*256);
    CoverageMask m{buf,256}; m.width=ow; m.height=oh; m.stride=ow;
    rasterize_ael<4096>(eb, ow, oh, aa, m, dropout);
    flip_mask(buf, ow, oh);
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd, fl); cf->compile_all();
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));

    struct { uint16_t gid; const char *name; } glyphs[] = {
        {44,"I"}, {47,"r"}, {84,"t"}, {36,"A"}, {57,"V"}, {101,"e"},
    };

    printf("=== Dropout control: no-dropout vs dropout vs stb ===\n\n");
    printf("%-6s %-6s %-20s %-8s %-8s %-8s %-8s %-8s\n",
        "Glyph", "Size", "Variant", "MeanDiff", "MaxDiff", "PctNZ", "Dropped", "Dropped%");
    printf("%s\n", std::string(84, '-').c_str());

    for (int px : {12, 16, 20, 24, 32, 48}) {
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
        int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
        float stb_asc_px = sa * stb_scale;

        for (auto &g : glyphs) {
            if (!cf->glyphs[g.gid].valid || cf->glyphs[g.gid].bytecode_len == 0) continue;

            // stb render
            int sw,sh,sxoff,syoff;
            uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, g.gid,
                &sw, &sh, &sxoff, &syoff);
            int stb_yoff_cell = (int)(syoff + stb_asc_px);

            // No dropout
            uint8_t buf_no[256*256]; int nw,nh;
            render_our(cf, g.gid, px, 8, false, buf_no, nw, nh);

            // With dropout
            uint8_t buf_yes[256*256]; int yw,yh;
            render_our(cf, g.gid, px, 8, true, buf_yes, yw, yh);

            auto d_no = diff_aligned(buf_no, nw, nh, nw, 0, 0,
                                      stb_bmp, sw, sh, sw, sxoff, stb_yoff_cell);
            auto d_yes = diff_aligned(buf_yes, yw, yh, yw, 0, 0,
                                       stb_bmp, sw, sh, sw, sxoff, stb_yoff_cell);

            double mean_no = d_no.total > 0 ? (double)d_no.sum_diff / d_no.total : 0;
            double mean_yes = d_yes.total > 0 ? (double)d_yes.sum_diff / d_yes.total : 0;
            double pct_no = d_no.total > 0 ? 100.0*d_no.nonzero/d_no.total : 0;
            double pct_yes = d_yes.total > 0 ? 100.0*d_yes.nonzero/d_yes.total : 0;
            double drop_pct_no = d_no.total > 0 ? 100.0*d_no.dropped/d_no.total : 0;
            double drop_pct_yes = d_yes.total > 0 ? 100.0*d_yes.dropped/d_yes.total : 0;

            printf("%-6s %-6d %-20s %-8.1f %-8d %-8.1f %-8d %-6.1f%%\n",
                g.name, px, "no-dropout", mean_no, d_no.max_diff, pct_no, d_no.dropped, drop_pct_no);
            printf("%-6s %-6d %-20s %-8.1f %-8d %-8.1f %-8d %-6.1f%%\n",
                g.name, px, "+dropout", mean_yes, d_yes.max_diff, pct_yes, d_yes.dropped, drop_pct_yes);

            stbtt_FreeBitmap(stb_bmp, nullptr);
        }
        printf("\n");
    }

    // All-glyph sweep: count total dropped pixels with and without dropout control
    printf("=== All-glyph dropout sweep at 20px ===\n");
    int total_no=0, total_yes=0, glyph_count=0;
    for (uint16_t gid = 0; gid < cf->num_compiled; gid++) {
        if (!cf->glyphs[gid].valid || cf->glyphs[gid].bytecode_len == 0) continue;

        float stb_scale = stbtt_ScaleForPixelHeight(&stb, 20.0f);
        int sw,sh,sxoff,syoff;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, gid, &sw, &sh, &sxoff, &syoff);
        int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
        float stb_asc_px = sa * stb_scale;
        int stb_yoff_cell = (int)(syoff + stb_asc_px);

        uint8_t buf_no[256*256]; int nw,nh;
        render_our(cf, gid, 20, 8, false, buf_no, nw, nh);

        uint8_t buf_yes[256*256]; int yw,yh;
        render_our(cf, gid, 20, 8, true, buf_yes, yw, yh);

        auto d_no = diff_aligned(buf_no, nw, nh, nw, 0, 0,
                                  stb_bmp, sw, sh, sw, sxoff, stb_yoff_cell);
        auto d_yes = diff_aligned(buf_yes, yw, yh, yw, 0, 0,
                                   stb_bmp, sw, sh, sw, sxoff, stb_yoff_cell);

        total_no += d_no.dropped;
        total_yes += d_yes.dropped;
        glyph_count++;
        stbtt_FreeBitmap(stb_bmp, nullptr);
    }
    printf("Dropped pixels (no dropout): %d\n", total_no);
    printf("Dropped pixels (+ dropout):  %d\n", total_yes);
    printf("Reduction: %.1f%%\n", total_no > 0 ? 100.0*(total_no-total_yes)/total_no : 0);

    delete cf; free(fd);
    return 0;
}

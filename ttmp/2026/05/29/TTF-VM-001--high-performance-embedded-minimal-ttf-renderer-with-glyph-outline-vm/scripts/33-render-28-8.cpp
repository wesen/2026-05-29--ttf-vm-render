// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && sed -i 's/FRAC_BITS   = 6/FRAC_BITS   = 8/' src/vm_types.h && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/render-28_8 ttmp/.../scripts/33-render-28-8.cpp -lm && /tmp/render-28_8  # RESTORE vm_types.h after!  // RESULT: 28.8 WORSE than 26.6 at 24px — FRAC_BITS affects coverage accumulation

#include <string>
// Render glyphs at 28.8 fixed-point and compare against stb_truetype
// Uses modified vm_types.h with FRAC_BITS=8
#include "render.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <initializer_list>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

int main() {
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    stbtt_fontinfo stb; stbtt_InitFont(&stb, fd, stbtt_GetFontOffsetForIndex(fd, 0));
    
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50,"O"}, {37,"B"}, {19,"0"}, {44,"I"}, {57,"V"}, {101,"e"},
    };
    
    printf("=== 28.8 fixed-point vs stb_truetype ===\n");
    printf("%-6s %-8s %-12s %-12s %-12s %-12s\n", "Glyph", "Size", "MeanDiff", "MaxDiff", "PctNZ", "Nonzero/Total");
    printf("%s\n", std::string(68, '-').c_str());
    
    for (int px : {24, 32, 48, 64}) {
        float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
        int sa,sd,sl; stbtt_GetFontVMetrics(&stb,&sa,&sd,&sl);
        float stb_asc_px = sa * stb_scale;
        
        for (auto &g : glyphs) {
            uint8_t our_buf[256*256]; CoverageMask m{our_buf, 256};
            memset(our_buf, 0, 256*256);
            int ox,oy,ow,oh;
            cf->execute_and_rasterize(g.gid, px, 8, m, ox, oy, ow, oh);
            
            int sw,sh,sxoff,syoff;
            uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, g.gid, &sw, &sh, &sxoff, &syoff);
            int stb_yoff_cell = (int)(syoff + stb_asc_px);
            
            int x0=std::min(ox,sxoff), y0=std::min(oy,stb_yoff_cell);
            int x1=std::max(ox+ow,sxoff+sw), y1=std::max(oy+oh,stb_yoff_cell+sh);
            int dw=x1-x0+2, dh=y1-y0+2;
            int total=0, nz=0, max_d=0; long long sum=0;
            for (int y=0;y<dh;y++) for (int x=0;x<dw;x++) {
                int cx=x0+x, cy=y0+y;
                int ax=cx-ox, ay=cy-oy;
                uint8_t av = (ax>=0&&ax<ow&&ay>=0&&ay<oh) ? our_buf[ay*m.stride+ax] : 0;
                int bx=cx-sxoff, by=cy-stb_yoff_cell;
                uint8_t bv = (bx>=0&&bx<sw&&by>=0&&by<sh) ? stb_bmp[by*sw+bx] : 0;
                if (av>0||bv>0) { total++; int d=abs((int)av-(int)bv); sum+=d; if(d>0)nz++; if(d>max_d)max_d=d; }
            }
            printf("%-6s %-8d %-12.1f %-12d %-12.1f %-4d/%-4d\n",
                g.name, px, total>0?(double)sum/total:0, max_d,
                total>0?100.0*nz/total:0, nz, total);
            stbtt_FreeBitmap(stb_bmp, nullptr);
        }
        printf("\n");
    }
    
    delete cf; free(fd);
    return 0;
}

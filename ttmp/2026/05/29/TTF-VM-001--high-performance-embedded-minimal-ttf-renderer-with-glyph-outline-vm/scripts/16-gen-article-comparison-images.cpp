// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen_article_images /home/manuel/code/wesen/2026-05-29--ttf-vm-render/ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/scripts/16-gen-article-comparison-images.cpp && /tmp/gen_article_images

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

using namespace ttfvm;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

static uint8_t* upscale_nn(const uint8_t *src, int w, int h, int stride, int scale) {
    uint8_t *dst = (uint8_t*)malloc(w * scale * h * scale);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t v = 255 - src[y * stride + x];  // black-on-white
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    dst[(y * scale + dy) * w * scale + (x * scale + dx)] = v;
                }
            }
        }
    }
    return dst;
}

static void write_comparison(const char *path,
    const uint8_t *our_cov, int ow, int oh,
    const uint8_t *stb_bmp, int sw, int sh,
    int upscale) {
    
    int ouw = ow * upscale, ouh = oh * upscale;
    int stbuw = sw * upscale, stbuh = sh * upscale;
    uint8_t *our_up = upscale_nn(our_cov, ow, oh, ow, upscale);
    
    // STB: invert and upscale
    uint8_t *stb_up = (uint8_t*)malloc(stbuw * stbuh);
    for (int y = 0; y < sh; y++) {
        for (int x = 0; x < sw; x++) {
            uint8_t v = 255 - stb_bmp[y * sw + x];
            for (int dy = 0; dy < upscale; dy++) {
                for (int dx = 0; dx < upscale; dx++) {
                    stb_up[(y * upscale + dy) * stbuw + (x * upscale + dx)] = v;
                }
            }
        }
    }
    
    int divider_w = 4 * upscale;
    int cw = ouw + divider_w + stbuw;
    int ch = std::max(ouh, stbuh);
    
    uint8_t *rgb = (uint8_t*)malloc(cw * ch * 3);
    memset(rgb, 255, cw * ch * 3);  // white
    
    // Our image (left)
    for (int y = 0; y < ouh && y < ch; y++) {
        for (int x = 0; x < ouw && x < cw; x++) {
            uint8_t v = our_up[y * ouw + x];
            rgb[(y * cw + x) * 3] = v;
            rgb[(y * cw + x) * 3 + 1] = v;
            rgb[(y * cw + x) * 3 + 2] = v;
        }
    }
    
    // Red divider
    for (int y = 0; y < ch; y++) {
        for (int x = ouw; x < ouw + divider_w && x < cw; x++) {
            rgb[(y * cw + x) * 3] = 200;
            rgb[(y * cw + x) * 3 + 1] = 60;
            rgb[(y * cw + x) * 3 + 2] = 60;
        }
    }
    
    // STB image (right)
    int rx0 = ouw + divider_w;
    for (int y = 0; y < stbuh && y < ch; y++) {
        for (int x = 0; x < stbuw && (rx0 + x) < cw; x++) {
            uint8_t v = stb_up[y * stbuw + x];
            rgb[(y * cw + rx0 + x) * 3] = v;
            rgb[(y * cw + rx0 + x) * 3 + 1] = v;
            rgb[(y * cw + rx0 + x) * 3 + 2] = v;
        }
    }
    
    stbi_write_png(path, cw, ch, 3, rgb, cw * 3);
    free(rgb); free(our_up); free(stb_up);
}

static void write_single(const char *path, const uint8_t *cov, int w, int h, int stride, int upscale) {
    uint8_t *up = upscale_nn(cov, w, h, stride, upscale);
    int uw = w * upscale, uh = h * upscale;
    uint8_t *rgb = (uint8_t*)malloc(uw * uh * 3);
    for (int i = 0; i < uw * uh; i++) {
        rgb[i*3] = rgb[i*3+1] = rgb[i*3+2] = up[i];
    }
    stbi_write_png(path, uw, uh, 3, rgb, uw * 3);
    free(rgb); free(up);
}

int main() {
    const char *outdir = "/home/manuel/code/wesen/go-go-golems/go-go-parc/Projects/2026/05/29/images-ttf-rasterizer";
    int px = 64, aa = 8, upscale = 8;
    
    size_t font_len;
    uint8_t *font_data = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", font_len);
    
    using CF = CompiledFont<2048, 4096, 2048, 4096>;
    CF *cf = new CF();
    cf->font.parse(font_data, font_len);
    cf->compile_all();
    
    stbtt_fontinfo stb;
    stbtt_InitFont(&stb, font_data, stbtt_GetFontOffsetForIndex(font_data, 0));
    float stb_scale = stbtt_ScaleForPixelHeight(&stb, (float)px);
    
    uint8_t mask_buf[256*256];
    
    struct Glyph { uint16_t gid; const char *name; const char *cmp_file; const char *single_file; };
    Glyph glyphs[] = {
        {50, "O",    "compare-O",     "our-O"},
        {37, "B",    "compare-B",     "our-B"},
        {19, "zero", "compare-zero",  "our-zero"},
        {44, "I",    "compare-I",     "our-I"},
        {57, "V",    "compare-V",     "our-V"},
        {101,"e",    "compare-e",     "our-e"},
    };
    
    for (auto &g : glyphs) {
        CoverageMask m{mask_buf, 256};
        memset(mask_buf, 0, sizeof(mask_buf));
        int out_x, out_y, out_w, out_h;
        cf->execute_and_rasterize(g.gid, px, aa, m, out_x, out_y, out_w, out_h);
        
        int stb_w, stb_h, stb_xoff, stb_yoff;
        uint8_t *stb_bmp = stbtt_GetGlyphBitmap(&stb, stb_scale, stb_scale, g.gid,
            &stb_w, &stb_h, &stb_xoff, &stb_yoff);
        
        char path[512];
        snprintf(path, sizeof(path), "%s/%s.png", outdir, g.cmp_file);
        write_comparison(path, mask_buf, out_w, out_h, stb_bmp, stb_w, stb_h, upscale);
        printf("Wrote %s\n", path);
        
        snprintf(path, sizeof(path), "%s/%s.png", outdir, g.single_file);
        write_single(path, mask_buf, out_w, out_h, out_w, upscale);
        printf("Wrote %s\n", path);
        
        stbtt_FreeBitmap(stb_bmp, nullptr);
    }
    
    delete cf;
    free(font_data);
    return 0;
}

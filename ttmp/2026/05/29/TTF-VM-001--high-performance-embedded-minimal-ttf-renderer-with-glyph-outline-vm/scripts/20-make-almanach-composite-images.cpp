// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -o /tmp/make_almanach_images /home/manuel/code/wesen/2026-05-29--ttf-vm-render/ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/scripts/20-make-almanach-composite-images.cpp -lm && /tmp/make_almanach_images  # NOTE: needs stb_image.h, stb_image_resize2.h, stb_image_write.h in include path

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct Img {
    uint8_t *data; int w, h, channels;
    bool load(const char *path) {
        data = stbi_load(path, &w, &h, &channels, 4);  // force RGBA
        return data != nullptr;
    }
    void free() { stbi_image_free(data); }
};

// Create side-by-side before/after image fitting in maxW
static void make_before_after(const char *before_path, const char *after_path,
    const char *out_path, int max_w, const char *label_before, const char *label_after) {
    Img bef, aft;
    if (!bef.load(before_path) || !aft.load(after_path)) {
        fprintf(stderr, "Failed to load %s or %s\n", before_path, after_path);
        return;
    }
    
    // Scale both to same height, fitting in maxW
    int gap = 8;
    int avail = max_w - gap;
    int half = avail / 2;
    
    // Scale each to fit half width, maintaining aspect ratio, same target height
    int max_h = 200;
    int bef_sw = half; int bef_sh = bef.h * half / bef.w;
    int aft_sw = half; int aft_sh = aft.h * half / aft.w;
    int target_h = (bef_sh > max_h || aft_sh > max_h) ? max_h : std::max(bef_sh, aft_sh);
    
    // Recalculate widths for target_h
    bef_sw = bef.w * target_h / bef.h;
    aft_sw = aft.w * target_h / aft.h;
    if (bef_sw > half) { bef_sw = half; target_h = bef.h * half / bef.w; aft_sw = aft.w * target_h / aft.h; }
    if (aft_sw > half) { aft_sw = half; target_h = aft.h * half / aft.h; bef_sw = bef.w * target_h / bef.w; }
    
    uint8_t *bef_r = (uint8_t*)malloc(bef_sw * target_h * 4);
    uint8_t *aft_r = (uint8_t*)malloc(aft_sw * target_h * 4);
    stbir_resize_uint8_linear(bef.data, bef.w, bef.h, bef.w*4, bef_r, bef_sw, target_h, bef_sw*4, STBIR_4CHANNEL);
    stbir_resize_uint8_linear(aft.data, aft.w, aft.h, aft.w*4, aft_r, aft_sw, target_h, aft_sw*4, STBIR_4CHANNEL);
    
    int cw = bef_sw + gap + aft_sw;
    int ch = target_h;
    uint8_t *canvas = (uint8_t*)calloc(cw * ch, 4);
    // White background
    for (int i = 0; i < cw*ch; i++) { canvas[i*4]=255; canvas[i*4+1]=255; canvas[i*4+2]=255; canvas[i*4+3]=255; }
    
    // Paste before
    for (int y = 0; y < target_h; y++)
        for (int x = 0; x < bef_sw; x++)
            for (int c = 0; c < 4; c++)
                canvas[(y*cw+x)*4+c] = bef_r[(y*bef_sw+x)*4+c];
    // Paste after
    int ax = bef_sw + gap;
    for (int y = 0; y < target_h; y++)
        for (int x = 0; x < aft_sw; x++)
            for (int c = 0; c < 4; c++)
                canvas[(y*cw+ax+x)*4+c] = aft_r[(y*aft_sw+x)*4+c];
    // Red divider
    for (int y = 0; y < ch; y++)
        for (int x = bef_sw; x < bef_sw+gap; x++) {
            canvas[(y*cw+x)*4+0] = 180;
            canvas[(y*cw+x)*4+1] = 50;
            canvas[(y*cw+x)*4+2] = 50;
            canvas[(y*cw+x)*4+3] = 255;
        }
    
    stbi_write_png(out_path, cw, ch, 4, canvas, cw*4);
    printf("Wrote %s (%dx%d)\n", out_path, cw, ch);
    
    free(bef_r); free(aft_r); free(canvas);
    bef.free(); aft.free();
}

// Create a comparison image fitting in maxW
static void make_comparison(const char *compare_path, const char *out_path, int max_w) {
    Img img;
    if (!img.load(compare_path)) { fprintf(stderr, "Failed to load %s\n", compare_path); return; }
    
    int new_w = max_w;
    int new_h = img.h * max_w / img.w;
    if (new_h > 350) { new_h = 350; new_w = img.w * new_h / img.h; }
    
    uint8_t *resized = (uint8_t*)malloc(new_w * new_h * 4);
    stbir_resize_uint8_linear(img.data, img.w, img.h, img.w*4, resized, new_w, new_h, new_w*4, STBIR_4CHANNEL);
    
    stbi_write_png(out_path, new_w, new_h, 4, resized, new_w*4);
    printf("Wrote %s (%dx%d)\n", out_path, new_w, new_h);
    
    free(resized); img.free();
}

int main() {
    const char *src = "/home/manuel/code/wesen/go-go-golems/go-go-parc/Projects/2026/05/30/images-ttf-rasterizer";
    const char *dst = "/tmp/ttf-almanach/images";
    int pw = 384;  // paper width
    
    // Page 1: Bug 1 - Scale (before/after O)
    make_before_after(
        (std::string(src)+"/bug1-scale-O.png").c_str(),
        (std::string(src)+"/fixed-O.png").c_str(),
        (std::string(dst)+"/p1-bug1-scale-O.png").c_str(),
        pw, "BEFORE", "AFTER");
    
    // Page 2: Bug 2 - Winding (before/after O)
    make_before_after(
        (std::string(src)+"/bug2-winding-O.png").c_str(),
        (std::string(src)+"/fixed-O.png").c_str(),
        (std::string(dst)+"/p2-bug2-winding-O.png").c_str(),
        pw, "BEFORE", "AFTER");
    
    // Page 2: Bug 2 - Winding (before/after B)
    make_before_after(
        (std::string(src)+"/bug2-winding-B.png").c_str(),
        (std::string(src)+"/fixed-B.png").c_str(),
        (std::string(dst)+"/p2-bug2-winding-B.png").c_str(),
        pw, "BEFORE", "AFTER");
    
    // Page 3: Current quality - comparisons
    make_comparison((std::string(src)+"/compare-O.png").c_str(),
        (std::string(dst)+"/p3-compare-O.png").c_str(), pw);
    make_comparison((std::string(src)+"/compare-V.png").c_str(),
        (std::string(dst)+"/p3-compare-V.png").c_str(), pw);
    make_comparison((std::string(src)+"/compare-B.png").c_str(),
        (std::string(dst)+"/p3-compare-B.png").c_str(), pw);
    make_comparison((std::string(src)+"/compare-e.png").c_str(),
        (std::string(dst)+"/p3-compare-e.png").c_str(), pw);
    
    return 0;
}

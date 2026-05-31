// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen_correct /home/manuel/code/wesen/2026-05-29--ttf-vm-render/ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/scripts/19-gen-fixed-images.cpp && /tmp/gen_correct

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace ttfvm;
using CF = CompiledFont<2048, 4096, 2048, 4096>;

static uint8_t *read_file(const char *path, size_t &out_len) {
    FILE *f = fopen(path, "rb"); fseek(f, 0, SEEK_END); out_len = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc(out_len); (void)fread(buf, 1, out_len, f); fclose(f); return buf;
}

static uint8_t* upscale_nn(const uint8_t *src, int w, int h, int stride, int scale) {
    uint8_t *dst = (uint8_t*)malloc(w * scale * h * scale);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t v = 255 - src[y * stride + x];
            for (int dy = 0; dy < scale; dy++)
                for (int dx = 0; dx < scale; dx++)
                    dst[(y*scale+dy)*w*scale + x*scale+dx] = v;
        }
    return dst;
}

static void write_cov(const char *path, const uint8_t *cov, int w, int h, int stride, int us) {
    uint8_t *up = upscale_nn(cov, w, h, stride, us);
    int uw=w*us, uh=h*us;
    uint8_t *rgb=(uint8_t*)malloc(uw*uh*3);
    for(int i=0;i<uw*uh;i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=up[i];
    stbi_write_png(path, uw, uh, 3, rgb, uw*3);
    free(rgb); free(up);
}

int main() {
    const char *outdir = "/home/manuel/code/wesen/go-go-golems/go-go-parc/Projects/2026/05/29/images-ttf-rasterizer";
    int px=64, aa=8, us=8;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    uint8_t mb[256*256]; CoverageMask m{mb,256};
    char path[512]; int ox,oy,ow,oh;
    
    struct { uint16_t gid; const char *name; } glyphs[] = {
        {50,"fixed-O"}, {37,"fixed-B"}, {19,"fixed-zero"},
        {44,"fixed-I"}, {57,"fixed-V"}, {101,"fixed-e"},
    };
    for (auto &g : glyphs) {
        memset(mb,0,sizeof(mb));
        cf->execute_and_rasterize(g.gid, px, aa, m, ox, oy, ow, oh);
        snprintf(path,sizeof(path),"%s/%s.png",outdir,g.name);
        write_cov(path,mb,ow,oh,ow,us);
        printf("%s: %dx%d\n", g.name, ow, oh);
    }
    
    delete cf; free(fd);
    return 0;
}

// Compile: cd /home/manuel/code/wesen/2026-05-29--ttf-vm-render && g++ -std=c++17 -O2 -Isrc -I. -fno-exceptions -fno-rtti -Wno-missing-field-initializers -Wno-unused-result -o /tmp/gen_bug_images2 /home/manuel/code/wesen/2026-05-29--ttf-vm-render/ttmp/2026/05/29/TTF-VM-001--high-performance-embedded-minimal-ttf-renderer-with-glyph-outline-vm/scripts/18-gen-bug-images.cpp && /tmp/gen_bug_images2

#include "render.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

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

static void write_png(const char *path, const uint8_t *gray, int w, int h) {
    uint8_t *rgb = (uint8_t*)malloc(w*h*3);
    for (int i = 0; i < w*h; i++) rgb[i*3]=rgb[i*3+1]=rgb[i*3+2]=gray[i];
    stbi_write_png(path, w, h, 3, rgb, w*3);
    free(rgb);
}

static void write_cov(const char *path, const uint8_t *cov, int w, int h, int stride, int us) {
    uint8_t *up = upscale_nn(cov, w, h, stride, us);
    write_png(path, up, w*us, h*us);
    free(up);
}

// Custom render with buggy scale (unitsPerEm instead of font height)
static void render_bug_scale(CF *cf, uint16_t gid, int px, int aa, uint8_t *buf, CoverageMask &m,
    int &ox, int &oy, int &ow, int &oh) {
    const auto &ge = cf->glyphs[gid];
    fixed_t scale = (fixed_t)(((int64_t)px*FIXED_ONE*FIXED_ONE) / cf->font.units_per_em);  // BUG
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max = scale_font_units(ge.y_max, scale);
    fixed_t asc = scale_font_units(cf->font.ascender, scale);
    ox = fx_min>>6; oy = (asc-fy_max)>>6;
    ow = ((fx_max-fx_min)>>6)+2; oh = ((fy_max-fy_min)>>6)+2;
    if(ow>256)ow=256; if(oh>256)oh=256;
    
    EdgeBuffer<4096> eb;
    GlyphVM<4096> vm(eb);
    vm.reset(); vm.scale=scale;
    vm.pen.x=-(fx_min&~63); vm.pen.y=-(fy_min&~63);
    vm.xform=Transform::identity();
    vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
    vm.execute(ge.bytecode);
    
    m.pixels=buf; m.width=ow; m.height=oh; m.stride=ow; m.clear();
    rasterize<4096,4096>(eb, ow, oh, aa, m);
    for(int y=0;y<oh/2;y++){
        uint8_t*a=m.pixels+y*m.stride, *b=m.pixels+(oh-1-y)*m.stride;
        for(int x=0;x<ow;x++){uint8_t t=a[x];a[x]=b[x];b[x]=t;}
    }
}

// Custom render with negate-on-swap winding bug
static void render_bug_winding(CF *cf, uint16_t gid, int px, int aa, uint8_t *buf, CoverageMask &m,
    int &ox, int &oy, int &ow, int &oh) {
    const auto &ge = cf->glyphs[gid];
    int32_t fh = cf->font.ascender - cf->font.descender;
    fixed_t scale = (fixed_t)(((int64_t)px*FIXED_ONE*FIXED_ONE) / fh);
    fixed_t fx_min = scale_font_units(ge.x_min, scale);
    fixed_t fy_min = scale_font_units(ge.y_min, scale);
    fixed_t fx_max = scale_font_units(ge.x_max, scale);
    fixed_t fy_max = scale_font_units(ge.y_max, scale);
    fixed_t asc = scale_font_units(cf->font.ascender, scale);
    ox = fx_min>>6; oy = (asc-fy_max)>>6;
    ow = ((fx_max-fx_min)>>6)+2; oh = ((fy_max-fy_min)>>6)+2;
    if(ow>256)ow=256; if(oh>256)oh=256;
    
    EdgeBuffer<4096> eb;
    GlyphVM<4096> vm(eb);
    vm.reset(); vm.scale=scale;
    vm.pen.x=-(fx_min&~63); vm.pen.y=-(fy_min&~63);
    vm.xform=Transform::identity();
    vm.glyph_table=cf->glyph_bc; vm.glyph_count=cf->num_compiled;
    vm.execute(ge.bytecode);
    
    // BUG: sort with winding negation on swap
    for(size_t i=0;i<eb.count;i++){
        if(eb.items[i].y0>eb.items[i].y1){
            fixed_t t;
            t=eb.items[i].x0;eb.items[i].x0=eb.items[i].x1;eb.items[i].x1=t;
            t=eb.items[i].y0;eb.items[i].y0=eb.items[i].y1;eb.items[i].y1=t;
            eb.items[i].winding=-eb.items[i].winding;  // BUG
        }
    }
    for(size_t i=1;i<eb.count;i++){
        Edge k=eb.items[i]; size_t j=i;
        while(j>0&&eb.items[j-1].y0>k.y0){eb.items[j]=eb.items[j-1];j--;}
        eb.items[j]=k;
    }
    
    m.pixels=buf; m.width=ow; m.height=oh; m.stride=ow; m.clear();
    rasterize<4096,4096>(eb, ow, oh, aa, m);
    for(int y=0;y<oh/2;y++){
        uint8_t*a=m.pixels+y*m.stride, *b=m.pixels+(oh-1-y)*m.stride;
        for(int x=0;x<ow;x++){uint8_t t=a[x];a[x]=b[x];b[x]=t;}
    }
}

int main() {
    const char *outdir = "/home/manuel/code/wesen/go-go-golems/go-go-parc/Projects/2026/05/29/images-ttf-rasterizer";
    int px=64, aa=8, us=8;
    size_t fl; uint8_t *fd = read_file("/usr/share/fonts/fonts-go/Go-Regular.ttf", fl);
    CF *cf = new CF(); cf->font.parse(fd,fl); cf->compile_all();
    uint8_t mb[256*256]; CoverageMask m{mb,256};
    char path[512]; int ox,oy,ow,oh;
    
    // Bug 1: wrong scale (O and I too large)
    memset(mb,0,sizeof(mb)); render_bug_scale(cf,50,px,aa,mb,m,ox,oy,ow,oh);
    snprintf(path,sizeof(path),"%s/bug1-scale-O.png",outdir);
    write_cov(path,mb,ow,oh,ow,us); printf("bug1 O: %dx%d\n",ow,oh);
    
    memset(mb,0,sizeof(mb)); render_bug_scale(cf,44,px,aa,mb,m,ox,oy,ow,oh);
    snprintf(path,sizeof(path),"%s/bug1-scale-I.png",outdir);
    write_cov(path,mb,ow,oh,ow,us); printf("bug1 I: %dx%d\n",ow,oh);
    
    // Bug 2: winding negation (holes filled in O, B, 0)
    memset(mb,0,sizeof(mb)); render_bug_winding(cf,50,px,aa,mb,m,ox,oy,ow,oh);
    snprintf(path,sizeof(path),"%s/bug2-winding-O.png",outdir);
    write_cov(path,mb,ow,oh,ow,us); printf("bug2 O: %dx%d\n",ow,oh);
    
    memset(mb,0,sizeof(mb)); render_bug_winding(cf,37,px,aa,mb,m,ox,oy,ow,oh);
    snprintf(path,sizeof(path),"%s/bug2-winding-B.png",outdir);
    write_cov(path,mb,ow,oh,ow,us); printf("bug2 B: %dx%d\n",ow,oh);
    
    memset(mb,0,sizeof(mb)); render_bug_winding(cf,19,px,aa,mb,m,ox,oy,ow,oh);
    snprintf(path,sizeof(path),"%s/bug2-winding-zero.png",outdir);
    write_cov(path,mb,ow,oh,ow,us); printf("bug2 0: %dx%d\n",ow,oh);
    
    delete cf; free(fd);
    return 0;
}

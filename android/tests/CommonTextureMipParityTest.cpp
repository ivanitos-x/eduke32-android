// Host-only harness. TextureMipParityTest.py supplies the real renderer functions.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstddef>
#include <vector>
#include <cstring>
#ifdef __ANDROID__
#include "android_texture_mip.h"
#endif

using std::min;
using std::max;
using bssize_t = ptrdiff_t;
using GLint = int;
struct vec2_t { int x, y; };
struct coltype { uint8_t r,g,b,a; };
enum { DAMETH_MASKPROPS=1, DAMETH_CLAMPED=2, DAMETH_NOFIX=4, DAMETH_HI=8,
       DAMETH_NODOWNSIZE=16, DAMETH_ARTIMMUNITY=32, DAMETH_NOTEXCOMPRESS=64,
       DAMETH_UPLOADTEXTURE_MASK=124, GL_NEAREST=1, GL_LINEAR=2, GL_RGBA8=3,
       GL_COMPRESSED_RGBA, GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, GL_TEXTURE_MAX_LEVEL };
#define EDUKE32_UNREACHABLE_SECTION(x) std::abort()
static int gltexmaxsize=12, gltexmiplevel, glusetexcompr, glusetexcache, gltexfiltermode, r_downsize=1;
static struct { int min; } glfiltermodes[]={{GL_LINEAR},{99}};
static struct { int maxTextureSize, texcompr; } glinfo{4096,1};
static FILE *trace;
static void glTexParameteri(int, int param, int value) { std::fprintf(trace,"p%d,%d;",param,value); }
static void Polymost_SendTexToDriver(int, vec2_t size, int, coltype *pic, int fmt, int level)
{
    std::fprintf(trace,"m%d,%d,%d,%d;",level,size.x,size.y,fmt);
    std::fwrite(pic, sizeof(coltype), size.x*size.y, trace);
}
#include "renderer.inc"
int main(int argc,char **argv)
{
    if (argc!=2 || !(trace=std::fopen(argv[1],"wb"))) return 1;
    int cases=0;
    for (int w:{1,2,3,4,5,8,17,32})
    for (int h:{1,2,3,4,7,16,31})
    for (int mode:{0,1,2,3,4,5})
    for (int mask=0;mask<16;++mask)
    {
        std::vector<coltype> buf(w*h+2,{13,17,19,23});
        auto *pic=buf.data()+1;
        for (int i=0;i<w*h;++i)
        {
            int bit=(i%w)%2+2*((i/w)%2);
            pic[i]={uint8_t(i*11+mask),uint8_t(255-i*3),uint8_t(i*73+19),
                    uint8_t((mask>>bit&1) ? (mode==0 ? 255 : 1+(i*67)%255) : 0)};
        }
        gltexmiplevel=mode==3 && w>1 && h>1;
        glusetexcompr=mode%3;
        glusetexcache=mode==4;
        gltexfiltermode=mode<4;
        int flags[]={0,1,3,9,5,1};
        uploadtexture(1,{w,h},0,pic,{max(1,w-1),max(1,h-1)},flags[mode]);
        coltype guard{13,17,19,23};
        if (std::memcmp(&buf.front(),&guard,4)||std::memcmp(&buf.back(),&guard,4)) return 2;
        std::fwrite(pic,4,w*h,trace);
        ++cases;
    }
    if (std::ferror(trace) || std::fclose(trace)) return 3;
    std::printf("PASS %d uploads\n",cases);
}

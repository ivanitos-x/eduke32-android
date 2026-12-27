// The runner injects the original Build math, flags and both entry points.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "libdivide_config.h"
#include "android_sprite_layout.h"
static int32_t xdim,ydim,xdimen,xdimenscale,yxaspect,xyaspect,rotatesprite_y_offset,rotatesprite_yxaspect;
#define FORCE_INLINE inline
#define CONSTEXPR constexpr
#include "legacy.inc"
namespace candidate {
#include "candidate.inc"
}

struct Output { int32_t x,y,z,yx,xy; };
static int cases;
static void test(int32_t x, int32_t y, int32_t z, int flags, int cx, int cy)
{
    Output a{x,y,z,-1,-2}, b=a;
    dorotspr_handle_bit2(&a.x,&a.y,&a.z,flags,cx,cy,&a.yx,&a.xy);
    candidate::dorotspr_handle_bit2(&b.x,&b.y,&b.z,flags,cx,cy,&b.yx,&b.xy);
    if(a.x!=b.x || a.y!=b.y || a.z!=b.z || a.yx!=b.yx || a.xy!=b.xy)
    {
        std::fprintf(stderr,"Error: mismatch %d %dx%d flags=%x\n",cases,xdim,ydim,flags);
        std::abort();
    }
    ++cases;
}
int main()
{
    for(int i=1;i<DIVTABLESIZE;i++) divtable64[i]=libdivide::libdivide_s64_gen(i);
    int const dims[][2]={{1,1},{4,3},{319,240},{320,240},{321,240},{320,200},{853,479},
                         {1080,2408},{2408,1080},{1920,1080},{8192,4320}};
    std::mt19937 rng(245);
    for(auto &dim:dims)
    for(int state=0;state<64;++state)
    for(int rep=0;rep<256;++rep)
    {
        xdim=dim[0]; ydim=dim[1];
        xdimen=rep%2 ? xdim : 1+int(rng()%xdim);
        xdimenscale=int(rng()%1500000);
        yxaspect=int(rng()%180000)+1;
        xyaspect=int(rng()%180000)+1;
        rotatesprite_y_offset=int(rng()%700000)-350000;
        int const aspects[]={1,65535,65536,65537,16384,131072,-65536};
        rotatesprite_yxaspect=aspects[rep%7];
        int const flags=(state&1?RS_AUTO:0)|(state&2?RS_NOCLIP:0)|(state&4?RS_STRETCH:0)|
            (state&8?RS_CENTERORIGIN:0)|((state>>4)*RS_ALIGN_L)|(rep%2?RS_YFLIP|RS_TRANS1:0);
        int const x=rep==0?160<<16:int(rng()%63000001)-31000000;
        int const y=rep==0?100<<16:int(rng()%63000001)-31000000;
        test(x,y,int32_t(rng()),flags,int(rng()%(2*xdim)),int(rng()%(2*ydim)));
    }
    // No scaling leaves even extreme coordinates untouched.
    test(INT32_MIN,INT32_MAX,INT32_MIN,0,0,0);
    // No defined legacy division with these values. Reject without changing output.
    AndroidSpriteView v{320,200,320,65536,65536,65536,0,0};
    Output o{11,12,13,14,15};
    for(int i=0;i<4;i++)
    {
        if(i==1){ v.spriteAspect=65536; v.height=0; }
        if(i==2){ v.height=200; v.width=0; }
        AndroidSprite_layout(i==3?nullptr:&v,&o.x,&o.y,&o.z,RS_AUTO,0,0,&o.yx,&o.xy);
        assert(o.x==11 && o.y==12 && o.z==13 && o.yx==14 && o.xy==15);
    }
    std::printf("PASS %d sprite layout cases, all five outputs and invalid geometry guards\n",cases);
}

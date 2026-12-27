// Synthetic KPLIB JPEG arithmetic, not real game assets.
#include "compat.h"
#include "android_kplib_jpeg.h"
#include <cstdio>
#include <cstdlib>
#include <cassert>
#include <vector>
#include <array>
namespace loguru { [[noreturn]] void log_and_abort(int,const char*,const char*,unsigned,const char*,...) { std::abort(); } }
static inline int32_t mulshr32(int32_t a,int32_t b) { return (int32_t)((((int64_t)a)*((int64_t)b))>>32); }
#ifdef KPLIB_BASELINE
#include "baseline_jpeg_math.inc"
#else
#include "android_kplib_jpeg_client.inc"
#endif
int main(int argc,char **argv){
    assert(argc==2);FILE*f=fopen(argv[1],"wb");assert(f);unsigned count=0;
    for(int mode=0;mode<6;mode++)for(int flags=0;flags<256;flags++){
        std::array<int32_t,66> coeff{};
        coeff[0]=coeff[65]=0x7e123456;
        for(int k=0;k<64;k++){
            int z=0;if(mode==1&&k==0)z=4096;
            if(mode==2&&k==7)z=-8192;
            if(mode==3)z=((k*1153+flags*17)%32767)-16383;
            if(mode==4&&k/8==k%8)z=(k&1)?-32768:16384;
            if(mode==5)z=(k&1)?-16384:32768;coeff[k+1]=z;
        }
        invdct8x8(coeff.data()+1,uint8_t(flags));
        assert(coeff[0]==0x7e123456&&coeff[65]==0x7e123456);fwrite(coeff.data(),4,coeff.size(),f);count++;
    }
    fclose(f);printf("%u JPEG IDCT cases\n",count);
}

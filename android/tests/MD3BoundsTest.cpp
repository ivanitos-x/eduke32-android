// Compare this harness against the unchanged upstream md3postload_common
// via -DMD3_REFERENCE and the generated legacy.inc from the baseline.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <random>
struct vec3f_t {float x,y,z;};
struct md3xyzn_t {int16_t x,y,z; uint8_t nlat,nlng;};
struct md3frame_t {vec3f_t min,max,cen;float r;char name[16];};
struct md3surf_t {int numverts;md3xyzn_t *xyzn;};
struct md3model_t {struct {int numframes,numsurfs;md3frame_t *frames;md3surf_t *surfs;}head;};
#ifdef MD3_REFERENCE
#define Bmemset memset
#define Bsqrtf sqrtf
#include "legacy.inc"
#else
#include "android_md3_bounds_adapter.inc"
#endif

int main(int argc,char **argv)
{
    if (argc != 2) return 1;
    auto *out = fopen(argv[1],"wb"); if (!out) return 2;
    std::mt19937 rng(0x147ad3u);
    for (int k=0;k<2048;++k)
    {
        int ns=k<4 ? k : rng()%7, nf=k==0?0:1+rng()%5;
        std::vector<md3frame_t> frames(nf); std::vector<md3surf_t> surfs(ns);
        std::vector<std::vector<md3xyzn_t>> data(ns);
        for (auto &f:frames) memset(&f,0x39,sizeof(f));
        for (int s=0;s<ns;++s)
        {
            int n=rng()%31; if (!(k%8) && s==0) n=0; if (k==2) n=s;
            data[s].resize(n*nf+1); // valid zero-length span for reference code
            for (auto &v:data[s])
            {
                v={(int16_t)rng(),(int16_t)rng(),(int16_t)rng(),(uint8_t)rng(),(uint8_t)rng()};
                if (k==2) v={17,24,36,2,9};
                if (k==3) v={-32768,32767,0,14,99};
            }
            surfs[s]={n,data[s].data()};
        }
        md3model_t m={{nf,ns,frames.data(),surfs.data()}};
        md3postload_common(&m);
        if (k==2 && (frames[0].min.x!=0 || frames[0].max.x!=17 || frames[0].cen.z!=18)) return 3;
        for (auto &f:frames) {
            for(char c:f.name) if(c!=0x39)return 4;
            if(fwrite(&f,sizeof(f),1,out)!=1)return 5;
        }
    }
    return fclose(out)!=0;
}

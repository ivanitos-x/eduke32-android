// Synthetic fixed-point contours. The runner injects the actual
// desktop and Android clippoly entry points and Build's tabledivide64.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <random>
#include "libdivide_config.h"
#include "android_map_clip.h"

#define EDUKE32_PREDICT_FALSE(x) (x)
#define klabs(x) std::abs(x)
constexpr int MAXWALLSB=8192, DIVTABLESIZE=16384;
static libdivide::libdivide_s64_t divtable64[DIVTABLESIZE];
static int64_t lastd_s64;
static struct Point { int x,y; } windowxy1, windowxy2;

struct Storage
{
    int32_t x[MAXWALLSB], y[MAXWALLSB], next[MAXWALLSB];
    int32_t u[MAXWALLSB], v[MAXWALLSB], tmp[MAXWALLSB];
    int16_t splits[MAXWALLSB];
};
static Storage input, expected, actual;
static auto &rx1=expected.x, &ry1=expected.y, &xb1=expected.next;
static auto &rx2=expected.u, &ry2=expected.v, &xb2=expected.tmp;
static auto &bunchp2=expected.splits;
#include "baseline.inc"
namespace candidate {
static auto &rx1=actual.x, &ry1=actual.y, &xb1=actual.next;
static auto &rx2=actual.u, &ry2=actual.v, &xb2=actual.tmp;
static auto &bunchp2=actual.splits;
#include "android.inc"
}

static int cases, accepted;
static void compare(int n,int flags)
{
    // Compare touched and untouched scratch, linkage and discarded contours.
    expected=actual=input;
    int a=clippoly(n,flags), b=candidate::clippoly(n,flags);
    if (a!=b || std::memcmp(&expected,&actual,sizeof(Storage)))
    {
        std::fprintf(stderr,"Error: case %d n=%d mask=%d expected=%d actual=%d\n",cases,n,flags,a,b);
        std::abort();
    }
    ++cases;
    accepted+=a>0;
}

int main()
{
    for(int i=1;i<DIVTABLESIZE;i++) divtable64[i]=libdivide::libdivide_s64_gen(i);
    std::memset(&input,0x55,sizeof(input));
    std::mt19937 rng(245);
    for(int run=0;run<1024;++run)
    {
        windowxy1={run%17,run%9};
        windowxy2={windowxy1.x+run%311,windowxy1.y+run%157};
        int n=0;
        for(int loop=0;loop<=run%4;++loop)
        {
            int const first=n, count=3+int(rng()%18);
            for(int j=0;j<count;++j,++n)
            {
                input.x[n]=int(rng()%3000000)-1000000;
                input.y[n]=int(rng()%2000000)-700000;
                if(run%3==0) input.x[n]=((j%2?windowxy1.x:windowxy2.x+1)<<12)+j%3-1;
                if(run%5==0) input.y[n]=((j%2?windowxy1.y:windowxy2.y+1)<<12)+j%3-1;
                if(run%17==0 && j) input.x[n]=input.x[n-1],input.y[n]=input.y[n-1];
                input.next[n]=j==count-1?first:n+1;
            }
        }
        for(int f=0;f<16;++f) compare(n,0xf0|f);
    }
    windowxy1={0,0};windowxy2={2407,1079};
    for(int i=0;i<MAXWALLSB;i++)
    {
        input.x[i]=1+i; input.y[i]=1+(i%3);
        input.next[i]=(i+1)%MAXWALLSB;
    }
    compare(MAXWALLSB,15);
    input.next[1]=0;
    compare(2,15);
    input.next[0]=0;
    compare(1,15);
    // Bad links/capacity have no safe original result. Require bounded rejection.
    AndroidMapClip clip{{actual.x,actual.y,actual.next},{actual.u,actual.v,actual.tmp},actual.splits,4,0,0,10,10};
    assert(!AndroidMap_clipPolygon(nullptr,4,15));
    assert(!AndroidMap_clipPolygon(&clip,0,15));
    assert(!AndroidMap_clipPolygon(&clip,5,15));
    actual=input;
    actual.next[0]=4;
    assert(!AndroidMap_clipPolygon(&clip,4,15));
    actual.next[0]=1;actual.next[1]=2;actual.next[2]=1;
    assert(!AndroidMap_clipPolygon(&clip,4,15));
    for(int i=0;i<4;++i)actual.next[i]=(i+1)%4;
    actual.x[0]=-1; // removing one point adds two intersections, needs five slots
    assert(!AndroidMap_clipPolygon(&clip,4,15));
    assert(actual.u[4]==input.u[4]&&actual.v[4]==input.v[4]&&actual.tmp[4]==input.tmp[4]);
    std::printf("PASS %d map clip cases (%d nonempty), malformed inputs and capacity guards\n",cases,accepted);
}

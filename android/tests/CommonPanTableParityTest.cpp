#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "android_mv_pan.h"
struct Pan {uint8_t left,right;};
#define MV_NUMPANPOSITIONS 128
#define MV_MAXPANPOSITION 127
#define MV_MAXVOLUME 127
static Pan MV_PanTable[128][128];
#include "old-pan.inc"
struct Guarded {uint64_t first; Pan table[128][128]; uint64_t last;};
int main(){
    constexpr uint64_t a=0x123456789abcdeULL,b=0xfedcba9876543210ULL;
    Guarded x{},y{};
    x.first=y.first=a;x.last=y.last=b;
    for(unsigned seed: {0u,0x55u,0xaau,0xffu}){
        std::memset(MV_PanTable,seed,sizeof(MV_PanTable));
        std::memset(x.table,seed,sizeof(x.table));
        std::memset(y.table,seed^255u,sizeof(y.table));
        MV_CalcPanTable();
        AndroidMvBuildPanTableChecked(x.table);
        assert(std::memcmp(x.table,MV_PanTable,sizeof(x.table))==0);
        assert(x.first==a && x.last==b && y.first==a && y.last==b);
        auto old=y.table[0][0];
        assert(old.left==(seed^255u) && old.right==(seed^255u));
        AndroidMvBuildPanTableChecked(y.table);
        assert(std::memcmp(y.table,MV_PanTable,sizeof(y.table))==0);
        assert(y.first==a && y.last==b);
    }
    std::printf("PASS 262144 compared bytes, independent tables and canaries\n");
}

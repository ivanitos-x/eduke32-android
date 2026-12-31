#include "clipmap_rebase.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <random>
#include <type_traits>

struct Sector { int16_t wallptr, wallnum; int32_t ceilingz, floorz; };
struct Wall { int32_t x, y; int16_t point2, nextwall, nextsector, picnum; };
struct Sprite { int32_t x,y,z; int16_t sectnum, statnum; };
struct Records {
    std::array<Sector,32> sectors;
    std::array<Wall,32> walls;
    std::array<Sprite,32> sprites;
};
static_assert(std::is_trivially_copyable<Records>::value);

static void original(Sector *loadsector, Wall *loadwall, Sprite *loadsprite,
                     int ournumsectors, int ournumwalls, int ournumsprites,
                     int numsectors, int numwalls, int Numsprites)
{
    int i;
    for (i=ournumsectors; i<ournumsectors+numsectors; i++)
        loadsector[i].wallptr += ournumwalls;
    for (i=ournumwalls; i<ournumwalls+numwalls; i++)
    {
        if (loadwall[i].point2>=0)
            loadwall[i].point2 += ournumwalls;
        if (loadwall[i].nextwall>=0)
        {
            loadwall[i].nextwall += ournumwalls;
            loadwall[i].nextsector += ournumsectors;
        }
    }
    for (i=ournumsprites; i<ournumsprites+Numsprites; i++)
        if (loadsprite[i].sectnum>=0)
            loadsprite[i].sectnum += ournumsectors;
}

int main()
{
    std::mt19937 rng(324);
    unsigned checks = 0;
    constexpr int16_t edges[] = { INT16_MIN,-2,-1,0,1,4095,8191,16383,32766,INT16_MAX };
    auto value = [&](unsigned i) { return (i&1) ? edges[rng()%10] : int16_t(rng()); };
    // Use full-sized old offset spans for safe reference indexing.
    static std::array<Sector,4096+32> s;
    static std::array<Wall,16384+32> w;
    static std::array<Sprite,16384+32> p;
    for (unsigned iteration=0; iteration<100000; ++iteration)
    {
        int const sb = iteration%3==0 ? 4095 : int(rng()%4096);
        int const wb = iteration%3==0 ? 16383 : int(rng()%16384);
        int const pb = iteration%3==0 ? 16383 : int(rng()%16384);
        int const ns=rng()%31, nw=rng()%31, np=rng()%31;
        Records before{}, after{};
        for (unsigned i=0;i<32;++i) {
            before.sectors[i]={value(i),value(i+1),int32_t(rng()),int32_t(rng())};
            before.walls[i]={int32_t(rng()),int32_t(rng()),value(i),value(i+1),value(i+2),value(i+3)};
            before.sprites[i]={int32_t(rng()),int32_t(rng()),int32_t(rng()),value(i),value(i+1)};
        }
        after=before;
        std::memcpy(s.data()+sb,before.sectors.data(),sizeof(before.sectors));
        std::memcpy(w.data()+wb,before.walls.data(),sizeof(before.walls));
        std::memcpy(p.data()+pb,before.sprites.data(),sizeof(before.sprites));
        Sector const sbefore = sb ? s[sb-1] : Sector{};
        Wall const wbefore = wb ? w[wb-1] : Wall{};
        Sprite const pbefore = pb ? p[pb-1] : Sprite{};
        original(s.data(),w.data(),p.data(),sb,wb,pb,ns,nw,np);
        ClipMapRebase::appended(after.sectors.data(),ns,after.walls.data(),nw,after.sprites.data(),np,{sb,wb});
        assert(std::memcmp(s.data()+sb,after.sectors.data(),sizeof(after.sectors))==0);
        assert(std::memcmp(w.data()+wb,after.walls.data(),sizeof(after.walls))==0);
        assert(std::memcmp(p.data()+pb,after.sprites.data(),sizeof(after.sprites))==0);
        if(sb) assert(std::memcmp(&s[sb-1],&sbefore,sizeof(sbefore))==0);
        if(wb) assert(std::memcmp(&w[wb-1],&wbefore,sizeof(wbefore))==0);
        if(pb) assert(std::memcmp(&p[pb-1],&pbefore,sizeof(pbefore))==0);
        ++checks;
    }
    // Empty append can use the end of a buffer without dereferencing it.
    ClipMapRebase::appended(s.data()+s.size(),0,w.data()+w.size(),0,p.data()+p.size(),0,{4096,16384});
    printf("PASS %u clipmap append byte comparisons and empty span\n",checks);
}

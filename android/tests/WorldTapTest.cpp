#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>

struct vec3_t { int x,y,z; };
struct hitdata_t { int x,y,z,sect,wall,sprite; };
struct Sprite { int x,y,sectnum,statnum,cstat,xrepeat,yrepeat; };
constexpr int MAXSPRITES=4, MAXSTATUS=16, CLIPMASK1=0x01000040;
Sprite sprite[MAXSPRITES] = {{0,0,0,0,256,1,1}, {100,0,0,0,0,1,1},
                           {40,0,0,0,32768,1,1}, {800,0,0,0,0,1,1}};
int sintable[2048], xdim=640, ydim=400, viewingrange=65536, yxaspect=65536;
vec3_t windowxy1{}, windowxy2{639,399};
int klabs(int x) { return std::abs(x); }
int ksqrt(int x) { return int(std::sqrt(x)); }
float u=.5f,v=.5f;
bool visible=true;
bool AndroidTakeWorldTap(float *x,float *y) { *x=u; *y=v; return true; }
bool cansee(int,int,int,int,int,int,int,int) { return visible; }
hitdata_t nextHit{100,0,0,0,-1,1};
vec3_t ray;
void hitscan(vec3_t*,int,int x,int y,int z,hitdata_t *out,int mask)
{
    assert(mask == (CLIPMASK1|1));
    assert(!sprite[0].cstat && sprite[1].cstat==256 && sprite[2].cstat==32768 && !sprite[3].cstat);
    ray = {x,y,z};
    *out=nextHit;
}
#include "android_nblood_use.h"

int main()
{
    sintable[512]=16384;
    AndroidWorldTap tap;
    auto take = [&](int angle=0) {
        bool ok=tap.take(0,vec3_t{},angle,100,512,[](int){return true;});
        assert(sprite[0].cstat==256 && sprite[1].cstat==0 && sprite[2].cstat==32768);
        return ok;
    };
    assert(take() && tap.distance==100 && ray.x==16384 && !ray.y && !ray.z);
    assert(take(512) && !ray.x && ray.y==16384);
    u=.75f; v=.25f;
    assert(take() && ray.y==8192 && ray.z<0);
    visible=false;
    assert(!take());
    visible=true;
    nextHit={512,0,0,0,-1,1};
    assert(!take());
    nextHit={400,400,0,0,-1,1};
    assert(!take());
    nextHit={50,0,0,0,1,-1};
    assert(take() && tap.hit.wall==1 && tap.hit.sprite<0);
    // Current sector lifts: a scene tap can hit another sector, or miss range;
    // it still activates only the player current sector if Push is set.
    AndroidPrepareBloodTap(tap);
    assert(!AndroidTappedBloodCurrentSector(tap,0));
    nextHit={900,0,0,0,2,-1};
    assert(!take() && AndroidTappedBloodCurrentSector(tap,0));
    assert(AndroidTappedBloodCurrentSector(tap,1));
    assert(tap.useCurrentSector(false,true));
    assert(!tap.useCurrentSector(true,true));
    assert(!tap.useCurrentSector(false,false));
    assert(!AndroidTappedBloodCurrentSector(tap,-1));
    tap.hit.sprite=1;
    assert(!AndroidTappedBloodCurrentSector(tap,0));
    assert(kAndroidBloodUseReach==1280);
    windowxy1.y=120;
    AndroidPrepareBloodTap(tap);
    assert(!take() && !AndroidTappedBloodCurrentSector(tap,0));
}

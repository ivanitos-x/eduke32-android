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
#ifdef __ANDROID__
constexpr int REND_POLYMOST=3, REND_POLYMER=4;
int renderer=0, androidViewSprite=-1, r_yshearing=0;
float androidRayPitch=0, androidRayRoll=0, androidRayWidth=1.5f, androidRayHeight=.75f;
int videoGetRenderMode(){return renderer;}
#endif
bool scene=false, occluded=false;
bool AndroidTakeWorldTap(float *x,float *y) { *x=u; *y=v; return true; }
bool cansee(int,int,int,int,int,int,int,int) { return visible; }
hitdata_t nextHit{100,0,0,0,-1,1};
vec3_t ray;
void hitscan(vec3_t*,int,int x,int y,int z,hitdata_t *out,int mask)
{
    assert(mask == (CLIPMASK1|1));
    assert(!sprite[0].cstat && sprite[1].cstat==256 && sprite[2].cstat==32768 && !sprite[3].cstat);
    ray = {x,y,z};
    if (scene)
    {
        // A tagged sprite at (100,75), with a solid wall optionally in front.
        int const lateral = 100*y/x;
        if (occluded) *out={50,lateral/2,0,0,1,-1};
        else if (std::abs(lateral-75)<3) *out={100,75,0,0,-1,1};
        else *out={800,0,0,0,2,-1};
        return;
    }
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
#ifdef __ANDROID__
    renderer=REND_POLYMER;
    scene=true;
    sprite[1].y=75;
    v=.5f; u=.5f;
    assert(!take()); // ordinary crosshair misses
    u=.75f;
    assert(take() && tap.hit.sprite==1 && tap.distance==125 && androidViewSprite==0);
    occluded=true;
    assert(take() && tap.hit.wall==1 && tap.hit.sprite==-1);
    occluded=false;
    visible=false;
    assert(!take());
    visible=true;
    scene=false;
    renderer=REND_POLYMOST;
    nextHit={100,75,0,0,-1,1};
    assert(take() && ray.y==8192 && !ray.z);
    renderer=REND_POLYMER;
    r_yshearing=1;
    androidRayPitch=-.25f;
    assert(take() && ray.z<0 && ray.x==16384);
    r_yshearing=0;
    assert(take() && ray.z<0 && ray.x<16384);
    renderer=0;
    v=.25f;
#endif
    windowxy1.y=120;
    AndroidPrepareBloodTap(tap);
    assert(!take() && !AndroidTappedBloodCurrentSector(tap,0));
    return 0;
}

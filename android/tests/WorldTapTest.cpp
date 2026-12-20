#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>

struct vec3_t { int x,y,z; };
struct hitdata_t { int x,y,z,sect,wall,sprite; };
struct Sprite { int x,y,sectnum,statnum,cstat,xrepeat,yrepeat; };
constexpr int MAXSPRITES=8, MAXSTATUS=16, CLIPMASK1=0x01000040;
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
bool scene=false, occluded=false, toleranceScene=false, adjacentSwitch=false;
int toleranceLeft=1, toleranceRight=32768;
bool panel=false;
int panelOffset=0;
bool AndroidTakeWorldTap(float *x,float *y,float *capX,float *capY)
{ *x=u; *y=v; *capX=12.f/xdim; *capY=12.f/ydim; return true; }
bool cansee(int,int,int,int,int,int,int,int) { return visible; }
hitdata_t nextHit{100,0,0,0,-1,1};
vec3_t ray;
void hitscan(vec3_t*,int,int x,int y,int z,hitdata_t *out,int mask)
{
    assert(mask == (CLIPMASK1|1));
    if (panel)
    {
        *out={100,0,0,0,1,-1};
        if (occluded) return;
        // Four one-sided wall sprites. The finger is in the seam between
        // the middle pair. A one-pixel offset favors one side.
        float const px=y*320.f/x+panelOffset;
        for (int i=4;i<8;++i)
        {
            assert(sprite[i].cstat==0x150);
            if (std::abs(px-(i-5.5f)*24.f)<=9.5f)
                *out={100,0,0,0,-1,i};
        }
        return;
    }
    assert(!sprite[0].cstat && sprite[1].cstat==256 && sprite[2].cstat==32768);
    ray = {x,y,z};
    if (toleranceScene)
    {
        if (occluded) *out={50,0,0,0,1,-1};
        else if (y>=toleranceLeft && y<=toleranceRight) *out={100,0,0,0,-1,1};
        else if (y<0 && adjacentSwitch) *out={100,0,0,0,-1,3};
        else *out={80,0,0,0,-1,-1};
        return;
    }
    assert(!sprite[3].cstat);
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
    toleranceScene=true;
    u=v=.5f;
    sprite[3].x=110;
    int16_t const nearby[]={1,3};
    auto tagged=[](int i){return i==1 || i==3;};
    auto center=[&] { assert(tap.take(0,vec3_t{},0,100,512,tagged) && tap.hit.sprite<0); };
    auto tolerant=[&] { return tap.tryNearbySprite(0,vec3_t{},0,100,512,nearby,2,tagged); };
    center();
    assert(tolerant() && tap.hit.sprite==1);
    center();
    occluded=true;
    assert(!tolerant() && tap.hit.sprite<0);
    occluded=false;
    adjacentSwitch=true;
    center();
    assert(!tolerant() && tap.hit.sprite<0);
    adjacentSwitch=false;
    toleranceLeft=620; // Beyond 12 view pixels at the fixture density.
    center();
    assert(!tolerant());
    toleranceLeft=140;
    toleranceRight=160; // Within the cap but too narrow to double this far.
    center();
    assert(!tolerant());
    toleranceScene=false;
    panel=true;
    int16_t const switches[]={4,5,6,7};
    for (int i : switches) sprite[i]={100,0,0,0,0x50,1,1};
    auto isSwitch=[](int i){return i>=4;};
    auto panelTap=[&](int offset){
        panelOffset=offset;
        assert(tap.take(0,vec3_t{},0,100,512,isSwitch));
        tap.tryNearbySprite(0,vec3_t{},0,100,512,switches,4,isSwitch);
        for (int i : switches) assert(sprite[i].cstat==0x50);
        return tap.hit.sprite;
    };
    assert(panelTap(0)==-1);
    assert(panelTap(1)==6 && panelTap(-1)==5);
    for (int i : switches) assert(panelTap((i-5)*24-12)==i);
    occluded=true;
    assert(panelTap(1)==-1);
    occluded=false;
    panel=false;
    for (int i : switches) sprite[i]={};
    sprite[3].x=800;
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

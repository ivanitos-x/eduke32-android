#include "polymer_voxel_pose.h"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

#if defined(TEST_SW) || defined(TEST_NB)
#define __ANDROID__ 1
#if defined(TEST_SW)
#define EDUKE_ANDROID_VOIDSW 1
#else
#define NBLOOD_ANDROID_RENDER 1
#endif
#endif

constexpr int CSTAT_SPRITE_ALIGNMENT=48, CSTAT_SPRITE_ALIGNMENT_FACING=0,
              CSTAT_SPRITE_ALIGNMENT_WALL=16, TSPR_FLAGS_SLAB=16;
struct Vec3 {int32_t x,y,z;};
struct FVec3 {float x,y,z;};
struct Sprite {int32_t x,y,z; int16_t ang; uint8_t xrepeat,yrepeat; int8_t yoffset; unsigned cstat,clipdist; int owner;};
struct Ext {Vec3 mdposition_offset; int16_t mdangoff;};
struct Model {Vec3 siz; FVec3 piv; float scale,bscale;};
struct {unsigned cstat;} sprite[1];
struct Call {int op; std::array<float,4> p;};
static std::vector<Call> calls;
void glTranslatef(float x,float y,float z){calls.push_back({0,{x,y,z,0}});}
void glRotatef(float a,float x,float y,float z){calls.push_back({1,{a,x,y,z}});}
void glScalef(float x,float y,float z){calls.push_back({2,{x,y,z,0}});}
#include "pose-old-helpers.inc"
static void original(Sprite const *tspr, Ext const &ext, Model const *model, bool useLegacy)
{
#if defined(TEST_SW) || defined(TEST_NB)
    bool const legacyPose=useLegacy;
#endif
#include "pose-old-transform.inc"
}
static void extracted(Sprite const *tspr, Ext const &ext, Model const *model, bool useLegacy)
{
#if defined(TEST_SW) || defined(TEST_NB)
    bool const legacyPose=useLegacy;
#endif
#include "pose-new-transform.inc"
}

using Point=std::array<double,3>;
static void applyTransform(Point &p,Call const &c)
{
    constexpr double pi=3.14159265358979323846;
    if(c.op==0){for(unsigned i=0;i<3;++i)p[i]+=c.p[i];}
    else if(c.op==2){for(unsigned i=0;i<3;++i)p[i]*=c.p[i];}
    else if(c.p[1]==1){double a=c.p[0]*pi/180;double y=p[1];p[1]=std::cos(a)*y-std::sin(a)*p[2];p[2]=std::sin(a)*y+std::cos(a)*p[2];}
    else {assert(c.p[2]==1);double a=c.p[0]*pi/180;double x=p[0];p[0]=std::cos(a)*x+std::sin(a)*p[2];p[2]=-std::sin(a)*x+std::cos(a)*p[2];}
}
static void expectPoint(Point p,Sprite const&s,Ext const&e,Model const&m,bool legacy,bool wall)
{
    constexpr double pi=3.14159265358979323846;
#if !defined(TEST_SW) && !defined(TEST_NB)
    legacy=false;
#endif
    double const dx=p[0]-m.piv.x,dy=p[1]-m.piv.y;
    double const angle=(s.ang+e.mdangoff)*pi/1024.0;
    double const b=3*pi/2+(legacy?angle:-angle);
    double const repeat=legacy&&wall?s.xrepeat*5/4:s.xrepeat;
    double const lam=repeat*m.scale*m.bscale/4.0;
    double const f=s.cstat&4?-1:1;
    bool const yf=(s.cstat&8)!=0,center=(s.cstat&128)!=0,slab=(s.clipdist&TSPR_FLAGS_SLAB)!=0;
    double const wz=s.z+e.mdposition_offset.z-s.yoffset*s.yrepeat*4.0*m.bscale*
        (yf&&(s.cstat&CSTAT_SPRITE_ALIGNMENT)!=CSTAT_SPRITE_ALIGNMENT_FACING?-1:1);
    double anchor=m.siz.z/2.0+(center?0:m.piv.z);
    if(center&&!slab)anchor=m.piv.z;
    if(yf)anchor=m.siz.z-anchor;
    Point expected{s.x+e.mdposition_offset.x+lam*(f*dx*std::cos(b)-dy*std::sin(b)),
        s.y+e.mdposition_offset.y+lam*(f*dx*std::sin(b)+dy*std::cos(b)),
        wz+16*(yf?-1:1)*(s.yrepeat*m.scale*m.bscale/4.0)*(p[2]-anchor)};
    for(auto it=calls.rbegin();it!=calls.rend();++it)applyTransform(p,*it);
    Point world{-p[2],p[0],-16*p[1]};
    for(unsigned i=0;i<3;++i)assert(std::abs(world[i]-expected[i])<1e-4*(1+std::abs(expected[i])));
}
int main()
{
    unsigned checks=0;
    for(int a:{0,256,512,1024,1536,2047})
    for(int off:{-301,0,71,2049})
    for(int xr:{1,39})
    for(int yr:{23,51})
    for(int yoff:{-7,5})
    for(float scale:{.75f,1.375f})
    for(float bscale:{.625f,2.f})
    for(unsigned flip:{0u,4u,8u,12u})
    for(unsigned center:{0u,128u})
    for(unsigned slab:{0u,16u})
    for(unsigned align:{0u,16u})
    for(bool wall:{false,true})
    for(bool legacy:{false,true})
    {
        Sprite s{113,-59,-500,int16_t(a),uint8_t(xr),uint8_t(yr),int8_t(yoff),flip|center|align,slab,0};
        Ext e{{17,-29,61},int16_t(off)};
        Model m{{9,14,11},{2.25f,4.5f,5.75f},scale,bscale};
        sprite[0].cstat=wall?16:0;
        calls.clear();original(&s,e,&m,legacy);auto old=calls;
        calls.clear();extracted(&s,e,&m,legacy);
        assert(calls.size()==5&&old.size()==5);
        for(unsigned i=0;i<5;++i){assert(calls[i].op==old[i].op);assert(std::memcmp(calls[i].p.data(),old[i].p.data(),4*sizeof(float))==0);}
        for(auto pt:{Point{7.25,1.25,9},Point{1.25,10.5,.5},Point{.5,2,4}})expectPoint(pt,s,e,m,legacy,wall);
        ++checks;
    }
    std::printf("PASS %u exact 311 five-call GL pose traces + %u independent asymmetric full XYZ points\n",checks,checks*3);
}

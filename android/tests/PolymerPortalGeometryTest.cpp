#include "polymer_portal_geometry.h"
#include <cassert>
#include <cstdio>
#include <random>

using namespace portal_aperture;

static void multiply(float const (&a)[16], float const (&b)[16], float (&out)[16])
{
    for (int col=0;col<4;++col)
        for (int row=0;row<4;++row)
        {
            float value=0.f;
            for (int k=0;k<4;++k) value+=a[4*k+row]*b[4*col+k];
            out[4*col+row]=value;
        }
}

static void identity(float (&m)[16])
{
    for (int i=0;i<16;++i) m[i]=(i%5==0)?1.f:0.f;
}

static void buildView(float (&m)[16], float (&p)[16], float yaw, float pitch,
                      float roll, float aspect, float cameraX, float cameraY,
                      float cameraZ, float yShear, float halfFov)
{
    float r[16],x[16],y[16],s[16],t[16],q[16],tmp[16];
    identity(r);identity(x);identity(y);identity(s);identity(t);
    // In view coordinates engine yaw uses +Y, pitch +X, tilt -Z.
    r[0]=r[5]=std::cos(roll); r[1]=-std::sin(roll); r[4]=std::sin(roll);
    x[5]=x[10]=std::cos(pitch); x[6]=std::sin(pitch); x[9]=-std::sin(pitch);
    y[0]=y[10]=std::cos(yaw); y[2]=-std::sin(yaw); y[8]=std::sin(yaw);
    s[0]=s[5]=s[10]=.001f;
    t[12]=-cameraY; t[13]=cameraZ/16.f; t[14]=cameraX;
    multiply(r,x,q);multiply(q,y,tmp);multiply(tmp,s,q);multiply(q,t,m);
    identity(q);
    constexpr float nearPlane=.01f,farPlane=100.f;
    q[0]=1.f/(std::tan(halfFov)*aspect); q[5]=1.f/std::tan(halfFov);
    q[10]=-(farPlane+nearPlane)/(farPlane-nearPlane);
    q[11]=-1.f; q[14]=-(2.f*farPlane*nearPlane)/(farPlane-nearPlane);q[15]=0.f;
    identity(tmp);tmp[8]=std::sin(roll)*yShear;tmp[9]=std::cos(roll)*yShear;
    multiply(q,tmp,p);
}

static bool same(WorldPoint a,WorldPoint b)
{
    return a.x==b.x && a.y==b.y && a.z==b.z;
}

int main()
{
    std::mt19937 rng(0x310c011);
    auto random = [&](double a,double b){return a+(b-a)*double(rng())/double(rng.max());};
    auto randomInt = [&](int a,int b){return int(random(a,b+1.));};
    std::size_t cases=0,raySamples=0,floatSamples=0,actualVisible=0;
    for(int k=0;k<6000;++k)
    {
        // Asymmetric and crossing sloped-sector heights; each endpoint height
        // is precisely what getzsofslope() supplies to the actual wall code.
        BuildEndpoint a{randomInt(20,5000),randomInt(-4000,3000),
            randomInt(-20000,3000),randomInt(3000,30000),
            randomInt(-20000,6000),randomInt(3000,30000)};
        BuildEndpoint b{a.x+randomInt(-20,20),a.y+randomInt(1,3000),
            randomInt(-20000,3000),randomInt(3000,30000),
            randomInt(-20000,6000),randomInt(3000,30000)};
        WorldPoint q[4];
        reconstructMask(a,b,q);
        // Independent direct reference from the legacy renderer assignments.
        auto vert=[](BuildEndpoint const &v,int z) {
            return WorldPoint{static_cast<float>(v.y),-(static_cast<float>(z)/16.f),
                -static_cast<float>(v.x)};
        };
        WorldPoint const floorA=vert(a,a.currentFloor),floorB=vert(b,b.currentFloor);
        WorldPoint const nextFloorA=vert(a,a.nextFloor),nextFloorB=vert(b,b.nextFloor);
        WorldPoint const ceilA=vert(a,a.currentCeiling),ceilB=vert(b,b.currentCeiling);
        WorldPoint const nextCeilA=vert(a,a.nextCeiling),nextCeilB=vert(b,b.nextCeiling);
        if (floorA.y < nextFloorA.y || floorB.y < nextFloorB.y)
        { assert(same(q[0],nextFloorA));assert(same(q[1],nextFloorB)); }
        else { assert(same(q[0],floorA));assert(same(q[1],floorB)); }
        if (ceilA.y > nextCeilA.y || ceilB.y > nextCeilB.y)
        { assert(same(q[3],nextCeilA));assert(same(q[2],nextCeilB)); }
        else { assert(same(q[3],ceilA));assert(same(q[2],ceilB)); }
        float model[16],projection[16],combined[16];
        float const tilt=float(random(-.7,.7)),shear=k%2?float(random(-.6,.6)):0.f;
        buildView(model,projection,float(random(-1.2,1.2)),k%2?0.f:float(random(-.8,.8)),
                  tilt,float(random(.5,2.4)),float(random(-1000,1000)),
                  float(random(-1500,1500)),float(random(-6000,6000)),shear,
                  float(random(.35,1.1)));
        ViewTransform const view(model,projection);
        Bounds const region=view.aperture(q);
        multiply(projection,model,combined);
        auto compare=[&](WorldPoint v)
        {
            float c[4], vv[4]={v.x,v.y,v.z,1.f};
            auto const clip=view.point(v);
            double const d[4]={clip.x,clip.y,clip.z,clip.w};
            for (int row=0;row<4;++row)
            {
                c[row]=0.f;for(int n=0;n<4;++n) c[row]+=combined[4*n+row]*vv[n];
                assert(std::abs(double(c[row])-d[row])<=clip.error);
            }
            ++floatSamples;
            if(c[3]>0 && c[2]>=-c[3] && c[2]<=c[3])
            {
                double const x=double(c[0])/c[3],y=double(c[1])/c[3];
                if(Bounds::full().contains(x,y))
                {
                    assert(region.contains(x,y));
                    ++actualVisible;
                }
            }
        };
        for (auto v:q) compare(v);
        for (int j=0;j<16;++j)
        {
            float const t=float(random(0.,1.));
            auto lerp=[&](float first,float last){return first+t*(last-first);};
            // Independent geometric opening at an interior interpolation.
            float const bottom=float(upper(lerp(floorA.y,floorB.y),lerp(nextFloorA.y,nextFloorB.y)));
            float const top=float(lower(lerp(ceilA.y,ceilB.y),lerp(nextCeilA.y,nextCeilB.y)));
            if(bottom<=top)
            {
                float const y=lerp(bottom,top);
                assert(y >= lerp(q[0].y,q[1].y)-.002f);
                assert(y <= lerp(q[3].y,q[2].y)+.002f);
                compare({lerp(q[0].x,q[1].x),y,lerp(q[0].z,q[1].z)});
                ++raySamples;
            }
        }
        ++cases;
    }
    // Near clipping (.01 view units => about 10 Build horizontal units).
    float model[16],projection[16];
    buildView(model,projection,0.f,0.f,0.f,1.6f,0.f,0.f,0.f,0.f,.6f);
    ViewTransform const view(model,projection);
    WorldPoint nearQuad[4]={{-10.f,-10.f,-5.f},{10.f,-10.f,-20.f},
                           {10.f,10.f,-20.f},{-10.f,10.f,-5.f}};
    auto b=view.aperture(nearQuad);
    assert(b.left==-1. && b.right==1. && b.bottom==-1. && b.top==1.);
    assert(actualVisible>100);
    std::printf("PASS %zu renderer mask parity cases, %zu physical-opening rays, %zu FP32 transform checks (%zu visible)\n",
                cases,raySamples,floatSamples,actualVisible);
}

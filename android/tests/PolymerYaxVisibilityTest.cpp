#include "polymer_yax_visibility.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>
using namespace polymer_yax_visibility;

static bool legacy(std::vector<Vertex> const &v,float const *frustum)
{
    for(int i=4;i>=0;--i){
        int k=int(v.size())-1;
        for(int j=k;j>=0;--j){
            auto const &p=v[j]; auto const *f=frustum+4*i;
            k-=((f[0]*p.x+f[1]*p.y+f[2]*p.z+f[3])<0.f);
        }
        if(k==-1)return false;
    }
    return true;
}
static bool current(std::vector<Vertex> const &v,float const *frustum)
{
    return currentPlaneVisible(int(v.size()),frustum,[&](int j){return v[j];});
}
static std::vector<Vertex> sectorPlane(std::array<int32_t,4> const &z)
{
    return {fromBuild(0,0,z[0]),fromBuild(0,1,z[1]),fromBuild(1,1,z[2]),fromBuild(1,0,z[3])};
}
int main()
{
    // Synthetic axis-aligned frustum, both vertical bunch directions. The
    // old cached plane is wholly behind a frustum plane; current map Z
    // moves the linked plane into view. A sloped plane may intersect with
    // only a subset of vertices inside. Geometry and tests are read-only.
    float box[20]={1,0,0,2, -1,0,0,2, 0,-1,0,1, 0,1,0,1, 0,0,1,3};
    unsigned staleFalseRejects=0;
    for(int sign:{-1,1}){
        auto stale=sectorPlane({sign*64,sign*64,sign*64,sign*64});
        auto fresh=sectorPlane({sign*4,sign*4,sign*4,sign*4});
        auto slope=sectorPlane({sign*64,sign*64,sign*4,sign*4});
        assert(!legacy(stale,box));assert(legacy(fresh,box));assert(legacy(slope,box));
        assert(current(fresh,box) && current(slope,box));staleFalseRejects+=2;
        assert(!current(stale,box));
        auto tangent=sectorPlane({sign*16,sign*16,sign*16,sign*16});
        assert(current(tangent,box));
    }
    std::mt19937 random(320);
    auto coord=[&](){return int32_t(random()%32769)-16384;};
    unsigned checks=0,culls=0;
    for(int r=0;r<200000;++r){
        int n=3+random()%40;std::vector<Vertex> v;
        // Affine Z field with signed, fractional-ish integer slope per map vertex.
        int base=coord(),a=int(random()%21)-10,b=int(random()%21)-10;
        for(int j=0;j<n;++j){int x=coord(),y=coord();v.push_back(fromBuild(x,y,base+(a*x+b*y)/32));}
        float planes[20];for(auto &f:planes)f=coord()*(1.f/4096.f);
        bool expected=legacy(v,planes),actual=current(v,planes);
        assert(expected==actual);++checks;culls+=!actual;
    }
    // Near-cancellation around each actual floating-point plane boundary:
    // force the offset to a rounded negative sum, plus or minus one ULP.
    // Legacy-visible must never be rejected; near uncertainty may admit more.
    unsigned boundaryChecks=0,ambiguousAccepted=0;
    for(int r=0;r<50000;++r){
        Vertex v=fromBuild(coord(),coord(),coord());
        float planes[20]{};for(int j=0;j<5;++j)planes[j*4+3]=1.f;
        int i=(r%5)*4;
        for(int j=0;j<3;++j)planes[i+j]=coord()*(1.f/4096.f);
        double const sum=double(planes[i])*v.x+double(planes[i+1])*v.y+double(planes[i+2])*v.z;
        planes[i+3]=float(-sum);
        if(r%3)planes[i+3]=std::nextafter(planes[i+3],r%3==1?std::numeric_limits<float>::infinity():-std::numeric_limits<float>::infinity());
        std::vector<Vertex> repeated(4,v);
        bool expected=legacy(repeated,planes),actual=current(repeated,planes);
        assert(!expected || actual);++boundaryChecks;ambiguousAccepted+=actual&&!expected;
        if(!actual)assert(sum+double(planes[i+3])<0.);
    }
    auto bad=sectorPlane({-64,-64,-64,-64});bad[2].x=std::numeric_limits<float>::quiet_NaN();
    assert(current(bad,box));bad[2].x=std::numeric_limits<float>::infinity();assert(current(bad,box));
    float invalid[20];for(int j=0;j<20;++j)invalid[j]=box[j];invalid[9]=std::numeric_limits<float>::infinity();
    assert(current(sectorPlane({-64,-64,-64,-64}),invalid));
    assert(currentPlaneVisible(0,box,[](int){assert(false);return Vertex{};}));
    assert(currentPlaneVisible(4,nullptr,[](int){assert(false);return Vertex{};}));
    printf("PASS %u current-plane parity (%u culls), %u stale-cache false rejects, %u near-cancellation checks (%u accepted conservatively), tangent and nonfinite fail-open\n",checks,culls,staleFalseRejects,boundaryChecks,ambiguousAccepted);
}

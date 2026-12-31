#include <cassert>
#include <climits>
#include <cmath>
#include <cstdio>
#include <vector>
enum { kStatDecoration, kStatFX, kStatExplosion, kStatProjectile, kDecorationTorch=30,kDecorationCandle=32 };
#include "../app/jni/nblood_emission.h"
using Kind=BloodTorchBoundaryKind;
using Wall=BloodTorchBoundary;
struct TestWall { Wall wall; Kind kind; };
static int angle(int x,int y)
{
    assert(x>=-16384&&x<=16384&&y>=-16384&&y<=16384&&(x||y));
    return int(std::lround(std::atan2(double(y),double(x))*1024./3.14159265358979323846))&2047;
}
// Same sign-bit test as NB's active ENGINE_19960925 inside_compat for
// small valid synthetic map coordinates.
static bool inside(std::vector<TestWall> const &walls,int x,int y)
{
    uint32_t parity=0;
    for(auto const &e:walls) {
        auto const &w=e.wall;
        int64_t a=int64_t(w.x1)-x,b=int64_t(w.y1)-y,c=int64_t(w.x2)-x,d=int64_t(w.y2)-y;
        if((b^d)<0)parity^=uint32_t((a^c)>=0?a:(a*d-c*b)^d);
    }
    return (parity>>31)!=0;
}
static int mount(std::vector<TestWall> const &walls,int x,int y)
{
    return bloodTorchMountAngle(x,y,int(walls.size()),[&](int i){return walls[i].wall;},
        [&](int i,int,int){return walls[i].kind;},angle);
}
static BloodTorchSpot spot(std::vector<TestWall> const &walls,int x,int y,int facing,int inward)
{
    return bloodTorchMountedSpot(kDecorationTorch,560,facing,inward,[&](int a,int dist){
        double t=a*3.14159265358979323846/1024.;
        int px=x+int(std::floor(dist*std::cos(t)+1e-7));
        int py=y+int(std::floor(dist*std::sin(t)+1e-7));
        return inside(walls,px,py)&&bloodTorchPointClear(px,py,int(walls.size()),[&](int i){return walls[i].wall;});
    });
}
int main()
{
    // Mirror pair: face angle 0, equal-width strips each adjoins middle
    // corridor via open portal. The old source accepts the east wall at
    // exactly the endpoint; inward placement uses positive clearance.
    std::vector<TestWall> left={{{0,-2048,512,-2048},Kind::OpenPortal},{{512,-2048,512,2048},Kind::OpenPortal},
        {{512,2048,0,2048},Kind::OpenPortal},{{0,2048,0,-2048},Kind::Solid}};
    std::vector<TestWall> right={{{1024,-2048,1536,-2048},Kind::OpenPortal},{{1536,-2048,1536,2048},Kind::Solid},
        {{1536,2048,1024,2048},Kind::OpenPortal},{{1024,2048,1024,-2048},Kind::OpenPortal}};
    assert(mount(left,256,0)==0&&mount(right,1280,0)==1024);
    assert(inside(right,1536,0)); // exact old inside() accepts solid face.
    assert(!bloodTorchPointClear(1536,0,int(right.size()),[&](int i){return right[i].wall;}));
    auto l=spot(left,256,0,0,mount(left,256,0)),rr=spot(right,1280,0,0,mount(right,1280,0));
    assert(l.angle==0&&rr.angle==1024&&l.offset==128&&rr.offset==128&&l.range==5000&&rr.range==5000);
    for(auto &w:right){std::swap(w.wall.x1,w.wall.x2);std::swap(w.wall.y1,w.wall.y2);}
    assert(mount(right,1280,0)==1024); // no dependency on winding.
    // A free-standing emitter and actual portal-mounted emitter keep
    // authored facing if it already reaches a positive-clearance point.
    auto open=left;for(auto &w:open)w.kind=Kind::OpenPortal;
    assert(mount(open,256,0)==-1);
    auto v=spot(open,256,0,512,-1);assert(v.angle==512&&v.offset==256&&v.range==7000);
    assert(mount(left,512,0)==-1);
    // Competing perpendicular solids and unknown sloped/closed opening
    // near the closest candidate force the historical direction policy.
    auto corner=left;corner[0].kind=Kind::Solid;
    assert(mount(corner,256,-1792)==-1);
    auto closed=left;closed[1].kind=Kind::Ambiguous;
    assert(mount(closed,256,0)==-1);
    assert(mount(left,256,2048)==-1); // nearest endpoint cannot define mount.
    // Collinear authored subdivisions are not a competing normal.
    std::vector<TestWall> split=left;split[3].wall={0,2048,0,128};split.push_back({{0,128,0,-2048},Kind::Solid});
    assert(mount(split,256,0)==0);
    // Inward offsets blocked by dynamic geometry keep old fallback order.
    auto fallback=bloodTorchMountedSpot(kDecorationTorch,560,512,1024,[](int a,int d){return a==512&&d==256;});
    assert(fallback.angle==512&&fallback.offset==256&&fallback.range==7000);
    assert(!bloodTorchMountedSpot(kDecorationCandle,570,512,0,[](int,int){return true;}).offset);
    // Full signed coordinate range does not overflow differences/products/
    // normalized angle conversion; no winding/point degeneracy crash.
    auto extreme=bloodTorchBoundaryPoint(INT_MAX,INT_MIN,{INT_MIN,INT_MAX,INT_MAX,INT_MAX});
    assert(std::isfinite(extreme.distance2)&&extreme.distance2>0.);
    assert(bloodTorchCoordinate(double(INT_MAX)+1.)==INT_MAX&&bloodTorchCoordinate(double(INT_MIN)-1.)==INT_MIN);
    std::vector<TestWall> edge={{{INT_MIN,INT_MIN,INT_MAX,INT_MIN},Kind::Solid}};
    assert(mount(edge,0,INT_MIN+256)==512);
    edge[0].wall={INT_MAX,INT_MAX,INT_MAX,INT_MAX};
    assert(mount(edge,INT_MAX-256,INT_MAX)==-1);
    assert(!bloodTorchPointClear(INT_MAX,INT_MAX,1,[&](int i){return edge[i].wall;}));
    puts("PASS mirrored torch mounts, strict boundary, portal/free-standing, corner/closed-height ambiguity, winding, collinear, fallback and extreme coordinates");
    // Optional read-only geometry replay via stdin: no asset contents saved.
    int id,x,y,facing,count;
    while(scanf("%d%d%d%d%d",&id,&x,&y,&facing,&count)==5)
    {
        std::vector<TestWall> walls;
        for(int i=0;i<count;++i){int a,b,c,d,k;assert(scanf("%d%d%d%d%d",&a,&b,&c,&d,&k)==5);walls.push_back({{a,b,c,d},Kind(k)});}
        int const inward=mount(walls,x,y);
        auto s=spot(walls,x,y,facing,inward);
        printf("torch %d inward=%d offset=%d angle=%d range=%d\n",id,inward,s.offset,s.angle,s.range);
    }
}

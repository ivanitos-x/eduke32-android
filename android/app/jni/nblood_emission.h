#pragma once
#include <initializer_list>
#include <cmath>
#include <cstdint>
#include <limits>

// Native Blood art IDs. Fullbright is independent of a world light.
// Ranges are in Build units. Small flames retain their short reach; enclosed
// lanterns illuminate a broader area. Never treat switch/trap art as a lamp.
struct BloodEmission
{
    bool bright;
    int range;
    int color;
    bool atTop;
    // Optional art-relative anchor, used only for verified lantern heads.
    int anchorRow = 0, anchorHeight = 0;
};

static inline int32_t bloodEmissionLightZ(BloodEmission const &emission, int32_t top, int32_t bottom, bool yflip)
{
    if (emission.anchorHeight > 0)
    {
        if (bottom <= top) return top;
        int const row = yflip ? emission.anchorHeight - emission.anchorRow : emission.anchorRow;
        // Widen both subtraction and interpolation, then stay within the extents.
        return int32_t(int64_t(top) + (int64_t(bottom) - top) * row / emission.anchorHeight);
    }
    return emission.atTop ? top : top + (bottom-top)/2;
}

static inline BloodEmission bloodEmission(int stat, int type, int tile, bool enabled)
{
    constexpr int flame = 144 | (64 << 8) | (24 << 16);
    constexpr int lantern = 144 | (120 << 8) | (64 << 16); // Warm enclosed glass.
    if (stat == kStatDecoration)
    {
        if (!enabled) return {};
        if (type == kDecorationTorch) return {true, 640, flame, true};
        if (type == kDecorationCandle) return {true, 320, flame, true};
        if (type != 0) return {};
        switch (tile)
        {
            case 560: case 564: // LAMP03 and TORCH02, untyped original art
            case 580: case 584: // LIGHTER1/2
                return {true, 640, flame, true};
            case 938: return {true, 320, flame, true}; // LIGHT4
            // Let the bright glass retain its native palette/shaft shade. Only add world light.
            case 640: return {false, 1920, lantern, false, 12, 75}; // Pole lantern.
            case 641: return {false, 1920, lantern, false, 118, 128}; // Same lamp head on chain.
            case 601: case 1701: return {true, 0, 0, false}; // skull, vase
            case 2101: case 3566: case 3533: return {true, 768, flame, false};
        }
    }
    if (stat == kStatFX || stat == kStatExplosion || stat == kStatProjectile || stat == kStatDecoration)
    {
        switch (tile)
        {
            case 2083: case 2090: case 2123: case 2130: case 2135:
            case 2175: case 2176: case 2262: case 2263: case 2280: case 2296:
            case 2406: case 2424: case 2427: case 3056: case 3135: case 3511:
            case 3532: case 3539: case 3580: case 984: case 2378: case 3479:
            case 2101: case 3566: case 3533:
                return {true, 0, 0, false};
        }
    }
    return {};
}

// BloodCM E1M1 torch 5690 has visible SE50s 64..255 units away.
// Favor a long unobstructed direction, then the original facing.
struct BloodTorchSpot { int angle, offset, range; };
template<class Visible>
static constexpr BloodTorchSpot bloodTorchSpot(int type, int tile, int facing, Visible visible)
{
    if (type != kDecorationTorch && !(type == 0 && (tile == 560 || tile == 564)))
        return {};
    for (int offset = 256; offset >= 64; offset /= 2)
        for (int delta : {0, 256, -256, 512, -512, 768, -768, 1024})
        {
            int angle = (facing + delta) & 2047;
            if (visible(angle, offset))
                return {angle, offset, offset == 256 ? 7000 : offset == 128 ? 5000 : 4000};
        }
    return {};
}

// A face-aligned flame has no authored cone orientation. When it is mounted
// near an unambiguous real wall, use the normal pointing from that wall into
// the sector rather than its arbitrary billboard angle. Geometry-only:
// callers classify each wall at the actual flame height and still own
// inside/cansee, sprite lifetime and Polymer allocation.
struct BloodTorchBoundary { int32_t x1,y1,x2,y2; };
enum class BloodTorchBoundaryKind { Solid, OpenPortal, Ambiguous };
struct BloodTorchBoundaryPoint
{
    double distance2, projection, x, y, normalX, normalY;
    bool nondegenerate;
};
static inline BloodTorchBoundaryPoint bloodTorchBoundaryPoint(int32_t x,int32_t y,BloodTorchBoundary const &wall)
{
    // Widen before subtraction; even extreme signed map coordinates remain
    // finite. Distances and normal calculations never use signed int products.
    double const dx=double(wall.x2)-wall.x1,dy=double(wall.y2)-wall.y1;
    double const length2=dx*dx+dy*dy;
    double const fx=double(x)-wall.x1,fy=double(y)-wall.y1;
    if(length2==0.)
        return {fx*fx+fy*fy,0.,double(wall.x1),double(wall.y1),0.,0.,false};
    double const t=(fx*dx+fy*dy)/length2;
    double const clipped=t<0.?0.:t>1.?1.:t;
    double const px=wall.x1+clipped*dx,py=wall.y1+clipped*dy;
    double const rx=x-px,ry=y-py;
    // Opposite winding gives the same inward direction (towards the lamp).
    double const sign=(rx*(-dy)+ry*dx)<0.?-1.:1.;
    return {rx*rx+ry*ry,t,px,py,-dy*sign,dx*sign,true};
}
static inline int32_t bloodTorchCoordinate(double value)
{
    constexpr double low=double(std::numeric_limits<int32_t>::min());
    constexpr double high=double(std::numeric_limits<int32_t>::max());
    if(value<=low)return std::numeric_limits<int32_t>::min();
    if(value>=high)return std::numeric_limits<int32_t>::max();
    return int32_t(std::round(value));
}
template<class Boundary>
static inline bool bloodTorchPointClear(int32_t x,int32_t y,int count,Boundary boundary)
{
    for(int i=0;i<count;++i)
        if(bloodTorchBoundaryPoint(x,y,boundary(i)).distance2<1.)
            return false; // interior() accepts some exact wall endpoints.
    return true;
}
template<class Boundary,class Classify,class Angle>
static inline int bloodTorchMountAngle(int32_t x,int32_t y,int count,Boundary boundary,Classify classify,Angle angle)
{
    constexpr double reach2=512.*512.;
    int best=-1;double nearest=reach2+1.;
    BloodTorchBoundaryPoint mount{};
    for(int i=0;i<count;++i)
    {
        auto const p=bloodTorchBoundaryPoint(x,y,boundary(i));
        if(p.distance2>reach2)continue;
        auto const kind=classify(i,bloodTorchCoordinate(p.x),bloodTorchCoordinate(p.y));
        if(kind==BloodTorchBoundaryKind::OpenPortal && p.distance2<1.)
            return -1; // actually portal-mounted, not merely partitioned by one.
        if(kind!=BloodTorchBoundaryKind::Solid || !p.nondegenerate || p.distance2>=nearest)
            continue;
        nearest=p.distance2;mount=p;best=i;
    }
    if(best<0 || nearest<1. || mount.projection<=0. || mount.projection>=1.)
        return -1; // point/segment endpoint, ambiguous corner or no mount.

    auto normalAngle=[&](BloodTorchBoundaryPoint const &p){
        double const length=std::sqrt(p.normalX*p.normalX+p.normalY*p.normalY);
        return angle(int32_t(std::round(p.normalX/length*16384.)),int32_t(std::round(p.normalY/length*16384.)))&2047;
    };
    int const inward=normalAngle(mount);
    double const margin=std::sqrt(nearest)+64.;
    // Nearby nonparallel solid faces/unknown height transitions make the
    // mount ambiguous. Collinear subdivisions retain the same normal.
    for(int i=0;i<count;++i)
    {
        if(i==best)continue;
        auto const p=bloodTorchBoundaryPoint(x,y,boundary(i));
        if(p.distance2>margin*margin)continue;
        auto const kind=classify(i,bloodTorchCoordinate(p.x),bloodTorchCoordinate(p.y));
        if(kind==BloodTorchBoundaryKind::Ambiguous)
            return -1;
        if(kind==BloodTorchBoundaryKind::Solid &&
            (!p.nondegenerate || p.distance2<1. || normalAngle(p)!=inward))
            return -1;
    }
    return inward;
}
template<class Visible>
static constexpr BloodTorchSpot bloodTorchMountedSpot(int type,int tile,int facing,int inward,Visible visible)
{
    if(type!=kDecorationTorch && !(type==0 && (tile==560 || tile==564)))
        return {};
    if(inward>=0)
        for(int offset:{256,128,64})
            if(visible(inward,offset))
                return {inward,offset,offset==256?7000:offset==128?5000:4000};
    return bloodTorchSpot(type,tile,facing,visible);
}

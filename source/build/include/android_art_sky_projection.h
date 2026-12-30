#pragma once

// Android Polymer ART panorama projection. Derived from Polymost's
// ordinary and flat parallax paths (polymost.cpp); no GL or game state here.
#include <algorithm>
#include <cmath>
#include <cstdint>

struct AndroidArtSkyInput
{
    int width, height, halfX, halfY;
    int viewingRange, xdimScale, yxAspect;
    int skyBits, baseTileWidth, baseTileHeight, logTileWidth, logTileHeight;
    int horizonFraction, yOffset, yScale;
    int xPanning, yPanning;
    float yaw, horizon, horizonCorrection, roll, fovFactor;
    bool yShearing, clampU, clampV;
    int panelWidth[16], panelHeight[16];
};

struct AndroidArtSkyQuad
{
    float x0, y0, x1, y1; // unrolled reference screen pixels
    float u0, v0, u1, v1;
    int panel;
};

struct AndroidArtSkyPlan
{
    // A bounded plan: malformed settings or singularly small repeated tiles
    // use the pre-existing cylinder instead of unbounded per-frame geometry.
    static constexpr int maxQuads = 512;
    AndroidArtSkyQuad quads[maxQuads];
    int count;
    double c, s;
};

static inline void androidArtSkyClip(const AndroidArtSkyInput &in, const AndroidArtSkyPlan &p,
                                    float x, float y, float &clipX, float &clipY)
{
    const double rx = x - in.halfX, ry = y - in.halfY;
    const double sx = in.halfX + p.c*rx - p.s*ry;
    const double sy = in.halfY + p.s*rx + p.c*ry;
    clipX = float(2.0*sx/in.width - 1.0);
    clipY = float(1.0 - 2.0*sy/in.height);
}

static inline bool androidPlanArtSky(const AndroidArtSkyInput &in, AndroidArtSkyPlan &plan)
{
    plan.count = 0;
    if (in.width < 2 || in.height < 2 || in.halfX <= 0 || in.halfY <= 0 ||
        in.skyBits < 0 || in.skyBits > 4 || in.logTileWidth < 0 || in.logTileWidth > 15 ||
        in.logTileHeight < 0 || in.logTileHeight > 15 || in.baseTileWidth <= 0 ||
        in.baseTileHeight <= 0 || in.yScale <= 0 || in.viewingRange <= 0 ||
        in.xdimScale <= 0 || in.yxAspect <= 0 || !std::isfinite(in.fovFactor) || in.fovFactor <= 0 ||
        !std::isfinite(in.yaw) || !std::isfinite(in.horizon) ||
        !std::isfinite(in.horizonCorrection) || !std::isfinite(in.roll))
        return false;

    plan.c = std::cos(double(in.roll));
    plan.s = std::sin(double(in.roll));

    // Polymost flat sky computes its affine texture coordinates AFTER
    // transforming to the pitched screen plane, then inversely transforms
    // it so the normal polygon draw applies the pitch again. In final
    // screen coordinates these cancel. Only roll and the authored horizon
    // fraction remain. Y-shearing's ordinary path adds the world shear
    // displacement to its (horizfrac-1) offset, giving the same final
    // authored horizon without applying the world projection a second time.
    const double effectiveRange = double(in.viewingRange)*in.fovFactor;
    const double horizon = in.halfY + (double(in.horizon)-in.halfY) *
                           (double(in.horizonFraction)/65536.0) +
                           (in.yShearing ? 0.0 : double(in.horizonCorrection));

    const int panels = 1 << in.skyBits;
    const int angularStep = 2048 / panels;
    const int logWidth = 1 << in.logTileWidth;
    const int logHeight = 1 << in.logTileHeight;
    const int panningHeight = logHeight == in.baseTileHeight ? logHeight : logHeight*2;
    const bool npot = logWidth != in.baseTileWidth;
    const double T = double(logWidth)*panels;
    const double angularSlope = effectiveRange/(double(in.halfX)*256.0);
    const double uSlope = T*double(in.xdimScale)*in.yxAspect*effectiveRange /
                           (16384.0*65536.0*65536.0*5.0*1024.0);
    const double vSlope = double(in.xdimScale)*effectiveRange/(double(in.yScale)*65536.0);
    const double vBase = double(in.baseTileHeight>>1) + in.yOffset +
                          double(in.yPanning)*panningHeight/256.0 - vSlope*horizon;
    if (!(angularSlope > 0.0 && uSlope > 0.0 && vSlope > 0.0))
        return false;

    // Unroll the full viewport; its bounding rectangle is sufficient since
    // GL clips the rotated strips exactly. Every visible screen point is
    // covered, including rolled corners and arbitrarily shifted horizons.
    double left=1e100, right=-1e100, top=1e100, bottom=-1e100;
    for (int i=0;i<4;++i)
    {
        const double x=(i&1 ? in.width : 0)-in.halfX;
        const double y=(i&2 ? in.height : 0)-in.halfY;
        const double rx=in.halfX+plan.c*x+plan.s*y;
        const double ry=in.halfY-plan.s*x+plan.c*y;
        left=std::min(left,rx); right=std::max(right,rx);
        top=std::min(top,ry); bottom=std::max(bottom,ry);
    }

    const double startAngle=(left-in.halfX)*angularSlope+in.yaw;
    const double endAngle=(right-in.halfX)*angularSlope+in.yaw;
    if (!std::isfinite(startAngle) || !std::isfinite(endAngle) ||
        std::abs(startAngle)>1e8 || std::abs(endAngle)>1e8)
        return false;
    const int first=int(std::floor(startAngle/angularStep));
    const int last=int(std::ceil(endAngle/angularStep));
    if (last-first > AndroidArtSkyPlan::maxQuads)
        return false;

    auto emit = [&](double x0,double y0,double x1,double y1,
                    double u0,double v0,double u1,double v1,int panel)
    {
        // A mathematically positive sub-ULP strip at a repeated UV seam
        // cannot produce a drawable float-coordinate polygon.
        if (!(float(x1)>float(x0) && float(y1)>float(y0))) return true;
        if (plan.count == AndroidArtSkyPlan::maxQuads) return false;
        plan.quads[plan.count++]={float(x0),float(y0),float(x1),float(y1),
                                  float(u0),float(v0),float(u1),float(v1),panel};
        return true;
    };

    for(int p=first;p<last;++p)
    {
        const int panel=p&(panels-1);
        const int w=in.panelWidth[panel], h=in.panelHeight[panel];
        if(w<=0 || h<=0) return false;
        const double panelStart=in.halfX+(double(p)*angularStep-in.yaw)/angularSlope;
        const double panelEnd=in.halfX+(double(p+1)*angularStep-in.yaw)/angularSlope;
        const double x0=std::max(left,panelStart), x1=std::min(right,panelEnd);
        if(!(x1>x0)) continue;

        // POT and NPOT branches mirror Polymost's texel offsets.
        const double uBase=npot ? T*double((p*angularStep)&2047)/2048.0+in.xPanning-uSlope*panelStart
                                : T*(double(in.yaw)-double(p)*angularStep)/2048.0+in.xPanning-uSlope*in.halfX;
        const double us=uSlope/w, vs=vSlope/h;
        const double ub=uBase/w, vb=vBase/h;

        // Existing Polymer sky material uses CLAMP; split repeated texels
        // at an integral period instead of mutating a shared texture's
        // wrapping state. Clamp only a true panel boundary when requested.
        auto endOfPeriod=[](double begin,double end,double slope,double offset,bool clamp)
        {
            const double u=slope*begin+offset;
            if(clamp)
            {
                if (u < -1e-9) return std::min(end,-offset/slope);
                if (u < 1.0-1e-9) return std::min(end,(1.0-offset)/slope);
                return end;
            }
            // floor with a tiny boundary tolerance avoids repeated zero-width
            // segments caused by floating point rounding at exact period edges.
            const double next=(std::floor(u+1e-9)+1.0-offset)/slope;
            return std::min(end,next);
        };
        for(double xa=x0; xa<x1;)
        {
            const double xb=endOfPeriod(xa,x1,us,ub,in.clampU && !npot && !in.xPanning);
            if (!(xb>xa))return false;
            const double uPeriod=(in.clampU&&!npot&&!in.xPanning)?0.0:std::floor(us*xa+ub+1e-9);
            const double u0=std::clamp(us*xa+ub-uPeriod,0.0,1.0);
            const double u1=std::clamp(us*xb+ub-uPeriod,0.0,1.0);
            for(double ya=top;ya<bottom;)
            {
                const double yb=endOfPeriod(ya,bottom,vs,vb,in.clampV);
                if (!(yb>ya)) return false;
                const double vPeriod=in.clampV?0.0:std::floor(vs*ya+vb+1e-9);
                const double v0=std::clamp(vs*ya+vb-vPeriod,0.0,1.0);
                const double v1=std::clamp(vs*yb+vb-vPeriod,0.0,1.0);
                if (!emit(xa,ya,xb,yb,u0,v0,u1,v1,panel))return false;
                ya=yb;
            }
            xa=xb;
        }
    }
    return plan.count>0;
}

#pragma once

// Android Polymer legacy ART sky: native Classic parascan and wallscan
// coordinate mapping (engine.cpp), without invoking the software rasterizer.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

struct AndroidArtSkyInput
{
    int width,height,halfX,halfY,viewingRange,xdimScale,skyBits;
    int baseTileWidth,baseTileHeight,logTileWidth,logTileHeight;
    int horizonFraction,yOffset,yScale,xPanning,yPanning,parallaxType;
    int32_t yawQ16,horizon;
    bool modernNPOT;
    float roll;
    int panelWidth[16],panelHeight[16];
};
struct AndroidArtSkyQuad
{
    float x0,y0,x1,y1,u0,v0,u1,v1;
    int panel;
};
struct AndroidArtSkyPlan
{
    static constexpr int maxQuads=32768;
    std::vector<AndroidArtSkyQuad> quads;
    double c=1,s=0;
};
static inline int32_t androidSkyMul(int32_t a,int32_t b,int shift)
{
    return int32_t((int64_t(a)*b)>>shift);
}
static inline void androidArtSkyClip(const AndroidArtSkyInput &in,const AndroidArtSkyPlan &p,
                                    float x,float y,float &clipX,float &clipY)
{
    const double rx=x-in.halfX, ry=y-in.halfY;
    clipX=float(2.0*(in.halfX+p.c*rx-p.s*ry)/in.width-1.0);
    clipY=float(1.0-2.0*(in.halfY+p.s*rx+p.c*ry)/in.height);
}
struct AndroidClassicSkyCoord { int panel, column; uint32_t step; };

// Same lookup interpolation as dosetaspect(). Shared core creates the exact
// initialized qradarang and sine arrays; no trigonometric approximation.
static inline bool androidClassicRadar(int x,int width,int32_t range,const int32_t *qradar,int32_t &angle)
{
    if(width<2 || range<=0 || range>838860)return false;
    const int32_t recip=int32_t((UINT64_C(1)<<32)/unsigned(width));
    const int32_t inc=androidSkyMul(range*2560,recip,32);
    const int64_t pos=(INT64_C(5120)<<16)-((int64_t(inc)*width)>>1)+int64_t(x)*inc;
    const int64_t k=pos>>16;
    if(k<0 || k>=10239)return false;
    const int32_t frac=int32_t(pos&65535);
    angle=(qradar[k]+androidSkyMul(qradar[k+1]-qradar[k],frac,16))>>6;
    return true;
}
static inline AndroidClassicSkyCoord androidClassicSkyColumn(const AndroidArtSkyInput &in,int x,
    int32_t radar,bool radarAvailable,int32_t vscale,const int16_t *sine)
{
    const int32_t recip=int32_t((UINT64_C(1)<<32)/unsigned(in.width));
    const bool useRadar=in.parallaxType!=0 && radarAvailable;
    const int32_t rel=useRadar?radar:androidSkyMul(x-in.halfX,androidSkyMul(recip,in.viewingRange,16),7);
    const int32_t lplc=int32_t((uint32_t(rel)+uint32_t(in.yawQ16))&0x7ffffffu)
                       >> std::max(0,27-in.logTileWidth-in.skyBits);
    const int panel=(lplc>>in.logTileWidth)&((1<<in.skyBits)-1);
    const int column=int((uint32_t(lplc)+uint32_t(in.xPanning))%unsigned(in.panelWidth[panel]));
    int32_t sw=androidSkyMul(in.xdimScale,in.viewingRange,16);
    if(in.parallaxType==2 && radarAvailable)
        sw=androidSkyMul(sine[((radar>>16)+512)&2047],sw,14);
    return {panel,column,uint32_t(sw)*uint32_t(vscale)};
}
static inline bool androidClassicSkyVertical(const AndroidArtSkyInput &in,int32_t &scale,uint32_t &zd)
{
    const int h=in.baseTileHeight, logH=in.logTileHeight;
    if(h<2 || logH<1 || logH>15 || in.yScale<=0)return false;
    int64_t ys;
    if(h>512 || (in.modernNPOT && (1<<logH)!=h))
    {
        ys=65536/h;
        zd=uint32_t((int64_t((h>>1)+in.yOffset)*(INT64_C(1)<<32))/h)+(uint32_t(in.yPanning)<<24);
    }
    else
    {
        // Legacy NPOT Classic can address padding beyond the authored tile;
        // do not reproduce undefined memory sampling in Polymer.
        if((1<<logH)!=h)return false;
        int shift=32-logH;
        ys=8LL<<(shift-19);
        zd=(uint32_t((h>>1)+in.yOffset)<<shift)+(uint32_t(in.yPanning)<<24);
    }
    scale=int32_t((ys<<16)/in.yScale);
    return scale>0;
}
static inline bool androidPlanArtSky(const AndroidArtSkyInput &in,AndroidArtSkyPlan &plan,
                                    const int32_t *qradar,const int16_t *sine)
{
    plan.quads.clear();
    if(in.width<2 || in.height<2 || in.width>8192 || in.height>8192 ||
       in.skyBits<0 || in.skyBits>4 || in.logTileWidth<0 || in.logTileWidth>15 ||
       in.baseTileWidth<=0 || in.xdimScale<=0 || in.viewingRange<=0 ||
       !std::isfinite(in.roll))return false;
    for(int p=0;p<(1<<in.skyBits);++p)
        if(in.panelWidth[p]<=0 || in.panelHeight[p]!=in.baseTileHeight)return false;
    int32_t scale;uint32_t zd;
    if(!androidClassicSkyVertical(in,scale,zd))return false;
    const int horizon=androidSkyMul(in.horizon-in.halfY,in.horizonFraction,16)+in.halfY;
    plan.c=cos(double(in.roll));plan.s=sin(double(in.roll));
    double left=1e100,right=-1e100,top=1e100,bottom=-1e100;
    for(int i=0;i<4;++i){
        double x=(i&1?in.width:0)-in.halfX,y=(i&2?in.height:0)-in.halfY;
        double xx=in.halfX+plan.c*x+plan.s*y,yy=in.halfY-plan.s*x+plan.c*y;
        left=std::min(left,xx);right=std::max(right,xx);
        top=std::min(top,yy);bottom=std::max(bottom,yy);
    }
    const int first=int(floor(left)),last=int(ceil(right));
    if(last-first>8192)return false;
    int32_t a,b;
    const bool radarAvailable=androidClassicRadar(std::min(0,first),in.width,in.viewingRange,qradar,a)
                           && androidClassicRadar(std::max(in.width-1,last-1),in.width,in.viewingRange,qradar,b);
    auto getColumn=[&](int x){
        int32_t radar=0;
        if(radarAvailable)androidClassicRadar(x,in.width,in.viewingRange,qradar,radar);
        return androidClassicSkyColumn(in,x,radar,radarAvailable,scale,sine);
    };
    constexpr double phaseUnit=1.0/4294967296.0;
    for(int x=first;x<last;){
        const auto coord=getColumn(x);
        if(coord.step>=0x80000000u)return false;
        int end=x+1;
        // For type 0/1 this groups every constant texel run. Type 2 is
        // grouped only where the exact per-column cosine step also agrees.
        for(;end<last;++end){
            const auto c=getColumn(end);
            if(c.panel!=coord.panel || c.column!=coord.column || c.step!=coord.step)break;
        }
        const double x0=std::max(left,double(x)),x1=std::min(right,double(end));
        const float u=(coord.column+.5f)/in.panelWidth[coord.panel];
        const double slope=coord.step*phaseUnit;
        // At raster center y+.5, use Classic's (y-globalhoriz+1) phase.
        const double vb=zd*phaseUnit+slope*(.5-horizon);
        for(double y0=top;y0<bottom;){
            double p0=vb+slope*y0;
            double period=floor(p0+1e-10);
            double y1=slope>0?std::min(bottom,(period+1-vb)/slope):bottom;
            if(!(y1>y0))return false;
            if(float(x1)>float(x0)&&float(y1)>float(y0)){
                if(plan.quads.size()>=AndroidArtSkyPlan::maxQuads)return false;
                plan.quads.push_back({float(x0),float(y0),float(x1),float(y1),u,
                    float(std::clamp(p0-period,0.0,1.0)),u,
                    float(std::clamp(vb+slope*y1-period,0.0,1.0)),coord.panel});
            }
            y0=y1;
        }
        x=end;
    }
    return !plan.quads.empty();
}
struct AndroidArtSkyBatch
{
    static constexpr int quadCapacity=64;
    static constexpr int vertexCapacity=quadCapacity*6;
    float vertices[vertexCapacity][5];
    int count=0;
};

static inline bool androidAppendArtSkyQuad(const AndroidArtSkyInput &in,const AndroidArtSkyPlan &p,
                                          const AndroidArtSkyQuad &q,AndroidArtSkyBatch &batch)
{
    if(batch.count<0 || batch.count>AndroidArtSkyBatch::vertexCapacity-6)return false;
    float x[4],y[4];
    androidArtSkyClip(in,p,q.x0,q.y0,x[0],y[0]);
    androidArtSkyClip(in,p,q.x0,q.y1,x[1],y[1]);
    androidArtSkyClip(in,p,q.x1,q.y1,x[2],y[2]);
    androidArtSkyClip(in,p,q.x1,q.y0,x[3],y[3]);
    float const u[4]={q.u0,q.u0,q.u1,q.u1},v[4]={q.v0,q.v1,q.v1,q.v0};
    for(int index:{0,1,2,0,2,3})
    {
        float *out=batch.vertices[batch.count++];
        out[0]=x[index];out[1]=y[index];out[2]=-.999f;out[3]=u[index];out[4]=v[index];
    }
    return true;
}
} // anonymous namespace
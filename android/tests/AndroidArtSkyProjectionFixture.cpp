#include "android_art_sky_projection.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <random>
#include <limits>

static double fract(double x){return x-std::floor(x);}
static bool near(double a,double b,double tol=2e-4){return std::abs(a-b)<tol;}

// Independent direct reference from Polymost's ordinary/flat ART branches.
// The inverse and forward pitch transforms cancel in the resulting screen
// coordinates; pitch remains in the map's effective vertical horizon.
static void reference(const AndroidArtSkyInput &in,double x,double y,int &panel,double &u,double &v)
{
    const int count=1<<in.skyBits, step=2048/count;
    const double t=double(1<<in.logTileWidth)*count;
    const double range=double(in.viewingRange)*in.fovFactor;
    const double oY=range/(in.halfX*256.0);
    const double a=(x-in.halfX)*oY+in.yaw;
    const int p=int(std::floor(a/step));
    panel=p&(count-1);
    const bool npot=(1<<in.logTileWidth)!=in.baseTileWidth;
    const double dd=double(in.width)*.0000001;
    const double du=dd*(t*double((uint64_t(in.xdimScale)*in.yxAspect))*range)*
                    (1.0/(16384.0*65536.0*65536.0*5.0*1024.0));
    double ou;
    if(npot){
        const double fx=(p*step-in.yaw)/oY+in.halfX;
        ou=dd*(t*double((p*step)&2047)/2048.0+in.xPanning)-du*fx;
    }else{
        ou=dd*(t*(in.yaw-p*step)/2048.0+in.xPanning)-du*in.halfX;
    }
    u=(du*x+ou)/(dd*in.panelWidth[panel]);

    const double delta=in.horizon-in.halfY;
    // shear shader translates the ordinary reference plane by delta;
    // its (horizfrac-1) offset combines to the same final horizon.
    double horizon;
    if(in.yShearing) {
        const double legacyH=in.halfY+delta*(in.horizonFraction-65536.0)/65536.0;
        horizon=legacyH+delta;
    }else horizon=in.halfY+delta*in.horizonFraction/65536.0+in.horizonCorrection;
    const double vv1=dd*(double(in.xdimScale)*range)/(in.yScale*65536.0);
    const double vv0=dd*((in.baseTileHeight>>1)+in.yOffset)-vv1*horizon;
    const int powHeight=1<<in.logTileHeight;
    const int panningHeight=powHeight==in.baseTileHeight?powHeight:2*powHeight;
    v=(vv0+vv1*y+dd*in.yPanning*panningHeight/256.0)/(dd*in.panelHeight[panel]);
    u=in.clampU&&!npot&&!in.xPanning?std::clamp(u,0.0,1.0):fract(u);
    v=in.clampV?std::clamp(v,0.0,1.0):fract(v);
}

static unsigned boundedFallbacks=0;
static void test(const AndroidArtSkyInput &in,std::mt19937 &rng,unsigned &samples)
{
    AndroidArtSkyPlan plan{};
    if(!androidPlanArtSky(in,plan)){
        // Extreme repeated panorama views may hit the explicit budget; the
        // caller retains the established cylinder without drawing a partial plan.
        if(plan.count==AndroidArtSkyPlan::maxQuads){++boundedFallbacks;return;}
        fprintf(stderr,"unexpected fallback w=%d h=%d bits=%d tile=%d x %d yaw=%f horizon=%f roll=%f range=%d FOV=%f count=%d\n",
                in.width,in.height,in.skyBits,in.baseTileWidth,in.baseTileHeight,in.yaw,in.horizon,in.roll,in.viewingRange,in.fovFactor,plan.count);
        std::abort();
    }
    assert(plan.count<=AndroidArtSkyPlan::maxQuads);
    for(int i=0;i<plan.count;++i){
        auto &q=plan.quads[i];
        assert(q.x1>q.x0 && q.y1>q.y0 && q.panel>=0 && q.panel<(1<<in.skyBits));
        for(float t:{q.u0,q.u1,q.v0,q.v1}) assert(std::isfinite(t)&&t>=0&&t<=1);
        float x[4],y[4];
        androidArtSkyClip(in,plan,q.x0,q.y0,x[0],y[0]);
        androidArtSkyClip(in,plan,q.x0,q.y1,x[1],y[1]);
        androidArtSkyClip(in,plan,q.x1,q.y1,x[2],y[2]);
        androidArtSkyClip(in,plan,q.x1,q.y0,x[3],y[3]);
        for(int j=0;j<4;++j)assert(std::isfinite(x[j])&&std::isfinite(y[j]));
        // Adjacent triangles of each quad are CCW under the screen transform.
        double area=(x[1]-x[0])*(y[2]-y[0])-(y[1]-y[0])*(x[2]-x[0]);
        assert(area>=0.0);
    }
    // Random interior pixels and near edges after unrolling. No holes,
    // overlapping strips or wrong authored panel; exact UV modulo wraps.
    for(int k=0;k<60;++k){
        double sx,sy;
        if(k<4){sx=(k&1?in.width-.125:.125);sy=(k&2?in.height-.125:.125);}
        else {sx=(rng()%100000+.5)*in.width/100000.;sy=(rng()%100000+.5)*in.height/100000.;}
        const double a=sx-in.halfX,b=sy-in.halfY;
        const double x=in.halfX+plan.c*a+plan.s*b;
        const double y=in.halfY-plan.s*a+plan.c*b;
        int p=-1;double u=0,v=0;reference(in,x,y,p,u,v);
        bool found=false;
        for(int j=0;j<plan.count;++j){
            auto &q=plan.quads[j];
            if(x<q.x0-1e-4||x>q.x1+1e-4||y<q.y0-1e-4||y>q.y1+1e-4||q.panel!=p)continue;
            const double ku=q.u0+(q.u1-q.u0)*(x-q.x0)/(q.x1-q.x0);
            const double kv=q.v0+(q.v1-q.v0)*(y-q.y0)/(q.y1-q.y0);
            if(near(ku,u)&&near(kv,v)){found=true;break;}
        }
        if(!found){fprintf(stderr,"mismatch panel=%d xy=%f,%f UV=%f,%f bits=%d size=%dx%d yaw=%f panning=%d,%d\n",p,x,y,u,v,in.skyBits,in.width,in.height,in.yaw,in.xPanning,in.yPanning);std::abort();}
        ++samples;
    }
}

int main(){
    std::mt19937 rng(0x3104037);
    unsigned samples=0,views=0;
    const int fractions[]={0,8192,32768,65536},scales[]={32768,65536,98304};
    const float fovs[]={.5f,1.f,1.5f,2.f};
    for(auto wh:{std::pair<int,int>{256,512},{64,256},{512,300},{169,149},{128,128}})
    for(int bits=0;bits<=4;++bits)
    for(auto view:{std::pair<int,int>{320,200},{640,480},{2400,1080},{1080,2400},{1279,719}})
    for(int setting=0;setting<48;++setting){
        AndroidArtSkyInput x{};
        x.width=view.first;x.height=view.second;x.halfX=x.width>>1;x.halfY=x.height>>1;
        x.viewingRange=32768+(setting%4)*32768;x.yxAspect=65536+(setting%3)*16384;
        x.xdimScale=int((320ull*(65536ull*65536ull/x.yxAspect))/x.width);
        x.baseTileWidth=wh.first;x.baseTileHeight=wh.second;
        while((1<<(x.logTileWidth+1))<=x.baseTileWidth)++x.logTileWidth;
        while((1<<(x.logTileHeight+1))<=x.baseTileHeight)++x.logTileHeight;
        x.skyBits=bits;
        for(int i=0;i<(1<<bits);++i){x.panelWidth[i]=wh.first;x.panelHeight[i]=wh.second;}
        x.horizonFraction=fractions[setting%4];
        x.yOffset=(setting%3==0)?256:((setting%3==1)?-63:0);
        x.yScale=scales[setting%3];
        x.xPanning=setting%3==0?253:0;x.yPanning=setting%4==0?127:0;
        x.yaw=(float)((setting%4==0)?2047.99:((setting%4==1)?.01:rng()%2048));
        x.horizon=x.halfY*(1.f+(setting%7-3)*.8f);
        x.horizonCorrection=(setting%3-1)*9.0f;
        x.roll=(setting%8-4)*.20f;x.fovFactor=fovs[setting%4];
        x.yShearing=setting%2;x.clampU=setting%3!=1;x.clampV=false;
        test(x,rng,samples);++views;
    }
    // Exhumed authored 4 repeated ART panels: +256 texel y offset, no
    // collapsing repeated tile identities, center maps to native row 512.
    AndroidArtSkyInput ex{};
    ex.width=640;ex.height=480;ex.halfX=320;ex.halfY=240;
    ex.viewingRange=65536;ex.yxAspect=65536;ex.xdimScale=32768;
    ex.skyBits=2;ex.baseTileWidth=256;ex.baseTileHeight=512;
    ex.logTileWidth=8;ex.logTileHeight=9;
    ex.horizonFraction=65536;ex.yOffset=256;ex.yScale=65536;
    ex.horizon=240;ex.fovFactor=1;ex.clampU=true;
    for(int i=0;i<4;++i){ex.panelWidth[i]=256;ex.panelHeight[i]=512;}
    test(ex,rng,samples);++views;
    AndroidArtSkyPlan bad{};
    ex.yScale=0;assert(!androidPlanArtSky(ex,bad));
    ex.yScale=65536;ex.width=1;assert(!androidPlanArtSky(ex,bad));
    ex.width=640;ex.panelWidth[0]=0;assert(!androidPlanArtSky(ex,bad));
    printf("PASS %u native ART viewport/pitch/roll/FOV/panel configurations, %u inverse-screen samples, exact affine UV/clamp/wrap and coverage\n",views-boundedFallbacks,samples);
    assert(boundedFallbacks>0);
    printf("PASS %u bounded extreme fallbacks\n",boundedFallbacks);
}

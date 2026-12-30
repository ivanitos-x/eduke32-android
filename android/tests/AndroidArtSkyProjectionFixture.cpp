#include "android_art_sky_projection.h"
#include <cassert>
#include <cstdio>
#include <random>
#include <utility>
#include <array>

static int16_t sintable[2048],radarang[1280];
static int32_t qradarang[10240];
#define BANG2RAD (3.14159265358979323846f * (1.f/1024.f))
static int32_t fix16_from_float(float v){return int32_t(v*65536.f+(v>=0?.5f:-.5f));}
static void tables(){int i;
#include "engine_lookup_angles.inc"
}
#define MUL(a,b,shift) int32_t((int64_t(a)*(b))>>(shift))
#define mulscale1(a,b) MUL(a,b,1)
#define mulscale7(a,b) MUL(a,b,7)
#define mulscale14(a,b) MUL(a,b,14)
#define mulscale16(a,b) MUL(a,b,16)
#define mulscale32(a,b) MUL(a,b,32)
static int32_t divscale16(int32_t a,int32_t b){return int32_t((int64_t(a)*65536)/b);}
static uint32_t classicPhase(uint32_t zd,uint32_t inc,int y,int h){return zd+inc*uint32_t(y-h+1);}

static void reference(const AndroidArtSkyInput &in,std::vector<int32_t> &lplc,std::vector<int32_t> &swplc,
                      int &globalshiftval,int &globalyscale,uint32_t &globalzd,int &globalhoriz)
{
    const int xdimen=in.width,halfxdimen=in.halfX,viewingrange=in.viewingRange;
    const int xdimenrecip=int32_t((UINT64_C(1)<<32)/unsigned(xdimen));
    const int32_t qglobalang=in.yawQ16, xdimscale=in.xdimScale;
    int no_radarang2=0;
    std::vector<int32_t> radarang2(xdimen);
    int32_t i,j,k,x,xinc;
    // Native engine.cpp dosetaspect interpolation, same tables.
    xinc = mulscale32(viewingrange*2560,xdimenrecip);
    x = (5120<<16)-mulscale1(xinc,xdimen);
    for(i=0;i<xdimen;i++)
    {
        j = (x&65535); k = (x>>16); x += xinc;
        if(k<0 || k>=10239){no_radarang2=1;break;}
        if(j!=0)j=mulscale16(qradarang[k+1]-qradarang[k],j);
        radarang2[i]=(qradarang[k]+j)>>6;
    }
    int32_t n;
    int parallaxtype=in.parallaxType;
    k=std::max(0,27-in.logTileWidth-in.skyBits);
    // Native engine.cpp parascan x/vertical slope branches.
    if(parallaxtype==0 || no_radarang2)
    {
        n=mulscale16(xdimenrecip,viewingrange);
        for(j=0;j<xdimen;j++)lplc[j]=((mulscale7(j-halfxdimen,n)+qglobalang)&0x7ffffff)>>k;
    }
    else
        for(j=0;j<xdimen;j++)lplc[j]=((radarang2[j]+qglobalang)&0x7ffffff)>>k;
    if(parallaxtype==2 && !no_radarang2)
    {
        n=mulscale16(xdimscale,viewingrange);
        for(j=0;j<xdimen;j++)swplc[j]=mulscale14(sintable[((radarang2[j]>>16)+512)&2047],n);
    }
    else std::fill(swplc.begin(),swplc.end(),mulscale16(xdimscale,viewingrange));
    int tsizy=in.baseTileHeight,logtilesizy=in.logTileHeight,dapyoffs=in.yOffset;
    globalshiftval=logtilesizy;
    if ((in.modernNPOT && (1<<logtilesizy)!=tsizy)||tsizy>512)
    {
        globalyscale=65536/tsizy;
        globalshiftval=0;
        globalzd=uint32_t((int64_t((tsizy>>1)+dapyoffs)*(INT64_C(1)<<32))/tsizy)+(uint32_t(in.yPanning)<<24);
    }
    else
    {
        globalshiftval=32-globalshiftval;
        globalyscale=(8<<(globalshiftval-19));
        globalzd=(uint32_t((tsizy>>1)+dapyoffs)<<globalshiftval)+(uint32_t(in.yPanning)<<24);
    }
    globalyscale=divscale16(globalyscale,in.yScale);
    globalhoriz=in.horizon;
    if(in.horizonFraction!=65536)globalhoriz=mulscale16(globalhoriz-in.halfY,in.horizonFraction)+in.halfY;
}

int main()
{
    tables();std::mt19937 rng(0x3114037);unsigned views=0;uint64_t columns=0,pixels=0,boundary=0;
    AndroidArtSkyPlan plan;
    for(auto wh:{std::pair<int,int>{64,256},{256,512},{128,128},{169,149},{512,1024}})
    for(auto view:{std::pair<int,int>{320,200},{640,480},{2408,1080},{1279,719}})
    for(int type=0;type<3;++type)
    for(int bits=0;bits<=4;++bits)
    for(int setting=0;setting<6;++setting)
    {
        AndroidArtSkyInput in{};
        in.width=view.first;in.height=view.second;in.halfX=in.width>>1;in.halfY=in.height>>1;
        in.viewingRange=32768+(setting%4)*32768;in.xdimScale=int(320LL*65536/in.width);
        in.skyBits=bits;in.baseTileWidth=wh.first;in.baseTileHeight=wh.second;
        while((1<<(in.logTileWidth+1))<=wh.first)++in.logTileWidth;
        while((1<<(in.logTileHeight+1))<=wh.second)++in.logTileHeight;
        in.modernNPOT=true;in.parallaxType=type;
        in.horizonFraction=(setting%3)*32768;in.yOffset=setting%2?256:-47;
        in.yScale=32768+(setting%3)*32768;in.xPanning=setting%2?253:0;in.yPanning=setting%3?91:0;
        in.yawQ16=int32_t(rng()&0x7ffffff);in.horizon=in.halfY+int(rng()%(in.height*2))-in.height;
        for(int p=0;p<(1<<bits);++p){in.panelWidth[p]=wh.first;in.panelHeight[p]=wh.second;}
        std::vector<int32_t> lplc(in.width),swplc(in.width);
        int shift,scale,horizon;uint32_t zd;
        reference(in,lplc,swplc,shift,scale,zd,horizon);
        if(!androidPlanArtSky(in,plan,qradarang,sintable)){
            fprintf(stderr,"unexpected fallback %dx%d tile=%dx%d type=%d bits=%d n=%d count=%zu\n",in.width,in.height,wh.first,wh.second,type,bits,setting,plan.quads.size());
            return 1;
        }
        int32_t actualScale;uint32_t actualZD;
        assert(androidClassicSkyVertical(in,actualScale,actualZD) && actualScale==scale && actualZD==zd);
        int32_t a,b;
        bool valid=androidClassicRadar(0,in.width,in.viewingRange,qradarang,a)&&androidClassicRadar(in.width-1,in.width,in.viewingRange,qradarang,b);
        for(int x=0;x<in.width;++x){
            int32_t angle=0;if(valid)assert(androidClassicRadar(x,in.width,in.viewingRange,qradarang,angle));
            auto c=androidClassicSkyColumn(in,x,angle,valid,actualScale,sintable);
            int panel=lplc[x]>>in.logTileWidth;
            int column=int((uint32_t(lplc[x])+uint32_t(in.xPanning))%unsigned(wh.first));
            uint32_t step=uint32_t(swplc[x])*uint32_t(scale);
            assert(c.panel==panel&&c.column==column&&c.step==step);
            ++columns;
        }
        for(int test=0;test<30;++test){
            int x=rng()%in.width,y=rng()%in.height;bool found=false;
            int panel=lplc[x]>>in.logTileWidth,column=int((uint32_t(lplc[x])+uint32_t(in.xPanning))%unsigned(wh.first));
            const uint32_t vpc=classicPhase(zd,uint32_t(swplc[x])*uint32_t(scale),y,horizon);
            const int row=shift?int(vpc>>shift):int((uint64_t(vpc)*wh.second)>>32);
            const double phase=double(vpc)/4294967296.0;
            for(auto const &q:plan.quads){
                if(x+.5<q.x0||x+.5>=q.x1||y+.5<q.y0||y+.5>=q.y1)continue;
                const double u=(q.u0+q.u1)*.5, v=q.v0+(q.v1-q.v0)*(y+.5-q.y0)/(q.y1-q.y0);
                assert(panel==q.panel&&int(u*wh.first)==column);
                assert(std::min(std::abs(v-phase),std::abs(1.-std::abs(v-phase)))<1e-5);
                const int gpuRow=std::min(wh.second-1,int(v*wh.second));
                // Finite vertex float interpolation at an exact texel boundary
                // can differ by one row. Assert it is only boundary rounding.
                if(gpuRow!=row){
                    const double fp=phase*wh.second;
                    assert(std::abs(fp-std::round(fp))<.003);
                    ++boundary;
                }
                found=true;break;
            }
            if(!found){fprintf(stderr,"hole %d,%d\n",x,y);return 1;}
            ++pixels;
        }
        ++views;
    }
    // Independent bounded sky client memory must not overwrite neighboring
    // data or append a 385th vertex. Exercise the real production helper.
    struct GuardedBatch { uint64_t a=0x123456789abcdefULL; AndroidArtSkyBatch batch; uint64_t b=0xfedcba987654321ULL; } gb;
    AndroidArtSkyInput clip{};clip.width=2408;clip.height=1080;clip.halfX=1204;clip.halfY=540;
    AndroidArtSkyQuad q{0,0,100,100,.1f,.2f,.1f,.3f,0};
    for(int i=0;i<64;++i)assert(androidAppendArtSkyQuad(clip,plan,q,gb.batch));
    assert(gb.batch.count==384);
    assert(!androidAppendArtSkyQuad(clip,plan,q,gb.batch));
    assert(gb.batch.count==384 && gb.a==0x123456789abcdefULL && gb.b==0xfedcba987654321ULL);
    for(int i=0;i<384;++i)
        for(float value:gb.batch.vertices[i])assert(std::isfinite(value));
    // Reuse the same buffer across frame batches; no data beyond count read.
    gb.batch.count=0;assert(androidAppendArtSkyQuad(clip,plan,q,gb.batch)&&gb.batch.count==6);
    assert(gb.a==0x123456789abcdefULL && gb.b==0xfedcba987654321ULL);
    puts("PASS private 384-vertex batch capacity, guard bytes and reuse");
    printf("PASS Classic parascan: %u views, %llu exact column/tile/increment checks, %llu GPU strip samples (%llu boundary rounding), native viewport and types 0/1/2\n",views,(unsigned long long)columns,(unsigned long long)pixels,(unsigned long long)boundary);
}
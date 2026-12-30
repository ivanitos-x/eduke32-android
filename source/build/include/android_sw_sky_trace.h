#pragma once
#include <stdint.h>
#include <math.h>

namespace {
enum class SWSkyRoute : uint8_t
{
    Flat, DefCube, HighTile, Linked, Nested, InvalidView,
    LegacyNPOT, MixedHeight, Budget, Planner
};
static inline const char *swSkyRouteName(SWSkyRoute route)
{
    switch(route){
    case SWSkyRoute::Flat:return "classic-flat";
    case SWSkyRoute::DefCube:return "def-cube";
    case SWSkyRoute::HighTile:return "legacy-cylinder-hightile";
    case SWSkyRoute::Linked:return "legacy-cylinder-linked";
    case SWSkyRoute::Nested:return "legacy-cylinder-nested";
    case SWSkyRoute::InvalidView:return "legacy-cylinder-invalid-view";
    case SWSkyRoute::LegacyNPOT:return "legacy-cylinder-old-npot";
    case SWSkyRoute::MixedHeight:return "legacy-cylinder-panel-height";
    case SWSkyRoute::Budget:return "legacy-cylinder-budget";
    default:return "legacy-cylinder-planner";
    }
}
struct SWSkyTraceKey
{
    SWSkyRoute route;
    int32_t tile, panel, angle, horizon, xp, yp;
    float roll;
};
struct SWSkyTraceGate
{
    static constexpr uint32_t interval=250;
    static constexpr uint32_t heartbeat=3000;
    static constexpr unsigned maxSamples=96;
    unsigned samples=0;
    uint32_t last=0;
    SWSkyTraceKey old{};
    bool accept(uint32_t now,const SWSkyTraceKey &key,unsigned limit=maxSamples)
    {
        if(samples>=limit)return false;
        const uint32_t dt=now-last;
        if(samples&&dt<interval)return false;
        const uint32_t d=(uint32_t(key.angle)-uint32_t(old.angle))&0x7ffffffu;
        const uint32_t angleDelta=d>0x4000000u?0x8000000u-d:d;
        int64_t h=int64_t(key.horizon)-old.horizon;
        if(h<0)h=-h;
        const bool changed=key.route!=old.route||key.tile!=old.tile||key.panel!=old.panel||
            angleDelta>=8u*65536u||h>=65536||fabsf(key.roll-old.roll)>.002f||
            key.xp!=old.xp||key.yp!=old.yp;
        if(samples&&!changed&&dt<heartbeat)return false;
        old=key;last=now;++samples;return true;
    }
};
static inline void swSkyMvp(const float *p,const float *m,float *out)
{
    for(int c=0;c<4;++c)for(int r=0;r<4;++r){
        float v=0;
        for(int k=0;k<4;++k)v+=p[k*4+r]*m[c*4+k];
        out[c*4+r]=v;
    }
}
static inline float swSkyIdentityError(const float *m)
{
    float max=0;
    for(int i=0;i<16;++i){float d=fabsf(m[i]-(i%5==0?1.f:0.f));if(!isfinite(d))return INFINITY;if(d>max)max=d;}
    return max;
}
} // anonymous namespace
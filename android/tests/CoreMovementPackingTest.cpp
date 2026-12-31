#include "android_core_input.h"
#include <atomic>
#include <cassert>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <initializer_list>

#pragma fenv_access(on)
#include "movement-source.inc"

static uint32_t randomWord=0x3296ac34u;
static uint32_t Random(){randomWord^=randomWord<<13;randomWord^=randomWord>>17;randomWord^=randomWord<<5;return randomWord;}
static float FloatBits(uint32_t bits){float f;std::memcpy(&f,&bits,sizeof f);return f;}
static uint32_t Bits(float f){uint32_t bits;std::memcpy(&bits,&f,sizeof f);return bits;}
static bool Same(float a,float b){return Bits(a)==Bits(b);}
static float coord(){return float(int32_t(Random()%200001)-100000)/50000.f;}
static void checkCore(){float a,b,c,d;OldCore::movement(&a,&b);CoreInput::movement(&c,&d);assert(Same(a,c)&&Same(b,d));}
static void checkRR(){float a,b,c,d;OldRR::AndroidMovement(&a,&b);CurrentRR::AndroidMovement(&c,&d);assert(Same(a,c)&&Same(b,d));assert(OldRR::androidMoveAxes.load()==CurrentRR::androidMoveAxes.load());}
static void checkPack(float x,float y){
    auto const packed=CoreInput::packMovement(x,y);
    assert(bool(packed.valid)==(std::isfinite(x)&&std::isfinite(y)));
    if(packed.valid){
        OldCore::move(x,y);OldRR::AndroidMove(x,y);
        assert(packed.axes==OldCore::axes.load()&&packed.axes==OldRR::androidMoveAxes.load());
    }else assert(packed.axes==0);
    CoreInput::move(x,y); CurrentRR::AndroidMove(x,y);
    checkCore();checkRR();
}
int main(){
    float const edge[]={0.f,-0.f,1.f,-1.f,.5f,-.5f,1.001f,-1.001f,32767.f,-32767.f,
        std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),std::numeric_limits<float>::min(),
        std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN(),
        std::nextafter(1.f,2.f),std::nextafter(1.f,0.f),std::nextafter(-1.f,-2.f)};
    uint64_t trace=0,decode=0;
    for(int mode: {FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){
        assert(std::fesetround(mode)==0);
        CoreInput::reset();OldCore::axes.store(0);
        CurrentRR::androidMoveAxes.store(0,std::memory_order_relaxed);OldRR::androidMoveAxes.store(0,std::memory_order_relaxed);
        for(float x:edge)for(float y:edge){checkPack(x,y);++trace;}
        for(int i=0;i<300000;++i){
            float const x=(i&1)?coord():FloatBits(Random());float const y=(i&2)?coord():FloatBits(Random());
            checkPack(x,y);++trace;
            // A different RR update, invalid update, and independent reset cannot change CoreInput's pair.
            float a,b;CoreInput::movement(&a,&b);
            float const rx=coord(),ry=coord();OldRR::AndroidMove(rx,ry);CurrentRR::AndroidMove(rx,ry);checkRR();
            OldRR::AndroidMove(edge[16],ry);CurrentRR::AndroidMove(edge[16],ry);checkRR();
            if((i&31)==0){OldRR::androidMoveAxes.store(0,std::memory_order_relaxed);CurrentRR::androidMoveAxes.store(0,std::memory_order_relaxed);checkRR();}
            float c,d;CoreInput::movement(&c,&d);assert(Same(a,c)&&Same(b,d));
            if((i&63)==0){auto const saved=CurrentRR::androidMoveAxes.load();CoreInput::reset();OldCore::axes.store(0);checkCore();assert(saved==CurrentRR::androidMoveAxes.load());}
            // Resynchronize old RR and current Core not required: checkPack compares only valid new updates.
        }
        // Every possible signed component, paired with a nontrivial other component.
        for(uint32_t a=0;a<=65535u;++a){uint32_t const packed=a|((65535u-a)<<16);float x,y,u,v,w,z;
            OldCore::axes.store(packed);OldRR::androidMoveAxes.store(packed);OldCore::movement(&x,&y);OldRR::AndroidMovement(&u,&v);
            CoreInput::unpackMovement(packed,&w,&z);assert(Same(x,w)&&Same(y,z)&&Same(u,w)&&Same(v,z));++decode;}
    }
    assert(std::fesetround(FE_TONEAREST)==0);
    std::printf("PASS %llu exact old Core/RR encode traces, %llu exhaustive signed decode pairs; four rounding modes, invalid retention, independent resets\n",(unsigned long long)trace,(unsigned long long)decode);
}

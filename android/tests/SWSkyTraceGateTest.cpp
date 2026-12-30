#include "android_sw_sky_trace.h"
#include <cassert>
#include <cmath>
#include <cstdio>
int main(){
    SWSkyTraceGate g;
    SWSkyTraceKey key{SWSkyRoute::Flat,4037,4037,0,0,0,0,0};
    assert(g.accept(0,key));assert(!g.accept(1,key));assert(!g.accept(1000,key));
    assert(g.accept(3000,key));key.angle=9*65536;assert(!g.accept(3010,key));assert(g.accept(3250,key));
    key.route=SWSkyRoute::HighTile;assert(g.accept(3500,key));
    key.angle=0x7ffffff-3*65536;assert(g.accept(3750,key));
    key.angle=3*65536;assert(!g.accept(4000,key));
    key.angle=12*65536;assert(g.accept(4250,key));
    for(unsigned i=g.samples;i<SWSkyTraceGate::maxSamples;++i){key.xp=int(i);assert(g.accept(4250+3000*i,key));}
    assert(!g.accept(400000,key));g=SWSkyTraceGate{};assert(g.accept(0xffffff00u,key));
    key.tile++;assert(g.accept(0x100u,key)); // tick wrap
    SWSkyTraceGate nested;for(unsigned i=0;i<8;i++){key.xp=int(i);assert(nested.accept(i*3000,key,8));}
    assert(!nested.accept(30000,key,8));
    float id[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    float mv[16]={0,1,0,0,-1,0,0,0,0,0,1,0,2,3,4,1};
    float p[16]={2,0,0,0,0,3,0,0,0,0,4,0,0,0,0,1},out[16];
    swSkyMvp(id,mv,out);for(int i=0;i<16;i++)assert(out[i]==mv[i]);
    swSkyMvp(p,mv,out);assert(out[1]==3&&out[4]==-2&&out[10]==4&&out[12]==4&&out[13]==9&&out[14]==16);
    assert(swSkyIdentityError(id)==0.f&&swSkyIdentityError(mv)==4.f);
    puts("PASS bounded sky trace gate, tick/yaw wrap, nested cap and matrix diagnostics");
}
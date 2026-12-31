#include "android_exact_axis_mailbox.h"
#include <cassert>
#include <thread>
#include <cstdio>
static uint32_t bits(float f) { uint32_t b; std::memcpy(&b,&f,4); return b; }
static float fromBits(uint32_t b) { float f; std::memcpy(&f,&b,4); return f; }
int main()
{
    CoreInput::ExactAxisMailbox m;
    assert(bits(m.load().side)==0 && bits(m.load().forward)==0);
    uint32_t rng=1;
    auto next=[&] { rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; return rng; };
    uint32_t a=0,b=0;
    for (int i=0;i<200000;++i)
    {
        uint32_t x=next(), y=next();
        float side=fromBits(x), forward=fromBits(y);
        m.store(side,forward);
        if(std::isfinite(side)&&std::isfinite(forward)) { a=x;b=y; }
        auto v=m.load();
        assert(bits(v.side)==a && bits(v.forward)==b);
    }
    m.store(-0.f,0.f);
    assert(bits(m.load().side)==0x80000000 && bits(m.load().forward)==0);
    m.store(1.f,-1.f);
    std::atomic<bool> done{false};
    std::thread writer([&] {
        for(int i=0;i<200000;++i) m.store((i&1)?1.f:2.f,(i&1)?-1.f:-2.f);
        done=true;
    });
    int reads=0;
    do {
        auto v=m.load(); assert(v.side == -v.forward && (v.side==1.f || v.side==2.f)); ++reads;
    } while(!done.load());
    writer.join();
    std::printf("PASS exact float bits (200000 pairs), signed zero, invalid pairs, %d coherent concurrent reads\n",reads);
}

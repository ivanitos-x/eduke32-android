#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace portal_aperture
{
// Diagnostic horizontal footprint of a straight XY portal. Each set bit
// represents an entire closed angular cell, not a ray at its center.
constexpr unsigned horizontalBins=256;
struct HorizontalMask
{
    uint64_t words[horizontalBins/64]{};
    static HorizontalMask full()
    {
        HorizontalMask m;
        for(auto &w:m.words) w=UINT64_MAX;
        return m;
    }
    bool empty() const
    {
        for(auto w:words) if(w) return false;
        return true;
    }
    bool isFull() const
    {
        for(auto w:words) if(w!=UINT64_MAX) return false;
        return true;
    }
    void set(unsigned i) { words[(i&255u)>>6] |= uint64_t(1)<<(i&63u); }
    bool test(unsigned i) const { return (words[(i&255u)>>6]>>(i&63u))&1u; }
};

struct HorizontalPoint { int32_t x,y; };
struct HorizontalPortal { HorizontalPoint a,b; int next; bool oneWay; bool uncertain=false; };

inline HorizontalMask horizontalAperture(HorizontalPoint a, HorizontalPoint b, HorizontalPoint eye)
{
    constexpr double pi=3.14159265358979323846264338327950288;
    constexpr double tau=2.*pi;
    // Retain all legacy fail-open cases, including axis coincidences and
    // half-turn ambiguity. No new assumptions about masks/parallax or Z.
    auto oldBin=[&](HorizontalPoint p) {
        float const x=float(p.x)-float(eye.x),y=float(p.y)-float(eye.y);
        return int(std::floor(std::atan2(y,x)*float(32./pi)))&63;
    };
    int width=(oldBin(b)-oldBin(a))&63;
    if(width>32) width=64-width;
    if(width>=31 || a.x==eye.x || a.y==eye.y || b.x==eye.x || b.y==eye.y)
        return HorizontalMask::full();

    auto bearing=[&](HorizontalPoint p) {
        // Widen before subtraction; never overflow or round world positions
        // separately to float. A straight segment subtends its minor arc.
        double const dx=double(p.x)-double(eye.x),dy=double(p.y)-double(eye.y);
        double const angle=std::atan2(dy,dx);
        return angle<0.?angle+tau:angle;
    };
    double first=bearing(a),last=bearing(b);
    if(!std::isfinite(first)||!std::isfinite(last)) return HorizontalMask::full();
    double widthRad=last-first;
    if(widthRad<0.) widthRad+=tau;
    if(widthRad>pi){first=last;widthRad=tau-widthRad;}
    constexpr double margin=1.e-9;
    if(widthRad>=pi-margin) return HorizontalMask::full();
    // Expand both ends before quantization, including exact bin boundaries
    // on both sides. Wrapped arcs retain a second run around the seam.
    constexpr double scale=horizontalBins/tau;
    int const lo=int(std::floor((first-margin)*scale));
    int const hi=int(std::floor((first+widthRad+margin)*scale));
    HorizontalMask out;
    for(int i=lo;i<=hi;++i) out.set(unsigned(i));
    return out;
}

inline bool horizontalInclude(HorizontalMask &dst, HorizontalMask const &source, HorizontalMask const &gate)
{
    bool changed=false;
    for(unsigned i=0;i<horizontalBins/64;++i)
    {
        uint64_t const added=source.words[i]&gate.words[i]&~dst.words[i];
        dst.words[i]|=added; changed|=added!=0;
    }
    return changed;
}

// Bounded fixed-point propagation independent of rendering order. Range and
// portal callbacks expose existing map topology (or return false on invalid
// input). Unknown/uncertain edge angular shape uses full(), not closure.
// Scratch arrays are caller-owned; incomplete results are always fail-open.
template <typename Range,typename Portal,typename WithinBudget>
bool propagateHorizontal(std::size_t count,std::size_t start,std::size_t wallCount,
    std::size_t budget,HorizontalPoint eye,HorizontalMask *visible,uint8_t *queued,
    std::size_t *queue,Range range,Portal portal,WithinBudget withinBudget,
    std::size_t &checks)
{
    checks=0;
    auto fail=[&](){
        if(visible) for(std::size_t s=0;s<count;++s)visible[s]=HorizontalMask::full();
        return false;
    };
    if(!count||start>=count||!visible||!queued||!queue) return fail();
    for(std::size_t s=0;s<count;++s){visible[s]={};queued[s]=0;}
    std::size_t head=0,tail=count>1?1:0,pending=1;
    queue[0]=start;queued[start]=1;visible[start]=HorizontalMask::full();
    while(pending)
    {
        auto const current=queue[head];if(++head==count)head=0;
        --pending;queued[current]=0;
        std::size_t first=0,end=0;
        if(!range(current,first,end)||first>end||end>wallCount)return fail();
        for(std::size_t i=first;i<end;++i)
        {
            if(!budget||((checks&31u)==0&&!withinBudget()))return fail();
            --budget;++checks;
            HorizontalPortal edge{};
            if(!portal(current,i,edge))return fail();
            if(edge.next<0)continue;
            if(std::size_t(edge.next)>=count)return fail();
            if(edge.oneWay||visible[edge.next].isFull())continue;
            HorizontalMask const gate=edge.uncertain?HorizontalMask::full():horizontalAperture(edge.a,edge.b,eye);
            if(horizontalInclude(visible[edge.next],visible[current],gate)&&!queued[edge.next])
            {
                if(pending==count)return fail();
                queued[edge.next]=1;queue[tail]=std::size_t(edge.next);
                if(++tail==count)tail=0;
                ++pending;
            }
        }
    }
    return true;
}
} // namespace portal_aperture

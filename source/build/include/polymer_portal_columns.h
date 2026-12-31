#pragma once

#include "polymer_portal_aperture.h"
#include <algorithm>

namespace portal_aperture
{
// Classic-style vertical aperture per screen strip, NOT global umost/dmost:
// Polymer visits sectors in graph order, so history must be unioned per sector.
constexpr int columnCount=32, yUnits=2048;
struct Span
{
    // Store coordinates plus one: all-zero is empty, so large scratch arrays stay in BSS.
    uint16_t lo=0,hi=0;
    bool empty() const { return !lo || lo>hi; }
};
struct Columns
{
    Span strip[columnCount]{};
    bool isEmpty() const
    {
        for (auto const &s:strip) if (!s.empty()) return false;
        return true;
    }
    static Columns full()
    {
        Columns c;
        for (auto &s:c.strip) s={1,yUnits+1};
        return c;
    }
};
inline Span outward(double lo,double hi)
{
    if (lo>hi || lo>1. || hi< -1.) return {};
    lo=std::max(-1.,lo); hi=std::min(1.,hi);
    return {uint16_t(1+std::floor((lo+1.)*(yUnits/2.))),
            uint16_t(1+std::ceil((hi+1.)*(yUnits/2.)))};
}
inline Columns rectangle(Bounds b)
{
    if (!b.finite()) return Columns::full();
    Columns out;
    if(b.isEmpty()) return out;
    for(int i=0;i<columnCount;++i)
    {
        double const l=-1.+2.*i/columnCount,r=-1.+2.*(i+1)/columnCount;
        if (b.left<=r && b.right>=l) out.strip[i]=outward(b.bottom,b.top);
    }
    return out;
}
struct ScreenPoint { double x,y; };
// With positive w the projected convex hull is contained by the convex hull
// of the four outward interval boxes. The extrema within a closed strip are
// either vertices inside it or intersections of its vertical boundaries with
// hull edges. Enumerating all vertex pairs includes ALL hull edges without
// dependence on ordering or convexity of the input quad.
inline Columns projectColumns(ClipPoint const (&corners)[4], double margin=.004)
{
    ScreenPoint v[16];
    constexpr double inf=std::numeric_limits<double>::infinity();
    if (!std::isfinite(margin)||margin<0.) return Columns::full();
    auto fallback=[&](){return rectangle(project(corners,4,margin));};
    for(int i=0;i<4;++i)
    {
        auto const p=corners[i];
        if (!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||
            !std::isfinite(p.w)||!std::isfinite(p.error)||p.error<0.) return Columns::full();
        double const w0=std::nextafter(p.w-p.error,-inf),w1=std::nextafter(p.w+p.error,inf);
        double const z0=std::nextafter(p.z-p.error,-inf);
        if (!(w0>0.)||!(z0> -w0)||!std::isfinite(w1)) return Columns::full();
        auto range=[&](double x,double &lo,double &hi){
            double const a=std::nextafter(x-p.error,-inf),b=std::nextafter(x+p.error,inf);
            lo=std::nextafter(std::min(a/w0,a/w1)-margin,-inf);
            hi=std::nextafter(std::max(b/w0,b/w1)+margin,inf);
        };
        double l,r,b,t; range(p.x,l,r); range(p.y,b,t);
        // Extreme coordinates amplify interpolation error. Preserve the
        // rectangle bound rather than attempt a narrow subcolumn.
        if (!std::isfinite(l)||!std::isfinite(r)||!std::isfinite(b)||!std::isfinite(t)||
            std::max({std::abs(l),std::abs(r),std::abs(b),std::abs(t)})>16.) return fallback();
        v[4*i]={l,b}; v[4*i+1]={l,t}; v[4*i+2]={r,b}; v[4*i+3]={r,t};
    }
    Columns out;
    // Expand strip boundaries and Y extrema by a conservative double
    // arithmetic cushion. Nearly vertical chords instead contribute both
    // endpoints' Y extrema (no division by a tiny distance).
    constexpr double epsilon=0.00001;
    for(int c=0;c<columnCount;++c)
    {
        double const l=-1.+2.*c/columnCount-epsilon,r=-1.+2.*(c+1)/columnCount+epsilon;
        double lo=inf,hi=-inf;
        auto add=[&](double y){lo=std::min(lo,y);hi=std::max(hi,y);};
        for(auto const &p:v) if(p.x>=l && p.x<=r) add(p.y);
        for(int i=0;i<16;++i) for(int j=i+1;j<16;++j)
        {
            auto const a=v[i],b=v[j];
            double const xmin=std::min(a.x,b.x),xmax=std::max(a.x,b.x);
            if(xmin>r||xmax<l) continue;
            double const dx=b.x-a.x;
            if(std::abs(dx)<epsilon){add(a.y);add(b.y);continue;}
            if(xmin<=l && l<=xmax) add(a.y+(b.y-a.y)*((l-a.x)/dx));
            if(xmin<=r && r<=xmax) add(a.y+(b.y-a.y)*((r-a.x)/dx));
        }
        if(lo<=hi) out.strip[c]=outward(lo-epsilon,hi+epsilon);
    }
    // Every strip must itself remain inside the existing conservative
    // rectangle's quantized envelope; intersection is safe since both
    // independent bounds enclose all rays (strip computations above expand).
    auto const rect=fallback();
    for(int c=0;c<columnCount;++c)
    {
        auto &s=out.strip[c]; auto const t=rect.strip[c];
        if(s.empty()||t.empty()) s={};
        else {s.lo=std::max(s.lo,t.lo);s.hi=std::min(s.hi,t.hi);}
    }
    return out;
}
struct ColumnEdge { std::size_t next; Columns aperture; };
inline bool intersectUnion(Columns &dst,Columns const &src,Columns const &gate)
{
    bool changed=false;
    for(int i=0;i<columnCount;++i)
    {
        Span const a=src.strip[i],b=gate.strip[i];
        if(a.empty()||b.empty()) continue;
        Span const p{std::max(a.lo,b.lo),std::min(a.hi,b.hi)};
        if(p.empty()) continue;
        Span &d=dst.strip[i];
        if(d.empty()){d=p;changed=true;}
        else if(p.lo<d.lo||p.hi>d.hi)
        {d.lo=std::min(d.lo,p.lo);d.hi=std::max(d.hi,p.hi);changed=true;}
    }
    return changed;
}
inline bool propagateColumns(std::size_t count,std::size_t start,
        std::size_t const *offsets,ColumnEdge const *edges,std::size_t edgeCount,
        std::size_t budget,Columns *visible,uint8_t *queued,std::size_t *queue)
{
    auto fail=[&](){if(visible) for(std::size_t s=0;s<count;++s) visible[s]=Columns::full();return false;};
    if(!count||start>=count||!offsets||(edgeCount&&!edges)||!visible||!queued||!queue||
       offsets[0]!=0||offsets[count]!=edgeCount) return fail();
    for(std::size_t s=0;s<count;++s)
    {
        if(offsets[s]>offsets[s+1]||offsets[s+1]>edgeCount) return fail();
        visible[s]={};queued[s]=0;
    }
    for(std::size_t i=0;i<edgeCount;++i) if(edges[i].next>=count) return fail();
    std::size_t head=0,tail=count>1?1:0,pending=1;
    queue[0]=start;queued[start]=1;visible[start]=Columns::full();
    while(pending)
    {
        std::size_t const cur=queue[head];
        if(++head==count)head=0;
        --pending;queued[cur]=0;
        for(std::size_t i=offsets[cur];i<offsets[cur+1];++i)
        {
            if(!budget)return fail();
            --budget;
            auto const &e=edges[i];
            if(intersectUnion(visible[e.next],visible[cur],e.aperture)&&!queued[e.next])
            {
                if(pending==count)return fail();
                queued[e.next]=1;queue[tail]=e.next;
                if(++tail==count)tail=0;
                ++pending;
            }
        }
    }
    return true;
}
} // namespace portal_aperture

#include "polymer_portal_aperture.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

using namespace portal_aperture;

static bool same(Bounds a, Bounds b)
{
    return a.left == b.left && a.bottom == b.bottom &&
           a.right == b.right && a.top == b.top;
}

static std::size_t checkGraph(const std::vector<std::size_t>& offsets,
                              const std::vector<Edge>& edges,
                              std::size_t start)
{
    std::size_t const n = offsets.size()-1;
    std::vector<Bounds> out(n);
    std::vector<std::uint8_t> queued(n);
    std::vector<std::size_t> queue(n);
    assert(propagate(n,start,offsets.data(),edges.data(),edges.size(),
                     1000000,out.data(),queued.data(),queue.data()));
    // Independent oracle: fixed point of literal per-sample graph traversal.
    // Every ray that can traverse all apertures must be inside the output.
    std::size_t samples=0;
    for (int y=0; y<=16; ++y)
        for (int x=0; x<=16; ++x)
        {
            double const sx=x/8.-1., sy=y/8.-1.;
            std::vector<bool> reached(n);
            reached[start]=true;
            bool changed=true;
            while (changed)
            {
                changed=false;
                for (std::size_t s=0; s<n; ++s) if (reached[s])
                    for (std::size_t e=offsets[s]; e<offsets[s+1]; ++e)
                    {
                        Edge const &edge=edges[e];
                        if (!reached[edge.next] &&
                            (!edge.aperture.finite() || edge.aperture.contains(sx,sy)))
                        {
                            reached[edge.next]=true;
                            changed=true;
                        }
                    }
            }
            for (std::size_t s=0; s<n; ++s)
                if (reached[s]) assert(out[s].contains(sx,sy));
            ++samples;
        }
    return samples;
}

int main()
{
    std::mt19937 rng(0x170309);
    auto rand = [&](double a,double b) {
        return a + (b-a)*double(rng())/double(rng.max());
    };
    double const nan=std::numeric_limits<double>::quiet_NaN();
    ClipPoint cv[4]={{-.5,-.5,0.,1.,0.},{.5,-.5,0.,1.,0.},
                    {.5,.5,0.,1.,0.},{-.5,.5,0.,1.,0.}};
    assert(project(cv,4,0.).contains(.5,.5));
    cv[0].w=0.; assert(same(project(cv,4,0.),Bounds::full()));
    cv[0].w=1.; cv[0].z=-1.; assert(same(project(cv,4,0.),Bounds::full()));
    cv[0].z=0.; cv[0].x=nan; assert(same(project(cv,4,0.),Bounds::full()));
    cv[0].x=-.5; cv[0].error=2.; assert(same(project(cv,4,0.),Bounds::full()));
    cv[0].error=0.;
    for (auto& c:cv) c.x+=3.;
    assert(project(cv,4,0.).isEmpty());
    assert(same(project(cv,0,0.),Bounds::full()));
    assert(same(project(cv,4,-1.),Bounds::full()));
    assert(same(project(cv,4,nan),Bounds::full()));

    std::size_t geometrySamples=0;
    // Vary homogeneous depth, random convex combinations and uncertainty
    // (including positive/negative per-coordinate perturbations).
    for (int k=0;k<10000;++k)
    {
        for (auto& c:cv)
        {
            c.w=rand(0.01,1000.);
            c.x=rand(-3.,3.)*c.w;
            c.y=rand(-3.,3.)*c.w;
            c.z=rand(-.8,3.)*c.w;
            c.error=c.w*rand(0.,.05);
        }
        Bounds const out=project(cv,4,.00001);
        for (int sample=0; sample<12; ++sample)
        {
            double x=0.,y=0.,w=0.;
            for (auto const& c:cv)
            {
                double const factor=rand(0.,1.);
                x+=factor*(c.x+rand(-c.error,c.error));
                y+=factor*(c.y+rand(-c.error,c.error));
                w+=factor*(c.w+rand(-c.error,c.error));
            }
            x/=w; y/=w;
            if (Bounds::full().contains(x,y)) assert(out.contains(x,y));
            ++geometrySamples;
        }
    }

    // Disjoint vertical portals: 64-bin horizontal masks alone admit 2.
    // Both are in camera frustum; there is no common vertical ray through 1.
    std::size_t offsets[]={0,1,2,2};
    Edge edges[]={{1, {-.9,-.9,.9,-.1}},
                  {2, {-.9,.1,.9,.9}}};
    Bounds out[3]; std::uint8_t queued[3]; std::size_t queue[3];
    assert(propagate(3,0,offsets,edges,2,100,out,queued,queue));
    assert(!out[1].isEmpty() && out[2].isEmpty());
    // Touching portals conservatively permit the zero-height boundary.
    edges[1].aperture.bottom=-.1;
    assert(propagate(3,0,offsets,edges,2,100,out,queued,queue));
    assert(out[2].contains(0.,-.1));
    // Incomplete traversal must return full all sectors, not partial output.
    assert(!propagate(3,0,offsets,edges,2,1,out,queued,queue));
    for (auto b:out) assert(same(b,Bounds::full()));
    edges[0].next=99;
    assert(!propagate(3,0,offsets,edges,2,100,out,queued,queue));
    for (auto b:out) assert(same(b,Bounds::full()));
    edges[0].next=1;
    edges[0].aperture={nan,0.,1.,1.};
    assert(propagate(3,0,offsets,edges,2,100,out,queued,queue));
    assert(same(out[1],Bounds::full()));

    // Room 1 processed high first; room 2 later admits a low opening.
    // Room 3 needs the expanded low route.
    std::size_t twoOffsets[]={0,2,3,4,4};
    Edge twoRoutes[]={{1,{-1.,.2,1.,.8}}, {2,{-1.,-.8,1.,-.2}},
                      {3,{-1.,-.9,1.,-.1}}, {1,Bounds::full()}};
    Bounds twoOut[4]; std::uint8_t twoQueued[4]; std::size_t twoQueue[4];
    assert(propagate(4,0,twoOffsets,twoRoutes,4,100,twoOut,twoQueued,twoQueue));
    assert(twoOut[3].contains(0.,-.5));
    assert(!propagate(4,0,twoOffsets,twoRoutes,4,3,twoOut,twoQueued,twoQueue));
    for (auto b:twoOut) assert(same(b,Bounds::full()));

    std::size_t rays=0;
    // Cycle, disjoint paths, diamond widening and back-propagation.
    rays+=checkGraph({0,2,4,5,6,7},
                     {{1,{-1,-1,-.5,1}},{2,{.5,-1,1,1}},
                      {3,Bounds::full()},{4,{-1,-1,-.8,1}},
                      {3,Bounds::full()},
                      {4,{.5,-1,1,1}},{1,Bounds::full()}},0);
    // Random directed graphs with cycles, empty edges, tangent boundaries
    // and out-of-viewport aperture rectangles, checked against the oracle.
    for(int k=0;k<1200;++k)
    {
        std::size_t n=1+rng()%12;
        std::vector<std::size_t> off(n+1);
        std::vector<Edge> ed;
        for (std::size_t s=0; s<n; ++s)
        {
            off[s]=ed.size();
            int const degree=int(rng()%5);
            for (int i=0;i<degree;++i)
            {
                double a=(int(rng()%23)-11)/8.;
                double b=(int(rng()%23)-11)/8.;
                double c=(int(rng()%23)-11)/8.;
                double d=(int(rng()%23)-11)/8.;
                Bounds aperture={lower(a,b),lower(c,d),upper(a,b),upper(c,d)};
                if(rng()%11==0) aperture=Bounds::empty();
                if(rng()%17==0) aperture=Bounds::full();
                ed.push_back({rng()%n,aperture});
            }
        }
        off[n]=ed.size();
        rays+=checkGraph(off,ed,rng()%n);
    }
    std::printf("PASS: %zu geometry samples; %zu graph-ray samples; fail-open, tangent, vertical disjoint aperture cases\n",geometrySamples,rays);
}

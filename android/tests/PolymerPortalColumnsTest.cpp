#include "polymer_portal_columns.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace portal_aperture;
int main()
{
    std::mt19937 rng(321);
    std::uniform_real_distribution<double> xy(-2.,2.),unit(0.,1.),w(.4,4.);
    auto const startTime=std::chrono::steady_clock::now();
    unsigned long long tested=0, stripsTighter=0;
    for(int f=0;f<3000;++f)
    {
        ClipPoint q[4];
        for(auto &p:q) p={xy(rng),xy(rng),0.,w(rng),.0001};
        auto const col=projectColumns(q);
        auto const rect=rectangle(project(q,4,.004));
        for(int c=0;c<columnCount;++c)
        {
            auto const a=col.strip[c],b=rect.strip[c];
            assert(a.empty()||(!b.empty()&&a.lo>=b.lo&&a.hi<=b.hi));
            stripsTighter+=(!b.empty()&&(a.empty()||a.lo>b.lo||a.hi<b.hi));
        }
        for(int n=0;n<256;++n)
        {
            // Exact positive convex combinations in homogeneous coordinates,
            // including independently perturbed clip coordinates.
            double x=0,y=0,z=0;
            for(auto const &p:q)
            {
                double const a=unit(rng);
                x+=a*(p.x+(unit(rng)*2.-1.)*p.error);
                y+=a*(p.y+(unit(rng)*2.-1.)*p.error);
                z+=a*(p.w+(unit(rng)*2.-1.)*p.error);
            }
            if(z<=0.) continue;
            x/=z;y/=z;
            if(x< -1.||x>1.||y< -1.||y>1.) continue;
            int const c=std::min(columnCount-1,int((x+1.)*columnCount/2.));
            Span const a=col.strip[c];
            double const yy=1+(y+1.)*yUnits/2.;
            assert(!a.empty()&&yy>=a.lo&&yy<=a.hi);++tested;
        }
    }
    ClipPoint near[4]={{0,0,-1.01,1,0},{1,0,0,1,0},{1,1,0,1,0},{0,1,0,1,0}};
    for(auto s:projectColumns(near).strip) assert(s.lo==1&&s.hi==yUnits+1);
    near[0].x=std::numeric_limits<double>::quiet_NaN();
    for(auto s:projectColumns(near).strip) assert(s.lo==1&&s.hi==yUnits+1);
    assert(rectangle({0,0,0,0}).strip[15].lo==1025);
    assert(rectangle({0,0,0,0}).strip[16].lo==1025);

    // Independent bitset oracle: propagate exact sample rays at discrete
    // strip centers and all 2049 quantized Y values; interval hulls may admit
    // extra paths but cannot exclude any exact sample.
    int constexpr N=8;
    for(int f=0;f<120;++f)
    {
        size_t off[N+1]{},queue[N];uint8_t queued[N]{};
        Columns v[N];std::vector<ColumnEdge> e;
        for(int s=0;s<N;++s)
        {
            off[s]=e.size();
            for(int k=0;k<3;++k)
            {
                double a=xy(rng)/2,b=xy(rng)/2,c=xy(rng)/2,d=xy(rng)/2;
                e.push_back({rng()%N,rectangle({std::min(a,b),std::min(c,d),std::max(a,b),std::max(c,d)})});
            }
        }
        off[N]=e.size();
        assert(propagateColumns(N,0,off,e.data(),e.size(),10000,v,queued,queue));
        for(int c=0;c<columnCount;++c) for(int y=0;y<=yUnits;y+=17)
        {
            bool reach[N]{};reach[0]=true;bool change=true;
            while(change)
            {
                change=false;
                for(int s=0;s<N;++s) if(reach[s])
                    for(size_t i=off[s];i<off[s+1];++i)
                    {
                        auto const a=e[i].aperture.strip[c];
                        if(!reach[e[i].next]&&!a.empty()&&y+1>=a.lo&&y+1<=a.hi)
                        {reach[e[i].next]=true;change=true;}
                    }
            }
            for(int s=0;s<N;++s) if(reach[s])
            {auto a=v[s].strip[c];assert(!a.empty()&&y+1>=a.lo&&y+1<=a.hi);}
        }
        assert(!propagateColumns(N,0,off,e.data(),e.size(),0,v,queued,queue));
        for(auto const &cols:v) for(auto a:cols.strip) assert(a.lo==1&&a.hi==yUnits+1);
    }
    // Two disjoint horizontal paths: rectangular union falsely bridges the
    // center slit; per-column union cannot. The second branch arrives late.
    size_t off[]={0,2,3,4,5,5},q[5]; uint8_t queued[5];
    Bounds l={-1,-1,-.2,1},r={.2,-1,1,1},m={-.1,-1,.1,1};
    Edge e[]={{1,l},{2,r},{3,l},{3,r},{4,m}};
    ColumnEdge ce[5];for(int i=0;i<5;++i)ce[i]={e[i].next,rectangle(e[i].aperture)};
    Bounds rect[5];Columns col[5];
    assert(propagate(5,0,off,e,5,100,rect,queued,q));
    assert(propagateColumns(5,0,off,ce,5,100,col,queued,q));
    assert(!rect[4].isEmpty()&&col[4].isEmpty());
    ce[4].next=5;
    assert(!propagateColumns(5,0,off,ce,5,100,col,queued,q));
    for(auto const &v:col)for(auto a:v.strip)assert(a.lo==1&&a.hi==yUnits+1);
    std::printf("PASS %llu projected convex samples, %llu tighter strips, 120 graph oracles, split slit/reconvergence, invalid/near/budget fallbacks; %lldms\n",
      tested,stripsTighter,(long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-startTime).count());
}

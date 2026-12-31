#include "polymer_portal_horizontal.h"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <queue>
#include <string>
#include <vector>

using namespace portal_aperture;
static constexpr double tau=6.283185307179586476925286766559;
struct Graph
{
    std::vector<size_t> off;
    std::vector<HorizontalPortal> walls;
};
static bool rayCrosses(HorizontalPortal e,HorizontalPoint eye,double theta)
{
    // Independent direct ray/segment cross-product intersection, including
    // tangent/collinear contact. No atan2 interval or bin reasoning here.
    double const dx=std::cos(theta),dy=std::sin(theta);
    double const ax=double(e.a.x)-eye.x,ay=double(e.a.y)-eye.y;
    double const bx=double(e.b.x)-eye.x,by=double(e.b.y)-eye.y;
    double const sx=bx-ax,sy=by-ay,den=dx*sy-dy*sx;
    double const err=1.e-9*std::max(1.,std::abs(ax)+std::abs(ay)+std::abs(bx)+std::abs(by));
    if(std::abs(den)<=err)
        return std::abs(ax*dy-ay*dx)<=err&&std::abs(bx*dy-by*dx)<=err&&
               std::max(ax*dx+ay*dy,bx*dx+by*dy)>=-err;
    double const t=(ax*sy-ay*sx)/den,u=(ax*dy-ay*dx)/den;
    return t>=-err&&u>=-1.e-9&&u<=1.+1.e-9;
}
static std::vector<uint8_t> oracle(Graph const &g,size_t start,HorizontalPoint eye,double angle)
{
    std::vector<uint8_t> visible(g.off.size()-1);std::queue<size_t> q;
    q.push(start);visible[start]=1;
    while(!q.empty())
    {
        size_t const s=q.front();q.pop();
        for(size_t i=g.off[s];i<g.off[s+1];++i)
        {
            auto const e=g.walls[i];
            if(e.next<0||e.oneWay||visible[size_t(e.next)]||!rayCrosses(e,eye,angle))continue;
            visible[size_t(e.next)]=1;q.push(size_t(e.next));
        }
    }
    return visible;
}
static bool run(Graph const &g,size_t start,HorizontalPoint eye,std::vector<HorizontalMask> &out,
                size_t budget,size_t &checks,bool time=true)
{
    size_t const n=g.off.size()-1;
    std::vector<uint8_t> queued(n);std::vector<size_t> queue(n);
    auto range=[&](size_t s,size_t &first,size_t &end){first=g.off[s];end=g.off[s+1];return true;};
    auto portal=[&](size_t,size_t w,HorizontalPortal &e){e=g.walls[w];return true;};
    return propagateHorizontal(n,start,g.walls.size(),budget,eye,out.data(),queued.data(),queue.data(),
                               range,portal,[&](){return time;},checks);
}
static uint64_t legacyGate(HorizontalPortal e,HorizontalPoint eye)
{
    auto bin=[&](HorizontalPoint p){
        float const x=float(p.x)-float(eye.x),y=float(p.y)-float(eye.y);
        return int(std::floor(std::atan2(y,x)*float(64./tau)))&63;
    };
    int first=bin(e.a),last=bin(e.b),width=(last-first)&63;
    if(width>32){first=last;width=64-width;}
    if(width>=31||e.a.x==eye.x||e.a.y==eye.y||e.b.x==eye.x||e.b.y==eye.y)return UINT64_MAX;
    uint64_t out=0;
    for(int i=0;i<=width+2;++i)out|=uint64_t(1)<<((first-1+i)&63);
    return out;
}
static std::vector<uint64_t> oldGraph(Graph const &g,size_t start,HorizontalPoint eye,size_t &checks)
{
    std::vector<uint64_t> v(g.off.size()-1);std::vector<uint8_t> queued(v.size());std::queue<size_t> q;
    v[start]=UINT64_MAX;q.push(start);queued[start]=1;checks=0;
    while(!q.empty())
    {
        size_t const s=q.front();q.pop();queued[s]=0;
        for(size_t i=g.off[s];i<g.off[s+1];++i)
        {
            assert(++checks<=g.walls.size()*3);
            auto const e=g.walls[i];if(e.next<0||e.oneWay||v[size_t(e.next)]==UINT64_MAX)continue;
            auto const add=v[s]&legacyGate(e,eye)&~v[size_t(e.next)];
            if(!add)continue;
            v[size_t(e.next)]|=add;
            if(!queued[size_t(e.next)]){queued[size_t(e.next)]=1;q.push(size_t(e.next));}
        }
    }
    return v;
}
static unsigned visibleCount(std::vector<HorizontalMask> const &v)
{
    return unsigned(std::count_if(v.begin(),v.end(),[](auto const &m){return !m.empty();}));
}
static uint64_t check(Graph const &g,size_t start,HorizontalPoint eye,double yaw)
{
    size_t oldChecks=0,checks=0;
    auto const old=oldGraph(g,start,eye,oldChecks);
    std::vector<HorizontalMask> actual(old.size());
    assert(run(g,start,eye,actual,g.walls.size()*3,checks));
    std::vector<double> angles{0.,tau};
    auto add=[&](HorizontalPoint p){
        double a=std::atan2(double(p.y)-eye.y,double(p.x)-eye.x);
        if(a<0.)a+=tau;
        angles.push_back(a);
    };
    for(auto const &e:g.walls)if(e.next>=0&&!e.oneWay){add(e.a);add(e.b);}
    // Partition at all portal endpoint bearings AND all candidate bin
    // boundaries. A ray graph does not change inside an open cell.
    for(unsigned i=0;i<=horizontalBins;++i)angles.push_back(i*tau/horizontalBins);
    std::sort(angles.begin(),angles.end());angles.erase(std::unique(angles.begin(),angles.end()),angles.end());
    uint64_t reached=0,rays=0;
    std::vector<uint8_t> exact(old.size());
    for(size_t j=0;j+1<angles.size();++j)
        for(double theta:{angles[j],(angles[j]+angles[j+1])*.5})
        {
            auto const v=oracle(g,start,eye,theta);++rays;
            unsigned const bin=unsigned(std::floor(theta*horizontalBins/tau))&255u;
            for(size_t i=0;i<v.size();++i)if(v[i])
            {
                ++reached;exact[i]=1;
                assert(actual[i].test(bin));
                assert(old[i]&(uint64_t(1)<<(unsigned(std::floor(theta*64/tau))&63u)));
            }
        }
    unsigned oldView=0,newView=0;
    for(size_t s=0;s<old.size();++s)
    {
        bool o=false,n=false;
        for(unsigned j=0;j<64;++j)
        {
            double const a=(j+.5)*360./64.,d=std::fmod(a-yaw+540.,360.)-180.;
            if(std::abs(d)<=55.+180./64.)o|=(old[s]&(uint64_t(1)<<j))!=0;
        }
        for(unsigned j=0;j<horizontalBins;++j)
        {
            double const a=(j+.5)*360./horizontalBins,d=std::fmod(a-yaw+540.,360.)-180.;
            if(std::abs(d)<=55.+180./horizontalBins)n|=actual[s].test(j);
        }
        oldView+=o;newView+=n;
    }
    std::printf("pose %zu (%d,%d): old/fine/exact all360=%zu/%u/%zu approx-view=%u/%u checks=%zu/%zu rays=%llu reached=%llu\n",
        start,eye.x,eye.y,size_t(std::count_if(old.begin(),old.end(),[](uint64_t m){return m!=0;})),visibleCount(actual),
        size_t(std::count(exact.begin(),exact.end(),uint8_t(1))),oldView,newView,oldChecks,checks,
        static_cast<unsigned long long>(rays),static_cast<unsigned long long>(reached));
    assert(!run(g,start,eye,actual,0,checks));
    for(auto const &m:actual)assert(m.isFull());
    assert(!run(g,start,eye,actual,g.walls.size()*3,checks,false));
    for(auto const &m:actual)assert(m.isFull());
    return reached;
}
static Graph synthetic()
{
    auto p=[](double a){return HorizontalPoint{int32_t(std::lround(10000.*std::cos(a*tau/360.))),int32_t(std::lround(10000.*std::sin(a*tau/360.)))};};
    auto e=[&](int dest,double a,double b){return HorizontalPortal{p(a),p(b),dest,false};};
    Graph g;
    g.off={0,2,3,4,7,8,8,8,8};
    g.walls={e(1,350,10),e(2,80,100),e(3,350,10),e(4,80,100),e(5,90,94),e(6,40,50),e(7,355,5),e(3,80,100)};
    return g;
}
static uint16_t le16(std::vector<uint8_t> const &b,size_t p)
{assert(p+2<=b.size());return uint16_t(b[p]|(uint16_t(b[p+1])<<8));}
static uint32_t le32(std::vector<uint8_t> const &b,size_t p)
{assert(p+4<=b.size());return uint32_t(b[p])|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);}
static Graph loadTaylorTown(char const *path)
{
    // Optional authorized local fixture; read only. The game archive or map
    // is never generated, copied, modified, bundled, or required by unit test.
    std::ifstream f(path,std::ios::binary);assert(f);
    std::vector<uint8_t> header(16);f.read(reinterpret_cast<char *>(header.data()),16);
    assert(std::string(reinterpret_cast<char const *>(header.data()),12)=="KenSilverman");
    size_t const n=le32(header,12);assert(n<100000);
    std::vector<uint8_t> list(n*16);f.read(reinterpret_cast<char *>(list.data()),std::streamsize(list.size()));assert(f);
    size_t offset=16+n*16;std::vector<uint8_t> d;
    for(size_t i=0;i<n;++i)
    {
        auto const p=i*16;uint32_t const len=le32(list,p+12);
        std::string name(reinterpret_cast<char const *>(list.data()+p),12);auto const zero=name.find('\0');if(zero!=std::string::npos)name.resize(zero);
        for(auto &c:name)if(c>='a'&&c<='z')c=char(c-'a'+'A');
        if(name=="E1L1.MAP"){d.resize(len);f.seekg(std::streamoff(offset));f.read(reinterpret_cast<char *>(d.data()),len);assert(f);break;}
        offset+=len;
    }
    assert(!d.empty()&&le32(d,0)==7);
    size_t const ns=le16(d,20),wo=24+ns*40,nw=le16(d,wo-2);
    Graph g;g.off.resize(ns+1);g.walls.resize(nw);
    for(size_t s=0;s<ns;++s)
    {
        g.off[s]=le16(d,22+s*40);
        assert(g.off[s]+le16(d,24+s*40)<=nw);
        if(s)assert(g.off[s]==g.off[s-1]+le16(d,24+(s-1)*40));
    }
    g.off[ns]=nw;
    for(size_t w=0;w<nw;++w)
    {
        size_t const p=wo+32*w,q=wo+32*le16(d,p+8);assert(q<wo+32*nw);
        g.walls[w]={{int32_t(le32(d,p)),int32_t(le32(d,p+4))},
                    {int32_t(le32(d,q)),int32_t(le32(d,q+4))},
                    int16_t(le16(d,p+12)),(le16(d,p+14)&32)!=0};
    }
    unsigned uncertain=0;
    for(size_t sn=0;sn<ns;++sn)
        for(size_t wi=g.off[sn];wi<g.off[sn+1];++wi)
        {
            auto &e=g.walls[wi];if(e.next<0)continue;
            size_t const next=size_t(e.next),rev=le16(d,wo+32*wi+10);
            assert(next<ns&&rev>=g.off[next]&&rev<g.off[next+1]);
            auto const &r=g.walls[rev];
            e.uncertain=le16(d,wo+32*rev+10)!=wi||r.next!=int(sn)||
                r.a.x!=e.b.x||r.a.y!=e.b.y||r.b.x!=e.a.x||r.b.y!=e.a.y;
            uncertain+=e.uncertain;
        }
    std::printf("Validated portal fixture; uncertain reciprocal directed edges=%u (kept FULL)\n",uncertain);
    return g;
}
int main(int argc,char **argv)
{
    auto const syntheticGraph=synthetic();check(syntheticGraph,0,{0,0},0.);
    std::vector<HorizontalMask> result(8);
    size_t checks=0;assert(run(syntheticGraph,0,{0,0},result,100,checks));
    assert(!result[5].empty()&&result[6].empty()&&!result[7].empty());
    auto malformed=syntheticGraph;malformed.walls[0].next=99;
    assert(!run(malformed,0,{0,0},result,100,checks));
    for(auto const &m:result)assert(m.isFull());
    assert(horizontalAperture({0,5},{4,9},{0,0}).isFull());
    auto unknown=syntheticGraph;unknown.walls[0].uncertain=true;
    assert(run(unknown,0,{0,0},result,100,checks)&&result[1].isFull());
    std::puts("PASS late reconvergence, split path, wrap, axis, malformed/budget/time fail-open");
    if(argc>1)
    {
        auto const g=loadTaylorTown(argv[1]);auto const tick=std::chrono::steady_clock::now();
        uint64_t total=0;
        total+=check(g,50,{25376,-38336},125.);
        total+=check(g,50,{24000,-38320},125.);
        total+=check(g,50,{25440,-38336},125.);
        total+=check(g,647,{26880,-4096},270.);
        total+=check(g,518,{-19334,25853},1045.*360./2048.);
        std::printf("PASS authorized Taylor Town fixture, %llu reachable sector-ray pairs, %lldms\n",
            static_cast<unsigned long long>(total),static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-tick).count()));
    }
}

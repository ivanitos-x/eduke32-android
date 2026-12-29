"""Replay exact original graph loop against common core using synthetic maps."""
import hashlib, pathlib, subprocess, tempfile, sys
root=pathlib.Path(__file__).resolve().parents[2]
src=subprocess.check_output(['git','-C',str(root),'show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/engine.cpp'],text=True)
a=src.index('void calc_sector_reachability(void)')
b=src.index('static int32_t engineFinishLoadBoard',a)
body=src[a:b]
assert hashlib.sha256(body.encode()).hexdigest()=='7a3dde79bd2acfe624cf4098fcba0353855493cdc4f53cf58298d089aa03a51c'
loop=body[body.index('    for (int sectnum=0; sectnum<numsectors; sectnum++)'):body.rindex('\n}')]
prefix=r"""
#include "android_sector_graph.h"
#include <vector>
#include <random>
#include <algorithm>
#include <chrono>
#include <cassert>
#include <cstring>
#include <cstdio>
#include <array>
struct Sector { int16_t wallptr,wallnum; char pad[36]; };
struct Wall { char pad[12]; int16_t nextsector; char end[18]; };
using usectorptr_t=Sector const*;
using uwallptr_t=Wall const*;
static Sector* sector;
static Wall* wall;
static int16_t (*yax)[2];
static int numsectors;
static uint8_t* reachablesectors;
static int16_t* wallsect;
static bool yaxEnabled;
#define Bassert assert
#define Bmemcpy memcpy
#define YAX_ENABLE 1
#define YAX_CEILING 0
#define YAX_FLOOR 1
size_t getreachabilitybitmapsegmentsize(){return (numsectors+7)>>3;}
uint8_t* getreachabilitybitmap(int i){return reachablesectors+i*getreachabilitybitmapsegmentsize();}
inline bool bitmap_test(uint8_t const* p,int n){return (p[n>>3]&(1u<<(n&7)))!=0;}
inline void bitmap_set(uint8_t* p,int n){p[n>>3]|=1u<<(n&7);}
void bfirst_search_init(int16_t* q,uint8_t* p,int16_t* n,int max,int elt){memset(p,0,(max+7)>>3);q[0]=elt;bitmap_set(p,elt);*n=1;}
void bfirst_search_try(int16_t* q,uint8_t* p,int16_t* n,int elt){if(!bitmap_test(p,elt)){bitmap_set(p,elt);q[(*n)++]=elt;}}
int16_t yax_vnextsec(int16_t j,int16_t cf){if(!yaxEnabled)return -1;int n=yax[j][cf];return n<0?-1:wall[n].nextsector;}
void legacy(int16_t *sectlist){
"""
suffix=r"""
}
struct Map {
 std::vector<Sector> s;
 std::vector<Wall> w;
 std::vector<std::array<int16_t,2>> y;
 std::vector<uint8_t> old,now;
 std::vector<int16_t> oldOwners,newOwners,q1,q2;
 bool enable;
 Map(int n,int geom,std::mt19937& rng,bool dirty,bool vertical):s(n),old(n*((n+7)>>3)),now(old.size()),q1(n),q2(n),enable(vertical){
  for(int i=0;i<n;i++){
   s[i].wallptr=int16_t(w.size());s[i].wallnum=4;
   for(int k=0;k<4;k++){
    Wall v{};v.nextsector=-1;
    if(geom==1 && k==0)v.nextsector=(i+1)%n; // directed cycle
    if(geom==2){if(k==0&&i>0)v.nextsector=i-1;if(k==1&&i+1<n)v.nextsector=i+1;}
    if(geom==3 && (rng()%3)!=0)v.nextsector=rng()%n;
    if(geom==4 && i%8!=7 && k==0)v.nextsector=i+1<n?i+1:-1;
    if(geom==4 && i%8!=0 && k==1)v.nextsector=i-1;
    w.push_back(v);
   }
  }
  y.resize(w.size(),{-1,-1});if(vertical)for(auto& a:y) for(auto& k:a) if(rng()%5==0)k=rng()%w.size();
  if(dirty)for(auto& v:old)v=rng()&255;now=old;
  oldOwners.resize(w.size(),-1);newOwners=oldOwners;
 }
 void globals(){sector=s.data();wall=w.data();yax=reinterpret_cast<int16_t(*)[2]>(y.data());numsectors=int(s.size());yaxEnabled=enable;}
 void baseline(){globals();reachablesectors=old.data();wallsect=oldOwners.data();std::fill(oldOwners.begin(),oldOwners.end(),-1);legacy(q1.data());}
 void candidate(bool callback){globals();std::fill(newOwners.begin(),newOwners.end(),-1);AndroidSectorGraph g{s.data(),w.data(),int(s.size()),newOwners.data(),q2.data(),now.data(),enable&&!callback?yax:nullptr,enable&&callback?yax_vnextsec:nullptr};AndroidSectorGraphBuild(&g);}
 void check(bool cb){baseline();candidate(cb);assert(old==now);assert(oldOwners==newOwners);}
};
int main(){
 std::mt19937 rng(81819);int cases=0;
 for(int i=0;i<600;i++){
  Map a(1+rng()%190,i%5,rng,i%2,i%3!=0);
  a.check(i%2);++cases;
  Map b(1+rng()%100,(i+1)%5,rng,true,true);
  b.check(i%2);++cases;
  a.check(i%2);++cases; // independent context, dirty reused rows
 }
 using Clock=std::chrono::steady_clock;
 double worst=0;
 for(bool vertical:{false,true})for(int geom:{0,1,2,3,4}){
  Map a(1500,geom,rng,false,vertical);a.check(false);
  std::vector<double> tb,tn;
  for(int k=0;k<25;k++){
   std::fill(a.old.begin(),a.old.end(),0);std::fill(a.now.begin(),a.now.end(),0);
   auto t=Clock::now();if(k%2)a.baseline();else a.candidate(false);auto m=Clock::now();if(k%2)a.candidate(false);else a.baseline();auto e=Clock::now();
   double first=std::chrono::duration<double,std::micro>(m-t).count(),second=std::chrono::duration<double,std::micro>(e-m).count();tb.push_back(k%2?first:second);tn.push_back(k%2?second:first);
   assert(a.old==a.now&&a.oldOwners==a.newOwners);
  }
  std::sort(tb.begin(),tb.end());std::sort(tn.begin(),tn.end());
  double ratio=tn[12]/tb[12];worst=std::max(worst,ratio);printf("graph %d vertical %d old %.1f us new %.1f us ratio %.3f\n",geom,vertical,tb[12],tn[12],ratio);
 }
 printf("PASS %d graph cases, old/new bitmap+wall owners, dirty rows, independent contexts, max timing ratio %.3f\n",cases,worst);
}
"""
with tempfile.TemporaryDirectory() as tmp:
 p=pathlib.Path(tmp); (p/'graph.cpp').write_text(prefix+loop+suffix)
 subprocess.run(['cl','/nologo','/std:c++17','/O2','/EHsc','/I'+str(root/'source/build/include'),str(p/'graph.cpp'),str(root/'android/app/jni/core_sector_graph.cpp'),'/Fe:'+str(p/'graph.exe')],cwd=p,check=True)
 subprocess.run([str(p/'graph.exe')],cwd=p,check=True)

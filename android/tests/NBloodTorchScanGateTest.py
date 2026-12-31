"""Compare actual 339 decoration geometry route with cone-only scan gating."""
from pathlib import Path
import os, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
source='android/app/jni/nblood_decorations.inc'
old=subprocess.check_output(['git','show','1e5bff62419a2bb269bfae64d24b90c363e69611:'+source],cwd=root).decode()
new=(root/source).read_text(encoding='utf-8')
def route(text,name):
    start=text.index('    int const z = clamp(')
    end=text.index('    if (!spot.offset)',start)
    return 'static BloodTorchSpot '+name+'(Sprite *pSprite,int sect,int x,int y,int top,int bottom,int ceiling,int floor,BloodEmission emission){\n'+text[start:end]+'return spot;\n}\n'
code=r"""
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdint>
#include <cmath>
#include <cstdio>
enum {kStatDecoration,kStatFX,kStatExplosion,kStatProjectile,kDecorationTorch=30,kDecorationCandle=32};
#include "nblood_emission.h"
static constexpr int CSTAT_SPRITE_ALIGNMENT=48,CSTAT_SPRITE_YFLIP=8,CSTAT_WALL_MASKED=16,CSTAT_WALL_1WAY=32;
struct Sprite{int type,picnum,ang,cstat;};
struct Sector{int wallptr,wallnum;} sector[2];
struct Wall{int x,y,point2,nextwall,nextsector,cstat;};
static struct CountWalls {Wall data[8]; int calls=0; Wall& operator[](int n){++calls;assert(n>=0&&n<8);return data[n];}} wall;
static int numwalls=4,numsectors=2,sintable[2048];
static int getceilzofslope(int,int,int){return -1000;}
static int getflorzofslope(int,int,int){return 1000;}
static int getangle(int x,int y){return int(std::lround(std::atan2(double(y),double(x))*1024./3.14159265358979323846))&2047;}
static int mulscale14(int x,int y){return int((int64_t(x)*y)>>14);}
static int inside(int x,int y,int){return x>=0&&x<=512&&y>=0&&y<=512;}
static bool cansee(int,int,int,int,int,int,int,int){return true;}
using std::clamp;
""" + route(old,'legacy') + route(new,'fixed') + r"""
int main(){
 for(int i=0;i<2048;++i)sintable[i]=int(std::lround(16384*std::sin(i*3.14159265358979323846/1024)));
 int cases=0,point=0,skipped=0;
 for(int type:{0,30,32,1})for(int tile:{560,564,580,584,938,640,641,2101,3566,3533,601,570})
 for(int alignment:{0,8,16,24,32,40})for(int ang=0;ang<2048;ang+=128)for(int geometry=0;geometry<5;++geometry){
  sector[0]={0,4}; wall.data[0]={0,0,1,-1,-1,0};wall.data[1]={512,0,2,-1,-1,0};
  wall.data[2]={512,512,3,-1,-1,0};wall.data[3]={0,512,0,-1,-1,0};
  if(geometry==1)wall.data[1].point2=99;
  if(geometry==2)sector[0].wallptr=-1;
  if(geometry==3)sector[0].wallnum=0;
  if(geometry==4)sector[0].wallnum=5;
  auto e=bloodEmission(kStatDecoration,type,tile,true);if(!e.range)continue;
  Sprite s{type,tile,ang,alignment};bool cone=type==30||(type==0&&(tile==560||tile==564));
  wall.calls=0;auto a=legacy(&s,0,256,256,-100,100,-1000,1000,e);int prior=wall.calls;
  wall.calls=0;auto b=fixed(&s,0,256,256,-100,100,-1000,1000,e);int now=wall.calls;
  assert(a.angle==b.angle&&a.offset==b.offset&&a.range==b.range);
  if(cone)assert(prior==now);else{assert(now==0);assert(!a.offset);++point;skipped+=prior;}
  ++cases;
 }
 assert(cases&&point&&skipped);std::printf("PASS %d actual route comparisons, %d point traces, %d redundant wall indexed reads skipped\n",cases,point,skipped);
}
"""
cl=sys.argv[1] if len(sys.argv)>1 else 'cl'
with tempfile.TemporaryDirectory(prefix='nblood-torch-scan-') as tmp:
    w=Path(tmp); f=w/'scan.cpp'; f.write_text(code)
    out=w/'scan.exe'
    subprocess.run([cl,'/nologo','/O2','/EHsc','/std:c++17','/I'+str(root/'android/app/jni'),str(f),'/Fe:'+str(out)],cwd=w,check=True)
    subprocess.run([str(out)],cwd=w,check=True)

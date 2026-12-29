"""Host-test the actual NBlood Polymer route and legacy Build-to-GL pose helpers."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
route = (root / 'android/app/jni/nblood_android.cpp').read_text(encoding='utf-8')
pose = (root / 'source/build/include/polymer_voxel_draw.inc').read_text(encoding='utf-8')
cmake = (root / 'android/app/jni/nblood.cmake').read_text(encoding='utf-8')
start = route.index('bool NBloodDrawPolymerVoxel(tspriteptr_t sprite)')
body = route[start:route.index('\n#endif', start)]
start = pose.index('static float swLegacyVoxelYaw')
helpers = pose[start:pose.index('static bool polymer_voxdraw_impl', start)]
assert 'defined(NBLOOD_ANDROID_RENDER)' in pose
assert 'polymer_voxdraw_nblood_legacy(voxmodel_t *model' in pose
assert 'return polymer_voxdraw_impl(model, tspr, voxelId, true);' in pose
assert 'if (tsprflags & TSPR_FLAGS_SLAB)\n        return;' in cmake
assert '(unsigned)tile2model[pTile].modelid < (unsigned)nextmodelid' in cmake

prefix = r'''
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <algorithm>
constexpr int MAXTILES=64, MAXVOXELS=16, MAXSPRITES=8;
constexpr int TSPR_FLAGS_SLAB=1, SPREXT_NOTMD=2, CSTAT_SPRITE_ALIGNMENT=48;
constexpr int CSTAT_SPRITE_ALIGNMENT_WALL=16, CSTAT_SPRITE_ALIGNMENT_FLOOR=32;
constexpr int kHitagRespawn=4;
struct tspritetype{int owner=0,picnum=5,pal=0,clipdist=0,flags=0,cstat=0,yoffset=5,ang=300;};
using tspriteptr_t=tspritetype*;
struct Ext{int flags=0;};
Ext spriteext[MAXSPRITES];
struct Model{int mdnum=1;};
using mdmodel_t=Model;
using voxmodel_t=Model;
struct Entry{int modelid=-1,framenum=-1;};
Entry tile2model[MAXTILES+1];
Model defVoxel, defMD3{3}, slabVoxel, tileVoxel, rffVoxel;
Model *mapping[32]={}; Model **models=mapping;
int nextmodelid=32, mdinited=1, usemodels=1, usevoxels=1, gDetail=4,totalclock=123;
int tiletovox[MAXTILES], voxelIndex[MAXTILES];
struct Anim{int extra=0,yofs=0;}; Anim picanm[MAXTILES];
voxmodel_t *voxmodels[MAXVOXELS];
int Ptile2tile(int tile,int pal){return tile+(pal?1:0);}
struct Call{int count=0,id=-1; bool legacy=false; Model* model=nullptr; tspritetype pose{};} call;
bool drawOk=true;
bool draw(Model* m,tspriteptr_t s,int id,bool legacy){
  call={call.count+1,id,legacy,m,*s};
  return drawOk && m && m!=(Model*)-1 && (s->cstat&CSTAT_SPRITE_ALIGNMENT)<CSTAT_SPRITE_ALIGNMENT_FLOOR;
}
bool polymer_voxdraw(voxmodel_t*m,tspriteptr_t s,int id){return draw(m,s,id,false);}
bool polymer_voxdraw_nblood_legacy(voxmodel_t*m,tspriteptr_t s,int id){return draw(m,s,id,true);}
void reset(){
  std::fill_n(tiletovox,MAXTILES,-1);std::fill_n(voxelIndex,MAXTILES,-1);
  std::fill_n(tile2model,MAXTILES+1,Entry{});std::fill_n(mapping,32,nullptr);
  std::fill_n(voxmodels,MAXVOXELS,nullptr);std::fill_n(picanm,MAXTILES,Anim{});
  std::fill_n(spriteext,MAXSPRITES,Ext{});
  models=mapping; nextmodelid=32; mdinited=usemodels=usevoxels=1;gDetail=4;
  voxmodels[2]=&slabVoxel;voxmodels[3]=&tileVoxel;voxmodels[4]=&rffVoxel;
  call={};drawOk=true;
}
void expectSame(tspritetype const&a,tspritetype const&b){
 assert(a.owner==b.owner && a.picnum==b.picnum && a.pal==b.pal && a.clipdist==b.clipdist &&
 a.flags==b.flags && a.cstat==b.cstat && a.yoffset==b.yoffset && a.ang==b.ang);
}
'''
suffix = r'''
int main(){
 tspritetype s;
 reset(); s.pal=2; tile2model[6]={31,0}; mapping[31]=&defVoxel; tiletovox[5]=3;
 usevoxels=0; auto before=s; assert(NBloodDrawPolymerVoxel(&s)); expectSame(s,before);
 assert(call.count==1 && call.id==MAXVOXELS && call.model==&defVoxel && !call.legacy);
 call={}; drawOk=false; assert(!NBloodDrawPolymerVoxel(&s));expectSame(s,before);
 assert(call.count==1 && call.model==&defVoxel); // failed DEF must not try tile voxel
 drawOk=true; usevoxels=1; s.cstat=CSTAT_SPRITE_ALIGNMENT_FLOOR; call={};before=s;
 assert(!NBloodDrawPolymerVoxel(&s));assert(call.count==1);expectSame(s,before);

 reset(); s={}; tile2model[5]={0,0};mapping[0]=&defMD3;tiletovox[5]=3;
 assert(!NBloodDrawPolymerVoxel(&s)&&!call.count); // normal MD3 handler keeps precedence
 usemodels=0;assert(NBloodDrawPolymerVoxel(&s)&&call.model==&tileVoxel&&!call.legacy);
 reset(); tile2model[5]={32,0};tiletovox[5]=3;
 assert(NBloodDrawPolymerVoxel(&s)&&call.model==&tileVoxel); // invalid id safe
 reset(); tile2model[5]={0,-1};mapping[0]=&defVoxel;tiletovox[5]=3;
 assert(NBloodDrawPolymerVoxel(&s)&&call.model==&tileVoxel);
 reset(); tile2model[5]={0,0};mapping[0]=(Model*)-1;tiletovox[5]=3;
 assert(NBloodDrawPolymerVoxel(&s)&&call.model==&tileVoxel);
 reset(); tile2model[5]={0,0};mapping[0]=&defVoxel;spriteext[0].flags=SPREXT_NOTMD;
 assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);

 reset(); s={}; s.picnum=2;s.clipdist=TSPR_FLAGS_SLAB;tile2model[2]={0,0};mapping[0]=&defVoxel;
 assert(NBloodDrawPolymerVoxel(&s)&&call.model==&slabVoxel&&call.id==2&&call.legacy);
 s.picnum=MAXVOXELS;call={};assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);
 reset(); s={}; s.cstat=CSTAT_SPRITE_ALIGNMENT_WALL|4|8;
 picanm[5]={6,9};voxelIndex[5]=4;before=s;
 assert(NBloodDrawPolymerVoxel(&s)&&call.model==&rffVoxel&&call.legacy&&call.id==4);
 assert(call.pose.picnum==5 && call.pose.clipdist&TSPR_FLAGS_SLAB);
 assert(call.pose.ang==s.ang && call.pose.yoffset==14 && (call.pose.cstat&(4|8|CSTAT_SPRITE_ALIGNMENT))==0);
 expectSame(s,before);
 picanm[5].extra=7;call={};assert(NBloodDrawPolymerVoxel(&s));
 assert(call.pose.ang==((totalclock<<3)&2047));expectSame(s,before);
 drawOk=false;call={};assert(!NBloodDrawPolymerVoxel(&s));expectSame(s,before);
 drawOk=true;gDetail=3;call={};assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);
 gDetail=4;s.flags=kHitagRespawn;assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);
 s={};s.owner=-1;assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);
 s={};s.picnum=MAXTILES;assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);
 reset(); s={};picanm[5].extra=6;voxelIndex[5]=MAXVOXELS;assert(!NBloodDrawPolymerVoxel(&s)&&!call.count);

 // Compare actual angle and wall-scale helpers with Classic's independent Build XY basis.
 // Use asymmetric points to distinguish angle reversal from a symmetric bounding-box match.
 constexpr double pi=3.14159265358979323846;
 unsigned checks=0;
 for(int angle:{0,256,512,1024,1536,2047})
 for(int off:{-301,0,71,2049})
 for(int repeat:{1,3,31,63,255})
 for(bool wall:{false,true})
 for(auto pt:{std::pair<double,double>{1,2},{-4,7},{3,-8}}){
   double a=swLegacyVoxelYaw(angle,off)*pi/180., scale=swLegacyVoxelXRepeat(repeat,wall)/4.;
   double X=-scale*pt.first, Z=-scale*pt.second;
   double glX=std::cos(a)*X+std::sin(a)*Z, glZ=-std::sin(a)*X+std::cos(a)*Z;
   // Build world inverse from Polymer: x=-glZ, y=glX.
   double b=((angle+1536+off)&2047)*pi/1024.;
   // Classic's integer wall repeat correction, as in pinned NBlood engine.cpp.
   double expectedScale=(wall?(repeat*5)/4:repeat)/4.;
   double expectedX=expectedScale*(std::cos(b)*pt.first-std::sin(b)*pt.second);
   double expectedY=expectedScale*(std::sin(b)*pt.first+std::cos(b)*pt.second);
   assert(std::abs(-glZ-expectedX)<0.00002 && std::abs(glX-expectedY)<0.00002);
   ++checks;
 }
 std::printf("PASS NBlood DEF/MD3/tile/legacy routing, flags and caller-safe ART fallback; %u asymmetric Classic/GL coordinate cases\n",checks);
}
'''
with tempfile.TemporaryDirectory(prefix='nblood-voxel-route-') as d:
    work = Path(d)
    source = work / 'route.cpp'
    source.write_text(prefix + body + helpers + suffix, encoding='utf-8')
    exe = work / ('route.exe' if os.name == 'nt' else 'route')
    if os.name == 'nt':
        cmd = ['cl', '/nologo', '/std:c++17', '/EHsc', str(source), '/Fe:route.exe']
    else:
        cmd = [os.environ.get('CXX', 'c++'), '-std=c++17', str(source), '-o', str(exe)]
    subprocess.run(cmd, cwd=work, check=True)
    subprocess.run([str(exe)], cwd=work, check=True)


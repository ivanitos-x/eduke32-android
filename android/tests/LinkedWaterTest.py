"""Run Polymer linked-water selection against local Raw Meat geometry with mocked GL."""
from pathlib import Path
import json
import struct
import subprocess
import sys
import tempfile

from clap.logs import analyze

if len(sys.argv) != 3:
    raise SystemExit('Usage: python LinkedWaterTest.py PATH_TO_DUKE3D.GRP PATH_TO_NDK_LLVM_BIN')

group = Path(sys.argv[1])
ndk = Path(sys.argv[2]).resolve()
root = Path(__file__).resolve().parents[2]
polymer=(root / 'source/build/src/polymer.cpp').read_text(encoding='utf-8')
traversal=polymer[polymer.index('struct WaterScreenBounds'):polymer.index('\n#endif',polymer.index('coverage[s] = visible[s]'))]
sky_state=polymer[polymer.index("// The persistent sky selection"):polymer.index("// RENDER TARGETS",polymer.index("// The persistent sky selection"))]
targets=polymer[polymer.index('struct LinkedRoomTarget'):polymer.index('\n#endif\n\n// CONTROL')]
projection=polymer[polymer.index('static float polymer_verticalFov'):polymer.index('void                polymer_setaspect')]
shear=(root / 'source/build/src/polymer_android_shear.h').read_text().split('// Eye space', 1)[1]
shear=('// Eye space'+shear).replace('std::sin', 'sinf').replace('std::cos', 'cosf')
game=(root / 'source/duke3d/src/game.cpp').read_text(encoding='utf-8')
draw=game[game.index('static void G_DrawLinkedWater'):game.index('\n#endif\n\nvoid G_DrawRooms')]
with group.open('rb') as f:
    tag,count=struct.unpack('<12sI',f.read(16))
    assert tag==b'KenSilverman'
    entries=[struct.unpack('<12sI',f.read(16)) for _ in range(count)]
    off=f.tell()
    for tag,n in entries:
        if tag.rstrip(b'\0')==b'E3L1.MAP':
            f.seek(off); raw=f.read(n); break
        off+=n
    else: raise AssertionError('Raw Meat map missing')
unpack=lambda fmt,p:struct.unpack_from('<'+fmt,raw,p)
v,x,y,z,angle,start,ns=unpack('iiiihhh',0)
assert v==7 and start==307
def sector(p):
    wallptr,wallnum,cz,fz,cs,fs=unpack('hhiihh',p)
    return wallptr,wallnum,cz,fz,cs,fs,unpack('h',p+18)[0],unpack('h',p+26)[0],unpack('h',p+34)[0]
sectors=[sector(22+i*40) for i in range(ns)]
p=22+40*ns
nw,=unpack('h',p)
walls=[unpack('iihhhh',p+2+32*i) for i in range(nw)]
p+=2+32*nw
np,=unpack('h',p)
sprites=[]
for i in range(np):
    q=p+2+i*44
    xx,yy,zz=unpack('iii',q)
    pic,=unpack('h',q+14)
    ss,=unpack('h',q+24)
    lotag,hitag=unpack('hh',q+38)
    if pic==1 and lotag in (7,23): sprites.append((xx,yy,ss,lotag,hitag))
def rows(spec): return ',\n'.join('{'+','.join(map(str, r))+'}' for r in spec)
owners=[next((j for j,b in enumerate(sprites) if j!=i and b[4]==a[4]),-1) if a[3]==7 else i for i,a in enumerate(sprites)]
assert {(a[2],sectors[a[2]][5],sectors[a[2]][7]) for a in sprites} >= {(231,58,0),(241,58,0)}
stub=r'''
#include <stdint.h>
#define MAXSECTORS 4096
#define MAXSPRITES 16384
#define M_1_PI 0.31830988618379067154
#define FURY 0
#define STAT_TRANSPORT 0
#define ST_1_ABOVE_WATER 1
#define ST_2_UNDERWATER 2
#define SE_7_TELEPORT 7
using fix16_t=int32_t;
int fix16_to_int(int32_t v) { return v>>16; }
float fix16_to_float(int32_t v) { return v/65536.f; }
extern "C" int _fltused = 0;
extern "C" double atan2(double,double), atan(double), tan(double), asin(double), sin(double), cos(double), sqrt(double);
float atan2f(float a,float b){return float(atan2(a,b));}
float atanf(float a){return float(atan(a));}
float tanf(float a){return float(tan(a));}
float asinf(float a){return float(asin(a));}
float sinf(float a){return float(sin(a));}
float cosf(float a){return float(cos(a));}
float sqrtf(float a){return float(sqrt(a));}
float floorf(float a){int q=int(a);return float(q-(q>a));}
float ceilf(float a){int q=int(a);return float(q+(q<a));}
const float fPI=3.14159265358979323846f;
int pr_fov=512;
float fviewingrange = 65536.f, pr_customaspect = 0.f;
int xdim = 1920, ydim = 1080;
struct ScreenPoint {int x,y;};
ScreenPoint windowxy1{0,0}, windowxy2{1919,1079};
struct Sector { int wallptr,wallnum,ceilingz,floorz,ceilingstat,floorstat,ceilingheinum,floorheinum,lotag; };
struct Wall { int x,y,point2,nextwall,nextsector,cstat; };
struct Sprite { int x,y;int16_t sectnum;int lotag,hitag,owner,statnum; };
extern Sector sector[];
extern Wall wall[];
extern Sprite sprite[];
extern int numsectors,numwalls,nextspritestat[];
int headspritestat[]={0};
bool wallvisible(int x,int y,int w){
    auto a=wall[w],b=wall[a.point2];
    return (int(atan2(b.y-y,b.x-x)*1000000)-int(atan2(a.y-y,a.x-x)*1000000)+6283185)%6283185<=3141593;
}
void getzsofslope(int s,int x,int y,int32_t *cz,int32_t *fz){
    const auto &sec=sector[s]; auto a=wall[sec.wallptr],b=wall[a.point2];
    int dx=b.x-a.x,dy=b.y-a.y;
    int len=int(sqrt(double(dx)*dx+double(dy)*dy))*32;
    int cross=int((int64_t(dx)*(y-a.y)-int64_t(dy)*(x-a.x))>>3);
    *cz=sec.ceilingz + (len&& (sec.ceilingstat&2) ? int(int64_t(sec.ceilingheinum)*cross/len) : 0);
    *fz=sec.floorz + (len&& (sec.floorstat&2) ? int(int64_t(sec.floorheinum)*cross/len) : 0);
}
const int kPolymerLinkedWaterViews=2;
struct vec3_t {
    int32_t x,y,z;
    bool operator!=(const vec3_t &b) const { return x!=b.x || y!=b.y || z!=b.z; }
};
enum { GL_FRAMEBUFFER_EXT, GL_FRAMEBUFFER_BINDING_EXT };
using GLenum=unsigned; using GLuint=unsigned; using GLint=int;
struct _prrt { GLuint color, fbo; };
extern "C" void *memset(void*, int, unsigned long long);
#define Bmemset memset
int captures=0, allocated=0, failureSlot=-1, bound=99, seedCounts[2]{};
void glBindFramebufferEXT(GLenum, GLuint fbo){ bound=fbo; }
void glGetIntegerv(GLenum, GLint *out){ *out=bound; }
void glFlush(){}
void G_DoSpriteAnimations(int,int,int,int,int){}
template<typename T,typename... A> void polymer_setanimatesprites(T, A...){}
void renderDrawMasks(){}
void updatesector(int,int,int16_t*){}
int r_yshearing=0;
float gtang=0.f;
template<typename T> T min(T a, T b) { return a < b ? a : b; }
template<typename T> T max(T a, T b) { return a > b ? a : b; }
namespace std { template<typename T> void swap(T &a, T &b) { T old=a; a=b; b=old; } }
'''
data=f'Sector sector[]={{ {rows(sectors)} }};\nWall wall[]={{ {rows(walls)} }};\nSprite sprite[]={{ {rows([a+(o,0) for a,o in zip(sprites,owners)])} }};\nint nextspritestat[]={{ '+','.join(map(str,list(range(1,len(sprites)))+[-1]))+f' }};\nint numsectors={ns},numwalls={nw};\n'
checks=r'''
static bool polymer_prepareLinkedTarget(LinkedRoomTarget &target)
{
    if (&target - linkedRoomTargets == failureSlot) return false;
    if (!target.texture.color)
    {
        ++allocated;
        target.texture = {unsigned(allocated), unsigned(200+allocated)};
    }
    return true;
}

int invalidCapture=0;
void renderDrawRoomsQ16(int,int,int,int,int,int destination)
{
    ++captures;
    seedCounts[linkedRoomCapture]=linkedRoomSeedCount;
    if (linkedRoomSeeds[0]!=destination || polymer_linkedSurfaceTarget(231,true) ||
        polymer_linkedTextureTarget(linkedRoomTargets[0].texture.color))
        invalidCapture=1;
}

void exercise(int angle, int horizon)
{
    captures=0;
    G_DrawLinkedWater(30656,-39616,4096,(angle&2047)<<16,horizon<<16,274,0);
}

int composed()
{
    auto const *first=polymer_linkedSurfaceTarget(231,true);
    auto const *second=polymer_linkedSurfaceTarget(241,true);
    return (first ? 1 : 0) | (second ? 2 : 0);
}

extern "C" int main()
{
    pr_linkedwater=1;
    exercise(128,108);
    if (captures!=1 || allocated!=1 || composed()!=1) return 11;
    exercise(1104,108);
    if (captures!=1 || allocated!=1 || composed()!=2) return 12;
    for (int horizon=86; horizon<=130; horizon+=22)
        for (int a=464; a<=976; a+=16)
        {
            exercise(a,horizon);
            auto const *first=polymer_linkedSurfaceTarget(231,true);
            auto const *second=polymer_linkedSurfaceTarget(241,true);
            if (!first || !second || first==second || captures!=2 || allocated!=2 ||
                polymer_linkedTextureTarget(first->texture.color)!=first ||
                polymer_linkedTextureTarget(second->texture.color)!=second || bound!=99 || invalidCapture)
                return 13;
        }

    r_yshearing=1;
    gtang=0.10f;
    exercise(640,108);
    if (composed()!=3 || captures!=2) return 24;
    gtang=0.f;
    r_yshearing=0;

    exercise(1680,108);
    if (composed() || captures) return 14;
    exercise(640,-128);
    if (composed() || captures) return 15;

    auto const &dry=sector[274];
    for (int w=dry.wallptr; w<dry.wallptr+dry.wallnum; ++w) wall[w].cstat|=32;
    exercise(640,108);
    if (composed() || captures) return 16;
    for (int w=dry.wallptr; w<dry.wallptr+dry.wallnum; ++w) wall[w].cstat&=~32;

    Sector const savedFirst=sector[0], savedSecond=sector[1];
    sector[0].ceilingstat=sector[0].floorstat=0;
    sector[1].ceilingstat=sector[1].floorstat=0;
    sector[0].ceilingz=0; sector[0].floorz=1024;
    sector[1].ceilingz=1024; sector[1].floorz=2048;
    auto const &edge=wall[sector[0].wallptr];
    WaterProjection const view{edge.x-100,edge.y,512,1,0,1,0,1,0,1,1,0,0};
    if (polymer_waterAperture(view,0,1,sector[0].wallptr).area()) return 25;
    sector[0]=savedFirst;
    sector[1]=savedSecond;

    Sprite *firstSource=nullptr, *secondSource=nullptr;
    for (auto &s : sprite)
    {
        if(s.sectnum==231 && s.lotag==7) firstSource=&s;
        if(s.sectnum==241 && s.lotag==7) secondSource=&s;
    }
    if (!firstSource || !secondSource) return 17;
    auto const &firstDestination=sprite[firstSource->owner];
    auto &secondDestination=sprite[secondSource->owner];
    secondDestination.x=secondSource->x+firstDestination.x-firstSource->x;
    secondDestination.y=secondSource->y+firstDestination.y-firstSource->y;
    sector[secondDestination.sectnum].ceilingz=sector[secondSource->sectnum].floorz+
        sector[firstDestination.sectnum].ceilingz-sector[firstSource->sectnum].floorz;
    exercise(640,108);
    if(composed()!=3 || captures!=1 || seedCounts[0]!=2 ||
       polymer_linkedSurfaceTarget(231,true)!=polymer_linkedSurfaceTarget(241,true)) return 18;

    // A failed second allocation preserves the first capture. Reset clears
    // both targets' readiness and returns to the caller's framebuffer.
    polymer_linkedViewReset();
    polymer_linkedViewSurfaceAlpha(0,231,true,85);
    polymer_linkedViewSurfaceAlpha(1,241,true,85);
    int16_t const seed=232;
    if (!polymer_linkedViewBeginPortal(0,&seed,1)) return 19;
    polymer_linkedViewEnd();
    failureSlot=1;
    if (polymer_linkedViewBeginPortal(1,&seed,1) || composed()!=1 || bound!=99) return 20;
    polymer_linkedViewReset();
    if (composed() || bound!=99) return 21;

    // Shadow Warrior still uses a single unforced linked view with base alpha.
    polymer_linkedViewSurface(231,true);
    if (!polymer_linkedViewBegin() || linkedRoomSeeds) return 22;
    polymer_linkedViewEnd();
    if (composed()!=1 || linkedRoomSurfaces[231][0].alpha || bound!=99) return 23;
    return 0;
}
'''
def run(args,p):
    logged=subprocess.run(args,cwd=p,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    if logged.stdout:
        print(json.dumps(analyze(logged.stdout),default=str)[:2300])
    if logged.returncode:
        raise SystemExit(f'{Path(args[0]).name} status {logged.returncode}')
with tempfile.TemporaryDirectory(prefix='water-host-') as name:
    p=Path(name)
    harness_setup, harness_checks = checks.split('void exercise', 1)
    (p/'test.cpp').write_text(
        stub + data + projection + shear + sky_state + targets + traversal
        + harness_setup + draw + '\nvoid exercise' + harness_checks
    )
    (p/'crt.def').write_text('LIBRARY msvcrt.dll\nEXPORTS\natan2\natan\ntan\nasin\nsin\ncos\nsqrt\nmemset\n')
    run([str(ndk/'llvm-dlltool.exe'),'-m','i386:x86-64','-d','crt.def','-l','crt.lib'],p)
    run([str(ndk/'clang++.exe'),'--target=x86_64-pc-windows-msvc','-O2','-fno-stack-protector','-mno-stack-arg-probe','-ffreestanding','-fno-exceptions','-c','test.cpp','-o','test.obj'],p)
    run([str(ndk/'ld.lld.exe'),'-flavor','link','/entry:main','/subsystem:console','/nodefaultlib','/stack:1048576,1048576','test.obj','crt.lib','/out:test.exe'],p)
    run([str(p/'test.exe')],p)
print('Raw Meat dual views passed 99 yaw/pitch cases and tilted Y-shear. '
      'Isolated and blocked views, shared translation, slot failure, framebuffer restoration and SW compatibility passed.')

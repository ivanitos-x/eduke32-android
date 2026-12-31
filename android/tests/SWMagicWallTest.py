"""Generate a standalone C++17 host regression from an installed Wanton GRP.
Run python SWMagicWallTest.py path/to/WT.GRP test.cpp, then compile and run.
Only keep the generated file locally. No game data is included in this test.
"""
from pathlib import Path
import struct
import sys

root = Path(__file__).resolve().parents[2]
sw = (root/'source/sw/src/jsector.cpp').read_text()
poly = (root/'source/build/src/polymer.cpp').read_text()
engine = (root/'source/build/src/engine.cpp').read_text()

def section(text, start, end):
    pos = text.index(start)
    return text[pos:text.index(end, pos)]

def load(name):
    with Path(sys.argv[1]).open('rb') as grp:
        magic, n = struct.unpack('<12sI', grp.read(16))
        assert magic == b'KenSilverman'
        offset = 16 + n*16
        for _ in range(n):
            key, length = struct.unpack('<12sI', grp.read(16))
            if key.rstrip(b'\0').lower() == name.encode():
                grp.seek(offset)
                data = grp.read(length)
                break
            offset += length
        else:
            raise ValueError(name)
    assert struct.unpack_from('<I', data)[0] == 7
    offset = 20
    def records(fmt):
        nonlocal offset
        n, = struct.unpack_from('<H', data, offset)
        offset += 2
        end = offset + struct.calcsize(fmt)*n
        result = list(struct.iter_unpack(fmt, data[offset:end]))
        offset = end
        return result
    return records('<hhii28x'), records('<ii6h6xhh2x'), records('<iii2h8xh12x3h')

fixture = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cmath>
using std::min; using std::max;
constexpr float fPI=3.14159265f,gtang=0;
constexpr int r_yshearing=0,pr_fov=512,kPolymerMagicWalls=8,MAXTILES=8192,m_normal=0;
float fix16_to_float(int a){return a/65536.f;}
float polymer_verticalFov(int v){return float(v);}
float polymer_projectionAspect(){return 1.6f;}
void androidPolymerShear(float,float,float*){}
struct Tile{int x,y;} tilesiz[MAXTILES];
#define EDUKE_ANDROID_VOIDSW
#define POLYMER
#define ARRAY_SIZE(a) (sizeof(a)/sizeof(a[0]))
#define Bmemset memset
#define TEST_BOOL1(p) ((p)->extra & 64)

#define F16(x) ((x)*65536)
enum { MAXSECTORS=4096, MAXSPRITES=16384, MAXMIRRORS=8, MIRRORLABEL=6000,
       TAG_WALL_MAGIC_MIRROR=306, MIRROR_CAM=1000, REND_POLYMER=4, FALSE=0,
       kPolymerLinkedWaterViews=2, GL_FRAMEBUFFER_EXT, GL_FRAMEBUFFER_BINDING_EXT,
       ENGINE_19950829=1,enginecompatibilitymode=0 };
using fix16_t=int; using bssize_t=int;
struct Wall {int x,y,point2,nextsector,cstat,overpicnum,lotag,hitag;} wall[16384];
struct Sector {int wallptr,wallnum,ceilingz,floorz,ceilingstat,floorstat;} sector[MAXSECTORS];
struct Camera {int x,y,sectnum,hitag,lotag,extra;} sprite[MAXSPRITES];
struct Mirror {int mirrorwall,mirrorsector,camera,ismagic,mstate,campic=-1;} mirror[8];
using uwallptr_t=Wall*; using usectorptr_t=Sector*;
int numsectors=MAXSECTORS,numwalls=16384,mirrorcnt=1,depth,owner;
int gethiq16angle(int x,int y){return int(atan2(y,x)*F16(1024)/3.141592653589793);}
int videoGetRenderMode(){return REND_POLYMER;}
int sectorofwall(int){return owner;}

void getzsofslope(int s,int,int,int *c,int *f){*c=sector[s].ceilingz;*f=sector[s].floorz;}
using GLenum=unsigned; using GLuint=unsigned; using GLint=int;
constexpr int xdim=800,ydim=600,GL_FRAMEBUFFER_COMPLETE_EXT=1;
struct _prrt {GLuint color,fbo; int xdim=800,ydim=600;};
int resolved=-1;
void updatesector(int,int,int16_t *s){*s=resolved;}
int bound=99,fail=-1;
void glBindFramebufferEXT(GLenum, GLuint fbo){bound=fbo;}
void glGetIntegerv(GLenum, GLint *out){*out=bound;}
void glFlush(){}
using GLboolean=bool;
enum { GL_DEPTH_WRITEMASK, GL_ALPHA_TEST, GL_BLEND, PR_BIT_MIRROR_MAP, PR_BIT_DIFFUSE_MODULATION };
constexpr bool GL_TRUE=true;
bool flags[]={false,true,true};
void glGetBooleanv(int k,bool *p){*p=flags[k];}
void glDepthMask(bool b){flags[0]=b;}
bool glIsEnabled(int k){return flags[k];}
void buildgl_setEnabled(int k){flags[k]=true;}
void buildgl_setDisabled(int k){flags[k]=false;}
int overridematerial=31,prcanbucket=1;
struct _prplane {struct {unsigned mirrormap; uint8_t diffusemodulation[4];} material; uint16_t lightcount;};
'''
fixture += section(engine,'int32_t wallvisible(', '\n}') + '\n}\n'

fixture += section(poly,'struct WaterScreenBounds','void polymer_linkedWaterVisibility(')
fixture += section(poly,'// The persistent sky selection','// RENDER TARGETS')
fixture += section(poly,'struct LinkedRoomTarget','\n#endif\n\n// CONTROL')
fixture += r'''
static void polymer_freeLinkedTarget(LinkedRoomTarget &t,bool idle){assert(idle);t={};}
static bool polymer_prepareLinkedTarget(LinkedRoomTarget &t){
    int i=int(&t-linkedRoomTargets);
    t.texture={unsigned(10+i),unsigned(20+i)};
    t.status=i!=fail; return t.status;
}
int count,rx,ry,rz,rs,ra,rh;
void renderDrawRoomsQ16(int x,int y,int z,int a,int h,int s){
    assert(flags[0] && bound==22+count && linkedRoomCapture==2+count && linkedRoomSeeds[0]==s);
    assert(!polymer_linkedTextureTarget(12) && !polymer_linkedSurfaceTarget(0,true));
    ++count;rx=x;ry=y;rz=z;ra=a;rh=h;rs=s;
}
void analyzesprites(int,int,int,int){}
void post_analyzesprites(){}
void renderDrawMasks(){assert(bound==21+count);}
'''
fixture += r'''
void polymer_drawplane(_prplane *p){
    assert(flags[0] && !flags[1] && !flags[2] && !prcanbucket && !p->lightcount);
    assert(linkedRoomOpaqueCompose && p->material.mirrormap==12 && p->material.diffusemodulation[3]==255);
}
'''
fixture += section(poly,'static void polymer_drawLinkedPlane(', '\n}') + '\n}\n'
fixture += section(sw,'bool SW_PolymerMagicWall(', '\n#endif\n#endif\n\nshort camplayerview') + '\n#endif\n'
fixture += r'''
int main(){
    int16_t seed=4;
    polymer_linkedViewReset();
    for(int i=0;i<2;i++){
        polymer_linkedViewSurfaceOpaque(i,i,true);
        assert(polymer_linkedViewBeginPortal(i,&seed,1));
        polymer_linkedViewEnd();
    }
    assert(!polymer_linkedViewBeginPortal(2,&seed,1));
    fail=2;
    assert(!polymer_beginMagicWall(1727,&seed) && bound==99);
    linkedRoomTargets[3].texture={13,23}; linkedRoomTargets[3].status=1;
    assert(polymer_beginMagicWall(1727,&seed) && bound==23);
    polymer_linkedViewEnd();
    polymer_linkedViewReset(); fail=-1;
    for(int i=0;i<2;i++){
        polymer_linkedViewSurfaceOpaque(i,i,true);
        assert(polymer_linkedViewBeginPortal(i,&seed,1)); polymer_linkedViewEnd();
    }
    assert(polymer_beginMagicWall(1727,&seed));
    assert(!polymer_beginMagicWall(3156,&seed));
    polymer_linkedViewEnd();
    assert(polymer_beginMagicWall(3156,&seed));
    polymer_linkedViewEnd();
    for(int i=2;i<8;i++){assert(polymer_beginMagicWall(i,&seed)); polymer_linkedViewEnd();}
    assert(!polymer_beginMagicWall(3076,&seed));
    assert(linkedWallIds[0]==1727 && linkedWallIds[1]==3156);
    for(int i=0;i<4;i++)assert(polymer_linkedTextureTarget(10+i)==&linkedRoomTargets[i]);
    _prplane plane={{45,{0,0,0,76}},3};
    polymer_drawLinkedPlane(plane,&linkedRoomTargets[2],0,true);
    assert(plane.lightcount==3 && plane.material.mirrormap==45 && plane.material.diffusemodulation[3]==76);
    assert(bound==99 && !flags[0] && flags[1] && flags[2] && prcanbucket==1);
    assert(!linkedRoomOpaqueCompose && overridematerial==31);
    polymer_linkedViewReset();
    assert(linkedWallIds[0]==-1 && !polymer_linkedTextureTarget(12));
    for(int i=0;i<240;i++)polymer_linkedViewReset();
    assert(!linkedRoomTargets[2].texture.color && linkedRoomTargets[1].texture.color);
    // Two facing but off-screen openings first, then six in the viewport.
    owner=0;sector[0]={0,16,-32768,32768};mirrorcnt=8;
    for(int i=0;i<8;i++){
        int y=i<2 ? 5000+i*128 : (i-5)*128;
        wall[2*i]={1024,y,2*i+1,1,32,MIRRORLABEL+i,306,i};
        wall[2*i+1]={1024,y+96,2*i,1,32,0,0,0};
        mirror[i]={2*i,1,i,1,1,100+i};
        sprite[i]={0,0,2,1000,i,2};
        tilesiz[100+i]={128,128};
    }
    resolved=0; SW_DrawMagicWalls(0,0,0,0,F16(100),24); resolved=-1;
    assert(count==6 && linkedWallIds[0]==4 && linkedWallIds[5]==14);
    assert(mirror[2].mstate==0 && tilesiz[102].x==0 && tilesiz[102].y==0);
    mirrorcnt=1;
'''
for name, ids in [('$hidtemp.map',[1727,3076,3156]),('$dozer.map',[4235]),
                  ('$yamato.map',[84]),('$bullet.map',[1604])]:
    sectors,walls,sprites=load(name)
    for j in ids:
        a=walls[j]
        b=walls[a[2]]
        owner=next(i for i,(start,n,*_) in enumerate(sectors) if start<=j<start+n)
        assert a[5]&32 and a[7]==340
        lo,hi=a[8:10]
        assert lo==306
        cam=next(x for x in sprites if x[-2]==1000 and x[-3]==hi)
        fixture += 'polymer_linkedViewReset(); count=0;\n'
        for i in ([300,293,296] if j==1727 else [owner]):
            start,n,cz,fz=sectors[i]
            fixture += f'sector[{i}]={{{start},{n},{cz},{fz}}};\n'
            for k in range(start,start+n):
                x,y,p,_,ns,flags,_,_,tag,match=walls[k]
                fixture += f'wall[{k}]={{{x},{y},{p},{ns},{flags},MIRRORLABEL,{tag},{match}}};\n'
        fixture += f'owner={owner}; mirror[0]={{{j},{a[4]},0,1}}; sprite[0]={{{cam[0]},{cam[1]},{cam[5]},1000,{hi},{cam[-1]}}};\n'
        if cam[-1]&64:
            fixture += f'assert(!SW_PolymerMagicWall({j}));\n'
            continue
        mx,my=(a[0]+b[0])//2,(a[1]+b[1])//2
        dx,dy=(a[1]-b[1])//8,(b[0]-a[0])//8
        samples=[(300,1024,0),(293,640,64)] if j==1727 else [(owner,dx,dy)]
        for src,dx,dy in samples:
            eye=-8192 if j==1727 else sum(sectors[owner][2:4])//2
            fixture += f'''
    polymer_linkedViewReset(); count=0;
    int const yaw{j}_{src}=gethiq16angle({-dx},{-dy});
    SW_DrawMagicWalls({mx+dx},{my+dy},{eye},yaw{j}_{src},F16(110),{src});
    assert(count==1 && rx=={cam[0]+dx} && ry=={cam[1]+dy} && rs=={cam[5]});
    assert(rz=={eye} && ra==yaw{j}_{src} && rh==F16(110) && bound==99 && linkedWallIds[0]=={j});
    mirror[0].ismagic=0; assert(!SW_PolymerMagicWall({j})); mirror[0].ismagic=1;
    sprite[0].lotag++; assert(!SW_PolymerMagicWall({j})); sprite[0].lotag--;
'''
Path(sys.argv[2]).write_text(fixture+'}\n')

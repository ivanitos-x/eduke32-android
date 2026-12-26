"""Compile the actual flat-sky and compact HUD paths with recording draw calls.
Run with CLAP Python, the Windows NDK LLVM bin directory and optionally SW.GRP.
"""
import ctypes, _ctypes, struct, subprocess, sys, tempfile
from pathlib import Path
from clap.logs import analyze

root=Path(__file__).resolve().parents[2]
llvm=Path(sys.argv[1])
def section(path,start,end):
    text=(root/path).read_text(encoding='utf8')
    i=text.rindex(start)
    return text[i:text.index(end,i)]

sky=section('source/build/src/polymost.cpp','static void polymost_flatskyrender(', 'static void polymost_drawalls(')
keys=section('source/sw/src/panel.cpp','#define PANEL_KEY_RED ', 'void\nPlayerUpdateKeys(')
mini=section('source/sw/src/inv.cpp','void UpdateMiniBar(PLAYERp pp)','    x = MINI_BAR_HEALTH_BOX_X;')
src="""
#define EDUKE_ANDROID_VOIDSW 1
#define __ANDROID__ 1
#define EXPORT extern "C" __declspec(dllexport)
extern "C" int _fltused=0;
typedef unsigned long long uint64_t;
typedef int int32_t,bssize_t,SWBOOL;
typedef signed char int8_t;
struct vec2f_t {float x,y;};
struct vec3f_t {float x,y,z;};
struct vec3d_t {union{struct{double x,y,z;};struct{double d,u,v;};};};
struct {int x,y;} tilesiz[256];
int picsiz[256],globalpicnum=183,flatskyrender,globalclipdist,skyclamphack;
int xdimscale=7257,yxaspect=78643,viewingrange=109594,ydimen=1080;
float ghalfx=1204,ghalfy=540,gvrcorrection=1,gchang=1,gshang=0,qglobalang=850;
float ghoriz,qglobalhoriz=540*65536,ghorizcorrect=0,fxdimen=2408,fviewingrange=109594;
float global_cf_xpanning=0,global_cf_ypanning=0;
bool r_parallaxskypanning=true;
vec3d_t xtex,ytex,otex;
constexpr int DAMETH_WALL=32;
int clampMask,lastMethod,lastClamp,count;
double rows[32],cols[32];
float fix16_to_float(float x){return x;}
bool polymost_useindexedtextures(){return false;}
void polymost_setClamp(int x){clampMask=x;}
const int8_t *getpsky(int,int *scale,int *bits,int *offset,int *tile){
    static int8_t offsets[2]={0,0};
    *scale=8192;*bits=1;*offset=0;*tile=65536;return offsets;
}
void polymost_drawpoly(vec2f_t *p,int n,int method){
    lastMethod=method;lastClamp=clampMask;
    for(int i=0;i<n;++i){
        double d=p[i].x*xtex.d+p[i].y*ytex.d+otex.d;
        rows[count]=(p[i].x*xtex.v+p[i].y*ytex.v+otex.v)/d;
        cols[count++]=(p[i].x*xtex.u+p[i].y*ytex.u+otex.u)/d;
    }
}
""" + sky + """
EXPORT int project(float sinPitch,float cosPitch,int xpan,int ypan,double *out){
    tilesiz[183]={512,300};picsiz[183]=0x89;
    count=0;gshang=sinPitch;gchang=cosPitch;
    qglobalhoriz=(540-1204*sinPitch/cosPitch)*65536;
    global_cf_xpanning=xpan;global_cf_ypanning=ypan;
    vec2f_t screen[]={{200,40},{1200,40},{1200,520},{200,520}};
    for(auto &p:screen){
        float y=p.y-540;
        float r=1204/(1204*cosPitch-y*sinPitch);
        p.x=(p.x-1204)*r+1204;p.y=(y*cosPitch+1204*sinPitch)*r+540;
    }
    polymost_flatskyrender(screen,4,0);
    out[0]=lastMethod;out[1]=lastClamp;out[2]=clampMask;
    for(int i=0;i<count;i++){out[3+i*2]=cols[i];out[4+i*2]=rows[i];}
    return count;
}
#define ARRAY_SIZE(x) (sizeof(x)/sizeof(x[0]))
enum {NUM_KEYS=8, BORDER_NONE=0, BORDER_MINI_BAR=1, BORDER_BAR=2, MULTI_GAME_COMMBAT=1,
      ROTATE_SPRITE_SCREEN_CLIP=10,ROTATE_SPRITE_CORNER=16,RS_ALIGN_L=256};
struct P {unsigned char HasKey[8];int PlayerSprite;} Player[2];
using PLAYERp=P*;
using USERp=int;using INVENTORY_DATAp=int;
int User[1],Prediction,screenpeek,PanelUpdateMode=1,xdim=2408,ydim=1080;
struct {int BorderNum;} gs;
struct {int MultiGameType;} gNet;
int *dest;
void rotatesprite(int x,int y,int scale,int,int tile,int,int,int flags,int,int,int,int){
    *dest++=tile;*dest++=x>>16;*dest++=y>>16;*dest++=scale;*dest++=flags;
}
""" + keys + mini + """
}
EXPORT int hud(int mask,int border,int enabled,int player,int combat,int *out){
    for(int i=0;i<8;i++)Player[0].HasKey[i]=(mask>>i)&1;
    dest=out;gs.BorderNum=border;PanelUpdateMode=enabled;gNet.MultiGameType=combat;
    UpdateMiniBar(Player+player);return (dest-out)/5;
}
"""
with tempfile.TemporaryDirectory(dir=root/'android/build') as folder:
    tmp=Path(folder)
    (tmp/'test.cpp').write_text(src)
    for args in (['clang.exe','--target=x86_64-pc-windows-msvc','-std=c++17','-ffreestanding','-fno-stack-protector','-O2','-c','test.cpp','-o','test.obj'],
                 ['ld.lld.exe','-flavor','link','/dll','/noentry','/nodefaultlib','test.obj','/out:test.dll']):
        result=subprocess.run([llvm/args[0],*args[1:]],cwd=tmp,capture_output=True,text=True)
        if result.returncode:
            raise RuntimeError(str(analyze(result.stderr+result.stdout))[:800])
    lib=ctypes.CDLL(str(tmp/'test.dll'))
    try:
        def hud(mask,border=1,enabled=1,player=0,combat=0):
            data=(ctypes.c_int*64)()
            n=lib.hud(mask,border,enabled,player,combat,data)
            return [data[i:i+5] for i in range(0,5*n,5)]
        ids=[2392,2394,2393,2395,2448,2449,2458,2459]
        for border in (0,1):
            for mask in range(256):
                icons=[r for r in hud(mask,border) if r[0]!=2437]
                assert [r[0] for r in icons]==[t for i,t in enumerate(ids) if mask>>i&1]
                pixels=set()
                for t,x,y,scale,flags in icons:
                    area={(x+i,y+j) for i in range(11) for j in range(7)}
                    assert scale==65536 and flags==282 and not pixels.intersection(area)
                    assert 0<=x<=309 and 0<=y<=193 and (border==0 or y+7<174)
                    pixels.update(area)
        assert not (hud(255,2) or hud(255,enabled=0) or hud(255,player=1) or hud(255,combat=1))
        assert [len(hud(mask)) for mask in (0,1,3,0,128,0)]==[0,2,3,0,2,0]
        print('PASS 512 ownership/HUD combinations, pickup/load/reset snapshots and exclusions')
        def tile(number):
            data=Path(sys.argv[2]).read_bytes()
            n=struct.unpack_from('<I',data,12)[0]
            off=16+16*n
            for i in range(n):
                name,length=struct.unpack_from('<12sI',data,16+16*i)
                a=memoryview(data)[off:off+length]
                off+=length
                if not name.rstrip(b'\0').upper().endswith(b'.ART'):continue
                _,_,lo,hi=struct.unpack_from('<4i',a)
                if not lo<=number<=hi:continue
                count=hi-lo+1
                widths=struct.unpack_from('<%dH'%count,a,16)
                heights=struct.unpack_from('<%dH'%count,a,16+2*count)
                j=number-lo
                start=16+count*8+sum(widths[k]*heights[k] for k in range(j))
                return widths[j],heights[j],bytes(a[start:start+widths[j]*heights[j]])
            raise ValueError(number)
        if len(sys.argv)>2:
            w,h,pixels=tile(183)
            assert (w,h)==(512,300)
            assert all(tile(i)[:2]==(11,7) for i in ids)
            assert tile(2437)[:2]==(27,22)
        for sin,cos in ((0.,1.),(-.6,.8),(.6,.8)):
            buf=(ctypes.c_double*67)()
            n=lib.project(ctypes.c_float(sin),ctypes.c_float(cos),0,0,buf)
            assert n==4 and list(buf[:3])==[0,1,0]
            assert abs(buf[5]-buf[3]-177.768)<.01
            assert abs(buf[8]-buf[4]-88.884)<.01
            assert abs(buf[6]-buf[4])<.01 and abs(buf[10]-buf[8])<.01
            if len(sys.argv)>2:
                # Same x range as the phone capture. Exercise vertical wrap
                # with the top, middle and bottom of the real ART panel.
                for offset in (-300,0,300):
                    rows={int(buf[4]+offset+(buf[8]-buf[4])*i/480)%h for i in range(481)}
                    assert len(rows)>=88
                    assert len({pixels[y::h] for y in rows})>50
            ref=list(buf)
            n=lib.project(ctypes.c_float(sin),ctypes.c_float(cos),178,12,buf)
            assert n==4 and list(buf[:3])==[0,0,0]
            assert abs(buf[3]-ref[3]-178)<.01 and abs(buf[4]-ref[4]-24)<.01
        print('PASS flat-sky projection, pitch, U/V panning, RGBA clamp axis, no wall emulation, restored state')
        if len(sys.argv)>2:print('PASS read-only SW.GRP tile 183 row variation and all HUD tile dimensions')
    finally:
        _ctypes.FreeLibrary(lib._handle)

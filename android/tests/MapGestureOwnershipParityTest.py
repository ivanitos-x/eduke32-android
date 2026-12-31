"""Compare the actual Debug326 map gesture consumers and per-client mailboxes.
Host fixtures test the production adapter bodies without loading maps or game data.
"""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(__file__).resolve().parents[2]
base='7f0fa8d6814a253138e0b4e55ecb3cc043548186'
def read(path,prior):
    return (subprocess.check_output(['git','show',f'{base}:{path}'],cwd=root).decode().replace('\r\n','\n')
            if prior else (root/path).read_text())
def method(src,sig):
    i=src.index(sig); start=src.index('{',i); depth=1;j=start+1
    while depth:
        depth+=(src[j]=='{')-(src[j]=='}');j+=1
    return src[i:j]
inc='source/build/include/android_map_gestures.inc'
games={
 'duke':('source/duke3d/src/in_android.cpp',('void AndroidApplyMapZoom(', 'void AndroidApplyMapNavigation('),'AndroidApplyMapZoom(&z16); AndroidApplyMapNavigation(&x,&y,&angle,z16);'),
 'redneck':('android/migration-0.12/redneck-shared-input.cpp',('void AndroidApplyMapZoom(', 'void AndroidApplyMapNavigation('),'AndroidApplyMapZoom(&z16); AndroidApplyMapNavigation(&x,&y,&angle,z16);'),
 'blood':('android/app/jni/nblood_android.cpp',('void NBloodApplyMapGestures(',),'NBloodApplyMapGestures();'),
 'sw':('android/app/jni/sw_android_map.inc',(), 'SW_AndroidMapView(&x,&y,&angle);'),
 'exhumed':('android/migration-0.12/exhumed-android-input.cpp',('void ExhumedApplyMapGestures(',),'ExhumedApplyMapGestures(x,y,angle16,zoom,follow);'),
}
fixture=r"""
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <random>
#include <thread>
#include "android_map_gestures.h"
using std::clamp;
using Snapshot=std::array<double,19>;
struct Op { int type,x,y,a,z,w,h,flags;float f,g; };
constexpr int TRUE=1,FALSE=0,TOUCH_SCREEN_AUTOMAP=6,kMapTouch=6;
using SWBOOL=int;
struct MapView { int32_t x=0,y=0;short angle=0;int follow=1;void FollowMode(int v){follow=v;} };
"""
state=r"""
int32_t xdim=640,ydim=480,x=0,y=0,angle=0;
int16_t sintable[2048],angle16=0;
uint16_t z16=768;
int zoom=768,gZoom=768,follow=1;
MapView gViewMap;
std::atomic<int> touchMode{6};
std::atomic<bool> paused{false};
SWBOOL ScrollMode2D=0;
int Follow_posx=0,Follow_posy=0;
struct {bool scrollmode=true;} ud;
int scale(int a,int b,int c){return int(int64_t(a)*b/c);}
void init() {
    for(int i=0;i<2048;++i)sintable[i]=int16_t(lrint(sin(i*3.141592653589793/1024)*16384));
}
"""
run=r"""
void perform(const Op &o) {
    switch(o.type) {
    case 0:case 1: AndroidMapZoom(o.f);break;
    case 2:case 3: AndroidMapPan(o.f,o.g);break;
    case 4: AndroidMapRotate(o.f);break;
    case 5:case 6: APPLY break;
    case 7:
      x=o.x;y=o.y;angle=o.a;angle16=short(o.a);z16=uint16_t(o.z);zoom=gZoom=o.z;
      xdim=o.w;ydim=o.h;gViewMap.x=o.x;gViewMap.y=o.y;gViewMap.angle=short(o.a);
      follow=gViewMap.follow=1;ud.scrollmode=bool(o.flags&1);
      touchMode=(o.flags&2)?6:5;paused=bool(o.flags&4);ScrollMode2D=bool(o.flags&8);
      Follow_posx=x;Follow_posy=y;
      break;
    case 8: RESET break;
    case 9: touchMode=(touchMode==6)?5:6;paused=!paused;ud.scrollmode=!ud.scrollmode;break;
    }
}
Snapshot snapshot() {
 return {double(x),double(y),double(angle),double(angle16),double(z16),double(zoom),double(gZoom),
 double(follow),double(gViewMap.x),double(gViewMap.y),double(gViewMap.angle),double(gViewMap.follow),
 double(ScrollMode2D),double(Follow_posx),double(Follow_posy),
 PZOOM.load(),PX.load(),PY.load(),PROT.load()};
}
"""
for key,(path,sigs,apply) in games.items():
    for prior in (True,False):
        engine='before' if prior else 'after'
        body=read(path,prior)
        if key=='sw':
            body=body.replace('#include "android_map_gestures.inc"','')
        else: body='\n'.join(method(body,s) for s in sigs)
        oldbody=read(path,True)
        assert body==(oldbody.replace('#include "android_map_gestures.inc"','') if key=='sw' else '\n'.join(method(oldbody,s) for s in sigs)),key
        code=read(inc,prior).replace('#include "android_map_gestures.h"','')
        tail=run.replace('APPLY',apply).replace('RESET','SW_AndroidResetMapView(o.a);' if key=='sw' else 'AndroidResetMapGestures();')
        for name,old,new in [('PZOOM','androidPendingMapZoom','pendingZoom'),('PX','androidPendingMapX','pendingX'),('PY','androidPendingMapY','pendingY'),('PROT','androidPendingMapRotation','pendingRotation')]:
            tail=tail.replace(name,old if prior else 'androidMapGestureState.'+new)
        fixture+=f'\nnamespace {engine}_{key} {{\n'+state+code+body+tail+'\n}\n'
fixture+='\nstruct Adapter {void(*init)();void(*perform)(const Op&);Snapshot(*snapshot)();};\n'
for engine in ('before','after'):
    fixture+=f'Adapter {engine}[]={{'+','.join('{'+','.join(engine+'_'+g+'::'+f for f in ('init','perform','snapshot'))+'}' for g in games)+'};\n'
fixture+=r"""
int main() {
 for(int i=0;i<5;++i){before[i].init();after[i].init();}
 const float v[]={0.f,.5f,2.f,1.f,.01f,100.f,-1.f,NAN,INFINITY,-INFINITY};
 std::mt19937 rng(327);
 std::uniform_int_distribution<int32_t> coords(INT32_MIN,INT32_MAX);
 std::uniform_real_distribution<float> delta(-3.14159f,3.14159f);
 for(int n=0;n<500000;++n) {
    int g=rng()%5;
    Op o{int(rng()%10),coords(rng),coords(rng),int(rng()%2048),int(rng()%4097),int(320+rng()%4000),int(200+rng()%2000),int(rng()%16),
         rng()%3?delta(rng):v[rng()%10],rng()%3?delta(rng):v[rng()%10]};
    // Pan/rotation receive normalized finger coordinates, not zoom extremes.
    if(o.type>=2 && o.type<=4){o.f=rng()%8?delta(rng):NAN;o.g=rng()%8?delta(rng):INFINITY;}
    before[g].perform(o);after[g].perform(o);
    for(int i=0;i<5;++i) assert(before[i].snapshot()==after[i].snapshot());
 }
 puts("PASS 500000 interleaved production adapter operations; all five mailboxes and all output states compared on every step");
 // Concurrent producers for five independent clients: no common mutable state.
 std::thread workers[5];
 for(int i=0;i<5;++i)workers[i]=std::thread([i]{
    for(int n=0;n<10000;++n){Op o{n%9,100,200,n%2048,500,640,480,15,.125f,-.25f};before[i].perform(o);after[i].perform(o);}
 });
 for(auto &t:workers)t.join();
 for(int i=0;i<5;++i) assert(before[i].snapshot()==after[i].snapshot());
 puts("PASS 50000 concurrent independent-client operations");
 // Alternate timing order and use actual adapter consumers. This is a host
 // microbenchmark (native ARM64 packaging/phone FPS are separate checks).
 auto measure=[](Adapter *adapter,bool active) {
   for(int i=0;i<5;++i){adapter[i].perform({7,100,200,512,768,2400,1080,11,0,0});adapter[i].perform({8,0,0,512,0,0,0,0,0,0});}
   auto start=std::chrono::steady_clock::now();
   for(int n=0;n<100000;++n)for(int i=0;i<5;++i) {
     if(active){adapter[i].perform({2,0,0,0,0,0,0,0,.002f,-.004f});adapter[i].perform({0,0,0,0,0,0,0,0,(n&1)?1.02f:.98f,0});adapter[i].perform({4,0,0,0,0,0,0,0,.002f,0});}
     adapter[i].perform({5,0,0,0,0,0,0,0,0,0});
   }
   return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/500000;
 };
 for(bool active:{false,true}) {
   std::array<double,5> a{},b{};
   for(int i=0;i<5;++i) {
      if(i&1){b[i]=measure(after,active);a[i]=measure(before,active);}
      else {a[i]=measure(before,active);b[i]=measure(after,active);}
      for(int j=0;j<5;++j)assert(before[j].snapshot()==after[j].snapshot());
   }
   std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());
   printf("HOST %s map frame median %.2f -> %.2f ns (delta %.2f ns)\n",active?"active":"idle",a[2],b[2],b[2]-a[2]);
 }
}
"""
with tempfile.TemporaryDirectory() as t:
    path=Path(t)
    (path/'fixture.cpp').write_text(fixture)
    compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
    cmd=([compiler,'/nologo','/EHsc','/std:c++17','/O2','/I'+str(root/'source/build/include'),'fixture.cpp',str(root/'android/app/jni/core_map_gestures.cpp'),'/Fe:test.exe']
         if compiler in ('cl','cl.exe') else
         [compiler,'-std=c++17','-pthread','-O2','-I'+str(root/'source/build/include'),'fixture.cpp',str(root/'android/app/jni/core_map_gestures.cpp'),'-o','test'])
    subprocess.run(cmd,cwd=path,check=True)
    subprocess.run([str(path/('test.exe' if compiler in ('cl','cl.exe') else 'test'))],cwd=path,check=True)

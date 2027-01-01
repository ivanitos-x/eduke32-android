"""Differential test of actual five old/new Android key producers using SDL headers."""
from pathlib import Path
import argparse, os, re, subprocess, tempfile
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2]);p.add_argument('--sdl-root',type=Path);p.add_argument('--baseline',default='804fca80792aae449e8500842019ee0d18e92cb2');a=p.parse_args();root=a.root.resolve();sdl=(a.sdl_root or root/'android/SDL').resolve()
def grab(text,name):
 m=re.search(r'(?:extern "C" )?(?:int|void|float) '+name+r'\([^\n]*\)\n\{',text);assert m,name
 i=m.end();depth=1
 while depth:
  c=text[i];depth+=int(c=='{')-int(c=='}');i+=1
 return text[m.start():i]
def old(path):return subprocess.check_output(['git','-C',str(root),'show',a.baseline+':'+path],encoding='utf-8')
def new(path):
 src=(root/path).read_text(encoding='utf-8')
 marker='#include "android_duke_sdl_input.inc"'
 if marker in src:
  src=src.replace(marker,(root/'source/build/include/android_duke_sdl_input.inc').read_text())
 return src
paths=[('duke','source/duke3d/src/in_android.cpp','AndroidKeyEvent'),('rr','android/migration-0.12/redneck-shared-input.cpp','AndroidKeyEvent'),('sw','android/app/jni/sw_android.cpp','AndroidKeyEvent'),('ex','android/migration-0.12/exhumed-android-input.cpp','AndroidKeyEvent'),('nb','android/app/jni/nblood_android.cpp','key')]
code=r'''
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <vector>
#include <array>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <cmath>
using Record=std::array<int,10>;
static std::vector<Record> trace;
static int pushed;
static char sdl_text[2];
#define LOGI(...) do {} while (0)
extern "C" SDL_Keycode SDLCALL SDL_GetKeyFromScancode(SDL_Scancode sc) {
 trace.push_back({1,int(sc)}); return SDL_Keycode(int(sc)^0x40000000);
}
extern "C" int SDLCALL SDL_PushEvent(SDL_Event *e) {
 if(e->type==SDL_TEXTINPUT)trace.push_back({2,int(e->type),e->text.text[0],int(e->text.timestamp),int(e->text.windowID)});
 else if(e->type==SDL_MOUSEMOTION)trace.push_back({4,int(e->type),e->motion.x,e->motion.y,int(e->motion.which),int(e->motion.state),e->motion.xrel,e->motion.yrel,int(e->motion.timestamp),int(e->motion.windowID)});
 else if(e->type==SDL_MOUSEBUTTONDOWN||e->type==SDL_MOUSEBUTTONUP)trace.push_back({5,int(e->type),int(e->button.which),e->button.button,e->button.state,e->button.clicks,e->button.x,e->button.y,int(e->button.timestamp),int(e->button.windowID)});
 else trace.push_back({2,int(e->type),int(e->key.state),int(e->key.keysym.scancode),int(e->key.keysym.sym),int(e->key.repeat),int(e->key.keysym.mod),int(e->key.timestamp),int(e->key.windowID),int(e->key.keysym.unused)});
 return pushed;
}
extern "C" Uint8 SDLCALL SDL_EventState(Uint32 t,int s){trace.push_back({3,int(t),s});return 0;}
extern "C" size_t SDLCALL SDL_strlcpy(char *dst,const char *src,size_t n){size_t len=strlen(src);if(n){size_t c=std::min(len,n-1);memcpy(dst,src,c);dst[c]=0;}return len;}
'''
code+=grab(new('android/app/jni/menu_android.cpp'),'AndroidPushKeyEvent')+'\n'
for game,path,name in paths:
 for label,src in [('old',old(path)),('new',new(path))]:
  code+=grab(src,name).replace(name+'(',game+'_'+label+'(')+'\n'
  if game in ('duke','rr'):
   for fn in ('AndroidMouseMenu','AndroidMouseMenuButton'):
    code+=grab(src,fn).replace(fn+'(',game+'_'+label+'_'+fn+'(')+'\n'
rr=paths[1][1]
base=subprocess.check_output(['git','-C',str(root),'show','e2e30dd64fa415cd9802c7ef286c6de64912f9cd:'+rr],encoding='utf-8')
code+=base[base.index('float const deadRegion'):base.index('//Need these NAN')].replace('analogCalibrate','legacyCalibrate')
code+=(root/'source/build/include/android_touch_input.h').read_text().replace('#pragma once','')
code+=grab(new(rr),'analogCalibrate')+'\n'
code+=r'''
int main(){
 int n=0,mouse=0;
 for(int ret:{-1,0,1}){
  pushed=ret;
  auto check=[&](auto old,auto now,auto x,auto y){
   trace.clear();old(x,y);auto before=trace;trace.clear();now(x,y);
   if(before!=trace||trace.size()!=1)abort();
   ++mouse;
  };
  for(float x:{-1024.75f,-.5f,0.f,.5f,1234.9f})for(float y:{-2.25f,0.f,768.5f}){
   check(duke_old_AndroidMouseMenu,duke_new_AndroidMouseMenu,x,y);
   check(rr_old_AndroidMouseMenu,rr_new_AndroidMouseMenu,x,y);
  }
  for(int state:{-1,0,1,2})for(int button:{-1,0,1,2,3,255,256}){
   check(duke_old_AndroidMouseMenuButton,duke_new_AndroidMouseMenuButton,state,button);
   check(rr_old_AndroidMouseMenuButton,rr_new_AndroidMouseMenuButton,state,button);
  }
 }
 int axes=0;
 auto axis=[&](float v){
  float a=legacyCalibrate(v),b=analogCalibrate(v);
  if(memcmp(&a,&b,sizeof(a)))abort();
  ++axes;
 };
 for(int i=-65536;i<=65536;++i)axis(i/32768.f);
 for(float v:{-.15f,.15f,-0.f,0.f}){axis(v);axis(std::nextafter(v,1.f));axis(std::nextafter(v,-1.f));}
 printf("Mouse traces %d, RR calibration samples %d PASS\n",mouse,axes);
 for(int ret: {-1,0,1}) for(int down: {-1,0,1,2,3,255}) for(int sc=0;sc<512;++sc) for(int ch: {0,1,65,127,128,255}){
  pushed=ret;
  auto compare=[&](auto old,auto now){trace.clear();int a=old(down,sc,ch);auto before=trace;trace.clear();int b=now(down,sc,ch);if(a!=b||before!=trace)abort();++n;};
  compare(duke_old,duke_new);compare(rr_old,rr_new);compare(sw_old,sw_new);compare(ex_old,ex_new);
  trace.clear();nb_old(SDL_Scancode(sc),down!=0);auto before=trace;trace.clear();nb_new(SDL_Scancode(sc),down!=0);if(before!=trace)abort();++n;
 }
 printf("Android key event differential: %d actual wrapper traces PASS\n",n);
}
'''
with tempfile.TemporaryDirectory(prefix='key-event-',dir=str(root) if (root/'native-proof.py').exists() else None) as tmp:
 tmp=Path(tmp);src=tmp/'test.cpp';src.write_text(code,encoding='utf-8');exe=tmp/('test.exe' if os.name=='nt' else 'test')
 if os.name=='nt':cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/I'+str(sdl/'include'),str(src),'/Fe:'+str(exe)]
 else:cmd=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-I'+str(sdl/'include'),str(src),'-o',str(exe)]
 subprocess.run(cmd,cwd=tmp,check=True);subprocess.run([str(exe)],cwd=tmp,check=True)

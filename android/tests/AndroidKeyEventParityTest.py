"""Differential test of actual five old/new Android key producers using SDL headers."""
from pathlib import Path
import argparse, os, re, subprocess, tempfile
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2]);p.add_argument('--sdl-root',type=Path);p.add_argument('--baseline',default='804fca80792aae449e8500842019ee0d18e92cb2');a=p.parse_args();root=a.root.resolve();sdl=(a.sdl_root or root/'android/SDL').resolve()
def grab(text,name):
 m=re.search(r'(?:extern "C" )?(?:int|void) '+name+r'\([^\n]*\)\n\{',text);assert m,name
 i=m.end();depth=1
 while depth:
  c=text[i];depth+=int(c=='{')-int(c=='}');i+=1
 return text[m.start():i]
def old(path):return subprocess.check_output(['git','-C',str(root),'show',a.baseline+':'+path],encoding='utf-8')
def new(path):return (root/path).read_text(encoding='utf-8')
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
code+=r'''
int main(){
 int n=0;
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

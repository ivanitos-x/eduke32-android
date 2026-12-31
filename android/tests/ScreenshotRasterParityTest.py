"""Exercise original screenshot entrypoints, comparing complete byte/callback traces."""
from pathlib import Path
import subprocess, tempfile, sys, hashlib

root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else "cl"
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    (d/"compat.h").write_text("""
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <cassert>
#include <vector>
using bssize_t = ptrdiff_t;
#define BMAX_PATH 256
#define Bsnprintf snprintf
#define Bmemcpy memcpy
#define Xmalloc malloc
#define Xfree free
#define Xstrdup _strdup
#define S_IFMT 0170000
#define S_IFDIR 0040000
#define S_IRWXU 0700
#define ATTRIBUTE(a)
struct Bstat { int st_mode; };
int Bstat(const char*, struct Bstat *);
inline void swapchar(uint8_t *x,uint8_t *y){ auto a=*x;*x=*y;*y=a; }
void OSD_Printf(const char *, ...);
""")
    (d/"build.h").write_text("""
#pragma once
#include "compat.h"
struct palette_t { char r,g,b,f; };
extern palette_t curpalettefaded[256];
extern int xdim,ydim,bytesperline;
extern intptr_t frameplace;
extern int ylookup[];
constexpr int REND_POLYMOST=1, GL_RGB=1, GL_UNSIGNED_BYTE=2;
int videoGetRenderMode();
bool in3dmode();
void videoBeginDrawing();
void videoEndDrawing();
void glReadPixels(int,int,int,int,int,int,uint8_t*);
using buildvfs_FILE = void *;
struct OutputFileCounter {
    uint16_t count=0;
    buildvfs_FILE opennextfile(char*,char*);
    buildvfs_FILE opennextfile_withext(char*,const char*);
};
struct FakeOSD { struct {char buf[32];} version; };
extern FakeOSD *osd;
""")
    (d/"vfs.h").write_text("""
#pragma once
#include "build.h"
bool buildvfs_exists(const char*);
buildvfs_FILE buildvfs_fopen_write(const char*);
int buildvfs_mkdir(const char*,int);
int buildvfs_fclose(buildvfs_FILE);
size_t buildvfs_fwrite(const void*,size_t,size_t,buildvfs_FILE);
int buildvfs_fputc(int,buildvfs_FILE);
""")
    (d/"pngwrite.h").write_text("""
#pragma once
#include "build.h"
constexpr int PNG_TRUECOLOR=2,PNG_INDEXED=3;
void png_set_pal(uint8_t*,int);
void png_set_text(const char*,const char*);
int png_write(buildvfs_FILE,int,int,int,uint8_t*);
""")
    for h in ("editor.h","communityapi.h"): (d/h).write_text("")
    (d/"screenshot.h").write_text((root/"source/build/include/screenshot.h").read_text())
    (d/"test.cpp").write_text(r"""
#include "build.h"
#include "screenshot.h"
#include <cstdarg>
#include <fcntl.h>
#include <io.h>
#include <string>
#include <algorithm>
palette_t curpalettefaded[256];
int xdim,ydim,bytesperline,ylookup[400];
intptr_t frameplace;
FakeOSD osd_data{{"test-version"}}; FakeOSD *osd=&osd_data;
static int mode=0,dirMode=0,collision=0; static bool in3d=true,openFail=false;
static std::vector<uint8_t> trace;
static void bytes(void const *p,size_t n){
    if(n) trace.insert(trace.end(),static_cast<uint8_t const*>(p),static_cast<uint8_t const*>(p)+n);
}
static void ev(int i){bytes(&i,sizeof(i));}
static void txt(char const *s){int n=int(strlen(s));ev(n);bytes(s,n);}
int Bstat(const char* s, struct Bstat *st){ev(1);txt(s);st->st_mode=S_IFDIR;return dirMode==0?0:-1;}
int buildvfs_mkdir(const char*s,int m){ev(2);txt(s);ev(m);return dirMode==1?0:-1;}
bool buildvfs_exists(const char*s){ev(3);txt(s);if(collision>0){--collision;return true;}return false;}
buildvfs_FILE buildvfs_fopen_write(const char*s){ev(4);txt(s);return openFail?nullptr:reinterpret_cast<void*>(1);}
int buildvfs_fclose(buildvfs_FILE){ev(5);return 0;}
size_t buildvfs_fwrite(void const *p,size_t n,size_t count,buildvfs_FILE){ev(6);ev(int(n));ev(int(count));bytes(p,n*count);return count;}
int buildvfs_fputc(int ch,buildvfs_FILE){uint8_t c=uint8_t(ch);ev(7);bytes(&c,1);return c;}
void OSD_Printf(const char*f,...){char b[1024];va_list v;va_start(v,f);vsnprintf(b,sizeof(b),f,v);va_end(v);ev(8);txt(b);}
int videoGetRenderMode(){return mode;}
bool in3dmode(){return in3d;}
void videoBeginDrawing(){ev(9);}
void videoEndDrawing(){ev(10);}
void glReadPixels(int,int,int x,int y,int f,int t,uint8_t*p){
    ev(11);ev(x);ev(y);ev(f);ev(t);
    for(int i=0;i<3*x*y;i++)p[i]=uint8_t(i*173+x*7+y*11);
}
void png_set_pal(uint8_t*p,int n){ev(12);ev(n);bytes(p,n*3);}
void png_set_text(const char*k,const char*v){ev(13);txt(k);txt(v);}
int png_write(buildvfs_FILE,int x,int y,int type,uint8_t*p){ev(14);ev(x);ev(y);ev(type);bytes(p,x*y*(type==2?3:1));return 0;}
int main(){
    _setmode(_fileno(stdout),_O_BINARY);
    for(int j=0;j<256;j++)curpalettefaded[j]={char(j),char(255-j),char(j*7),char(j*3)};
    for(int c=0;c<480;c++){
        xdim=1+(c*17)%37;ydim=1+(c*7)%34;bytesperline=xdim+(c%7);
        std::vector<uint8_t> fb(bytesperline*ydim);
        for(size_t i=0;i<fb.size();i++)fb[i]=uint8_t(i*31+c);
        for(int i=0;i<ydim;i++)ylookup[i]=i*bytesperline;
        frameplace=reinterpret_cast<intptr_t>(fb.data());
        mode=(c>>1)&1;in3d=(c%13)!=0;
        dirMode=c%3;collision=c%4==0?2:0;openFail=c%11==0;
        strcpy(screenshot_dir,c%7?"screenshots":"");
        ev(c);
        ev(c&1?videoCaptureScreen("shot0000.png",c%5!=0):videoCaptureScreenTGA("shot0000.png",c%5!=0));
    }
    fwrite(trace.data(),1,trace.size(),stdout);
}
""")
    src=root/"source/build/src/screenshot.cpp"
    exe=d/"out.exe"
    cmd=[compiler,"/nologo","/std:c++17","/EHsc","/O2","/J","/D_USE_MATH_DEFINES","/DUSE_OPENGL=1","/I"+str(d),
         "/I"+str(root/"source/build/include"),str(src),str(d/"test.cpp"),"/Fe:"+str(exe)]
    subprocess.run(cmd,cwd=d,check=True)
    old=subprocess.check_output([str(exe)],cwd=d)
    subprocess.run(cmd+["/DEDUKE_SHARED_SCREENSHOT_RASTER=1",str(root/"android/app/jni/core_screenshot_raster.cpp")],cwd=d,check=True)
    new=subprocess.check_output([str(exe)],cwd=d)
    assert old==new, (len(old),len(new))
    print("480 actual screenshot entrypoint traces byte exact:",len(old),hashlib.sha256(old).hexdigest())

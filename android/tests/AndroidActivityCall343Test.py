"""Compile exact shared JNI call routes against a synthetic local-ref/failure spy."""
from pathlib import Path
import os,sys,tempfile,subprocess
root=Path(__file__).resolve().parents[2]
jni=root/'android/app/jni'
def fn(src,anchor):
    a=src.index(anchor); b=src.index('{',a); depth=1; i=b+1
    while depth:
        if src[i]=='{': depth+=1
        if src[i]=='}': depth-=1
        i+=1
    return src[a:i]
menu=(jni/'menu_android.cpp').read_text()
host=(jni/'android_host.cpp').read_text()
music=(jni/'core_music.cpp').read_text()
mock=r"""
#pragma once
#include <cassert>
#include <cstdint>
#include <cstdarg>
#include <map>
#include <string>
#include <type_traits>
using jobject=void*; using jclass=void*; using jmethodID=void*; using jint=int; using jintArray=void*;
// 1: no JNIEnv; 2: no Activity; 3: Activity throws; 4: null class;
// 5: class throws; 6: absent method; 7: method throws; 8: call throws;
// 9: pre-existing exception; 10: non-null object plus pending exception;
// 11: array length throws; 12: array copy throws; 13: asset conversion throws.
inline int fail=0, next=0, generation=0, calls=0, logs=0, clear=0, assets=0, opens=0, closes=0;
inline bool pending=false;
inline std::map<void*,int> refs;
inline void* ref(){auto x=reinterpret_cast<void*>(intptr_t(++next));refs[x]=generation;return x;}
inline void check(void* id){assert(!pending && id && refs.count(id)&&refs.at(id)==generation);}
struct JNIEnv {
 bool ExceptionCheck(){return pending;}
 void ExceptionClear(){assert(pending);pending=false;++clear;}
 void DeleteLocalRef(void* x){assert(x&&refs.erase(x)==1);}
 void* GetObjectClass(void* a){check(a);if(fail==4)return 0;if(fail==5){pending=true;return 0;}return ref();}
 void* GetMethodID(void* c,const char*,const char*){check(c);if(fail==6)return 0;if(fail==7){pending=true;return 0;}return reinterpret_cast<void*>(uintptr_t(100));}
 template<class... A> void CallVoidMethod(void* a,void* m,A...){check(a);assert(m==reinterpret_cast<void*>(uintptr_t(100)));++calls;if(fail==8)pending=true;}
 template<class... A> bool CallBooleanMethod(void* a,void* m,A... args){CallVoidMethod(a,m,args...);return true;}
 int CallIntMethod(void* a,void* m){CallVoidMethod(a,m);return 90;}
 void* CallObjectMethod(void* a,void* m){CallVoidMethod(a,m);if(fail==8)return 0;if(fail==10)pending=true;return ref();}
 int GetArrayLength(void* a){check(a);if(fail==11)pending=true;return 2;}
 void GetIntArrayRegion(void* a,int start,int n,int *d){check(a);assert(start==0&&n<=2);if(fail==12){pending=true;return;}for(int i=0;i<n;i++)d[i]=60+30*i;}
};
inline JNIEnv spy;
inline void* SDL_AndroidGetJNIEnv(){return fail==1?nullptr:&spy;}
inline void* SDL_AndroidGetActivity(){assert(!pending);if(fail==2)return 0;if(fail==3){pending=true;return 0;}return ref();}
"""
stub=r"""
#include "android_activity_call.h"
#include <algorithm>
#include <cstdio>
#include <sys/stat.h>
using off64_t=long long;
constexpr int SDL_LOG_CATEGORY_APPLICATION=0,AASSET_MODE_STREAMING=0;
void SDL_LogError(int,const char*){++logs;}
struct AssetManager{};struct Asset{};
AssetManager manager;Asset asset;
AssetManager* AAssetManager_fromJava(JNIEnv*,void* id){check(id);++assets;if(fail==13)pending=true;return &manager;}
Asset* AAssetManager_open(AssetManager*,const char*,int){assert(!pending);++opens;return &asset;}
long long AAsset_getLength64(Asset*){return 0;}
int AAsset_read(Asset*,void*,size_t){assert(false);return 0;}
void AAsset_close(Asset*){++closes;}
template<class F>bool AndroidWriteFileAtomically(const char*,F){assert(false);return false;}
#ifndef S_ISREG
#define S_ISREG(m) ((m)&_S_IFREG)
#endif
using Operation=int;
"""
test=r"""
void reset(int mode){assert(refs.empty()&&!pending);fail=mode;++generation;calls=logs=clear=assets=opens=closes=0;pending=(mode==9);}
void done(){assert(refs.empty()&&!pending);}
bool attempted(int m){return m==0||m==8||m>=10;}
int main(){
 static_assert(!std::is_copy_constructible_v<AndroidActivityCall>);
 for(int repeat=0;repeat<100;++repeat)for(int m=0;m<=13;++m){
  reset(m);bool ok=control(1,2,3,true);assert(ok==(attempted(m)&&m!=8));assert(calls==attempted(m));done();
  reset(m);AndroidOpenControlLayout();assert(calls==attempted(m));done();
  reset(m);{GameActivity g;g.set("demo",22);}assert(calls==attempted(m));done();
  reset(m);int rates[2]={-1,-1};int n=AndroidMenuFrameRates(rates,2);
  bool good=attempted(m)&&m!=8&&m!=10&&m!=11&&m!=12;
  assert(n==(good?2:1)&&rates[0]==60);if(good)assert(rates[1]==90);done();
  reset(m);assert(AndroidMenuCurrentRefreshRate()==(attempted(m)&&m!=8?90:60));done();
  reset(m);assert(!AndroidInstallBundledSoundFont("unused-fixture"));assert(assets==(attempted(m)&&m!=8&&m!=10));assert(opens==closes&&opens==(attempted(m)&&m!=8&&m!=10&&m!=13));done();
 }
 puts("PASS 8400 exact shared callback routes: activity/class/method/Java errors, local refs, fallbacks, asset ownership, sequential generations");
}
"""
body=(fn(menu,'struct GameActivity : AndroidActivityCall')+';\n'+
      fn(menu,'int AndroidMenuFrameRates(')+'\n'+fn(menu,'int AndroidMenuCurrentRefreshRate(')+'\n'+
      fn(host,'extern "C" void AndroidOpenControlLayout(')+'\n'+
      fn(host,'extern "C" bool AndroidInstallBundledSoundFont(')+'\n'+fn(music,'bool control('))
with tempfile.TemporaryDirectory(prefix='activity-callback-') as d:
    d=Path(d);(d/'jni.h').write_text(mock);(d/'SDL_system.h').write_text('#include "jni.h"\n')
    (d/'test.cpp').write_text(stub+body+test)
    subprocess.run(['cl','/nologo','/EHsc','/std:c++17','/I'+str(d),'/I'+str(jni),str(d/'test.cpp'),'/Fe:test.exe'],cwd=d,check=True)
    subprocess.run([str(d/'test.exe')],cwd=d,check=True)

"""Pinned parser, exact shared client/core, ordered diagnostics and mutable buffer parity."""
from pathlib import Path
import subprocess, tempfile, sys, hashlib
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
path='source/mact/src/scriplib.cpp'
base=subprocess.check_output(['git','show','b402851f3:'+path],cwd=root).decode('utf-8')
start=base.index('int32_t SCRIPT_ParseBuffer(');end=base.index('\n}',start)+2
ref=base[start:end]; assert hashlib.sha256(ref.encode()).hexdigest()=='a5495084664f054f5cb72dc730d5685e200510835c7ae25f8e6f2881f3570488'
ref=ref.replace('SCRIPT_ParseBuffer(', 'ReferenceParseBuffer(',1)
client=(root/path).read_text();start=client.index('#include "android_script_parse.h"');end=client.index('\n}',client.index('int32_t SCRIPT_ParseBuffer(',start))+2
wrapper=client[start:end]
fixture=r"""
#include "compat.h"
#include "android_script_parse.h"
#include <vector>
#include <string>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
namespace loguru { void log_and_abort(int, char const *, char const *, unsigned, char const *, ...) { std::abort(); } }
static std::vector<std::string> events;
static int32_t (*activeParse)(int32_t,char *,int32_t);
static bool nested=false;
static void saveLog(char const *severity,char const *fmt,...) {char buf[256];va_list args;va_start(args,fmt);std::vsnprintf(buf,sizeof buf,fmt,args);va_end(args);events.emplace_back(std::string(severity)+":"+buf);}
#undef DLOG_F
#define DLOG_F(severity,...) saveLog(#severity,__VA_ARGS__)
static void SCRIPT_AddSection(int32_t h,char const *s){events.emplace_back("S:"+std::to_string(h)+":"+s);}
static void SCRIPT_AddEntry(int32_t h,char const *s,char const *k,char const *v){events.emplace_back("E:"+std::to_string(h)+":"+s+":"+k+":"+v);if(h==1 && !nested){nested=true;char input[]="[Other]\nchild=world\r\n!\n";int r=activeParse(2,input,int(sizeof(input)-1));events.push_back("nestedRet:"+std::to_string(r));nested=false;}}
@REFERENCE@
@WRAPPER@
static void require(bool b){if(!b){std::fprintf(stderr,"Script parity error\n");std::abort();}}
struct Result{int rv;std::vector<std::string> events;std::vector<char> buf;};
static Result run(int32_t(*fn)(int32_t,char*,int32_t),std::string const &input,int len,bool nullBuf=false){activeParse=fn;events.clear();std::vector<char> b(input.size()+64,0x55);std::memcpy(b.data()+32,input.data(),input.size());b[32+input.size()]=0;int ret=fn(1,nullBuf?nullptr:b.data()+32,len);return {ret,events,b};}
static void compare(std::string const &input,int len,bool nullBuf=false){auto a=run(ReferenceParseBuffer,input,len,nullBuf),b=run(SCRIPT_ParseBuffer,input,len,nullBuf);require(a.rv==b.rv && a.events==b.events && a.buf==b.buf);}
int main(){std::vector<std::string> initial={"", "a=1\n", "[A]\r\nkey = x\r\nkey=\t  y  \n", ";comment\n[a]\nname;bad\n", "[unterminated\n!illegal\n#hash\n", "[s]ignored\nkey=without newline", "a=\nzero= \t\n invalid!\n", "[\xc3\x84]\nalpha=\xc3\xa9\n\xc3\x89=bad\r",std::string("a=hi\0there\n",11),"[s\rfoo=bar\r\n\t\t[other]\nname = x ; comment\n"};int n=0;for(auto const &v:initial){for(size_t len=0;len<=v.size();len++){compare(v,int(len));n++;}}compare("",-1);compare("",0,true);n+=2;
 std::mt19937 rng(59671);char const choices[]="abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890;#[]\t \n\r=!_";for(int i=0;i<1024;i++){std::string v;for(int j=int(rng()%128);j>0;j--)v+=choices[rng()%(sizeof choices-1)];compare(v,int(v.size()));n++;}
 std::printf("PASS %d input/length cases, mutable byte guards, ordered section/entry/diagnostics and nested independent context parity\n",n);}
"""
with tempfile.TemporaryDirectory() as tmp:
 t=Path(tmp);(t/'fixture.cpp').write_text(fixture.replace('@REFERENCE@',ref).replace('@WRAPPER@',wrapper),encoding='utf-8')
 support=[str(root/'source/build/src'/unit) for unit in ('smmalloc.cpp','smmalloc_generic.cpp','smmalloc_tls.cpp')]
 args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/DNDEBUG','/DNOASM=1','/DEDUKE_SHARED_SCRIPT_PARSE=1','/I'+str(root/'source/build/include'),'/I'+str(root/'source/voidwrap/include'),str(t/'fixture.cpp'),str(root/'android/app/jni/core_script_parse.cpp'),*support,'/Fe:'+str(t/'parity.exe')]
 subprocess.run(args,cwd=t,check=True);subprocess.run([str(t/'parity.exe')],cwd=t,check=True)

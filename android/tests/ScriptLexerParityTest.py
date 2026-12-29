"""Exact scriptfile lexer parity against the pinned independent source oracle."""
from pathlib import Path
import hashlib, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
source=subprocess.check_output(['git','show','5b55da437:source/build/src/scriptfile.cpp'],cwd=root).decode()
a=source.index('#define ISWS')
b=source.index('#include "scriptfile_preparse_client.inc"',a)
c=source.index('int scriptfile_eof(scriptfile *sf)\n{',b)
d=source.index('#define SYMBTABSTARTSIZE',c)
with tempfile.TemporaryDirectory(prefix='scriptlexer-') as temp:
    work=Path(temp)
    (work/'reference.inc').write_text(source[a:b]+source[c:d])
    (work/'compat.h').write_text('#include <cstddef>\n#include <cstdint>\n#include <cstdlib>\n#include <cctype>\n#include <cmath>\n#define Bstrtol strtol\n')
    fixture=work/'fixture.cpp'
    fixture.write_text(r'''
#include "compat.h"
#include "scriptfile.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <array>
#include <random>

std::vector<std::string> errors;
static int owner;
static void record(const char *fmt,...)
{
    char msg[1024];
    va_list args;va_start(args,fmt);vsnprintf(msg,sizeof(msg),fmt,args);va_end(args);
    errors.emplace_back(msg);
}
#define LOG_F(level,fmt,...) record(fmt,__VA_ARGS__)
int32_t scriptfile_getsymbolvalue(char const *name,int32_t *value)
{
    if(!strcmp(name,"symbol")) {*value=owner;return 1;}
    if(!strcmp(name,"ZERO")) {*value=0;return 1;}
    return 0;
}
#ifdef CANDIDATE
#define EDUKE_SHARED_SCRIPT_PREPARSE 1
#include "scriptfile_lexer_client.inc"
#elif defined(LOCAL)
#include "scriptfile_lexer_client.inc"
#else
#include "reference.inc"
#endif

template<class T> void emit(std::ofstream &out,T value) {out.write((const char*)&value,sizeof(value));}
struct Context {
    std::vector<char> data;
    int32_t lineoffs[5]{0,3,7,13,99};
    char name[32]{};
    scriptfile sf{};
    Context(std::string const &text,int id) : data(text.begin(),text.end()) {
        data.insert(data.end(),{0,0,0});
        snprintf(name,sizeof(name),"context-%d.def",id);
        sf.textbuf=sf.textptr=sf.ltextptr=data.data();sf.eof=data.data()+data.size()-2;
        sf.textlength=uint32_t(data.size()-1);sf.filename=name;sf.linenum=5;sf.lineoffs=lineoffs;
    }
    long off(char const *p) {return p?long(p-data.data()):-1;}
};
void step(std::ofstream &out,Context &c,unsigned op,int id)
{
    owner=id;errors.clear();
    int32_t value=0x6badf00d;double number=-123456.25;
    char *ptr=nullptr;
    int ret=777;
    switch(op%8) {
    case 0: ptr=scriptfile_gettoken(&c.sf);break;
    case 1: ret=scriptfile_getstring(&c.sf,&ptr);break;
    case 2: ret=scriptfile_getnumber(&c.sf,&value);break;
    case 3: ret=scriptfile_getdouble(&c.sf,&number);break;
    case 4: ret=scriptfile_getsymbol(&c.sf,&value);break;
    case 5: ret=scriptfile_getbraces(&c.sf,&ptr);break;
    case 6: ret=scriptfile_eof(&c.sf);break;
    case 7: ret=scriptfile_getlinum(&c.sf,c.sf.textptr);break;
    }
    emit(out,ret);emit(out,value);emit(out,number);
    emit(out,c.off(ptr));emit(out,c.off(c.sf.textptr));emit(out,c.off(c.sf.ltextptr));
    emit(out,errors.size());
    for(auto const &e:errors){emit(out,e.size());out.write(e.data(),e.size());}
}
int main(int argc,char **argv)
{
    if(argc!=2) return 1;
    std::ofstream out(argv[1],std::ios::binary);
    std::vector<std::string> tokens={"","0","000","000123","010","-010","0xFF","+0x9","12abc","word",
        "+","-",".","1.2","1e2","1.0e2","1.2E-3","1e+2","1.2E+3","1.2.3","3e","3e-","-0.0","+.45",
        "symbol","ZERO","missing","{","}","{abc{d}e}","{broken","{{}}","a b","  ","0XAB","-42","1.2e10"};
    for(auto const &t:tokens) for(unsigned op=0;op<8;++op) {
        Context c(t,op);step(out,c,op,100+op);
        step(out,c,0,100+op);step(out,c,1,100+op);
    }
    std::mt19937 rng(0x76a53);
    for(int test=0;test<384;++test){
        std::string a,b;
        for(int i=0;i<8;++i){a+=tokens[rng()%tokens.size()];a.push_back(0);b+=tokens[rng()%tokens.size()];b.push_back(0);}
        Context left(a,1),right(b,2);
        for(unsigned j=0;j<32;++j){step(out,left,rng()%8,23);step(out,right,rng()%8,-41);}
    }
    return out?0:1;
}
''')
    include=root/'source/build/include'
    traces=[]
    for label,flags in [('reference',[]),('local',['/DLOCAL=1']),('candidate',['/DCANDIDATE=1',str(root/'android/app/jni/core_script_lexer.cpp')])]:
        exe=work/(label+'.exe');out=work/(label+'.trace')
        subprocess.run([compiler,'/nologo','/std:c++17','/EHsc','/O2','/I'+temp,'/I'+str(include),str(fixture),*flags,'/Fe:'+str(exe)],cwd=work,check=True)
        subprocess.run([exe,out],cwd=work,check=True,timeout=20)
        traces.append(out.read_bytes())
    assert traces[0]==traces[1]==traces[2], 'lexer return, numeric, error diagnostic, line or cursor state differs'
    print(f'PASS exact lexer scalar/token/brace/error/cursor trace across 384 interleaved contexts and fixed quirks ({len(traces[0])} bytes, SHA256 {hashlib.sha256(traces[0]).hexdigest()})')


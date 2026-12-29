"""Compare bounded common compatibility path/token functions to pinned legacy source."""
from pathlib import Path
import re, subprocess, tempfile, sys
root=Path(__file__).resolve().parents[2]
compiler=sys.argv[1] if len(sys.argv)>1 else 'cl'
old=subprocess.check_output(['git','show','d05f83ab66733764bae2639049ed53c57674ac0d:source/build/src/compat.cpp'],cwd=root).decode()
path=re.search(r'int32_t Bcorrectfilename\(.*?\n\}',old,re.S).group()
token=re.search(r'char \*Bstrtoken\(.*?\n\}',old,re.S).group()
path=path.replace('Bcorrectfilename(char *filename, int32_t removefn)','RefPath(char *filename, int32_t removefn, bool windows)').replace('Bstrtoken','RefToken').replace('#ifdef _WIN32\n        ','if (windows) ').replace('\n#endif','')
token=token.replace('Bstrtoken','RefToken')
current=(root/'source/build/src/compat.cpp').read_text()
wrappers='\n'.join(re.search(pattern,current,re.S).group() for pattern in (r'int32_t Bcorrectfilename\(.*?\n\}',r'char \*Bstrtoken\(.*?\n\}'))
fixture=r"""
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <random>
#include <algorithm>
#include "android_compat_path.h"
#include "compat_path_kernel.inc"
#define Xstrdup _strdup
#define Xfree free
#define Bstrchr strchr
using std::max;
#include "reference.inc"
#include "wrappers.inc"
#undef Xfree
#undef Xstrdup
#define check(ok) do { if(!(ok)) { std::fprintf(stderr,"FAIL line %d\n", __LINE__); std::abort(); } } while(0)
static unsigned paths, tokens, deep;
static void same_path(const std::string &input, bool windows, int remove)
{
    std::vector<char> ref(input.size()+10, '\x6a'), shared=ref, fallback=ref;
    memcpy(ref.data()+2,input.c_str(),input.size()+1);
    shared=ref;fallback=ref;
    check(RefPath(ref.data()+2,remove,windows)==0);
    check(AndroidCompatCorrectFilename(shared.data()+2,remove,windows)==0);
    check(compatCorrectFilename(fallback.data()+2,remove,windows)==0);
    if(strcmp(ref.data()+2,shared.data()+2)||strcmp(ref.data()+2,fallback.data()+2)) std::fprintf(stderr,"input %s, mode %d/%d: ref=%s shared=%s fallback=%s\n",input.c_str(),int(windows),remove,ref.data()+2,shared.data()+2,fallback.data()+2);
    check(!strcmp(ref.data()+2,shared.data()+2)&&!strcmp(ref.data()+2,fallback.data()+2));
    // Contents after the result NUL are not part of the path contract.
    // Guard the entire original input allocation, including legacy spare byte.
    for (auto const *buf : {&shared,&fallback}) { check((*buf)[0]=='\x6a'&&(*buf)[1]=='\x6a');for(size_t i=input.size()+4;i<buf->size();i++)check((*buf)[i]=='\x6a'); }
    if(windows) { auto wrapper=ref; memcpy(wrapper.data()+2,input.c_str(),input.size()+1);Bcorrectfilename(wrapper.data()+2,remove);check(!strcmp(wrapper.data()+2,ref.data()+2)); }
    ++paths;
}
static intptr_t offset(char *p,char *base) { return p ? p-base : -1; }
static void same_token(const std::string &input,const std::string &delim,int chop)
{
    std::vector<char> a(input.begin(),input.end());a.push_back(0);auto b=a,c=a,d=a;
    char *x=nullptr,*y=nullptr,*z=nullptr,*w=nullptr;
    for(unsigned i=0;i<=input.size()+2;i++) {
        char *p=RefToken(i?nullptr:a.data(),delim.c_str(),&x,chop);
        char *q=AndroidCompatStrToken(i?nullptr:b.data(),delim.c_str(),&y,chop);
        char *r=compatStrToken(i?nullptr:c.data(),delim.c_str(),&z,chop);
        char *s=Bstrtoken(i?nullptr:d.data(),delim.c_str(),&w,chop);
        check(offset(p,a.data())==offset(q,b.data())&&offset(p,a.data())==offset(r,c.data())&&offset(p,a.data())==offset(s,d.data()));
        check(offset(x,a.data())==offset(y,b.data())&&offset(x,a.data())==offset(z,c.data())&&offset(x,a.data())==offset(w,d.data()));
        check(a==b&&a==c&&a==d);
        if(!p) break;
    }
    check(RefToken(a.data(),delim.c_str(),nullptr,chop)==nullptr);
    check(AndroidCompatStrToken(a.data(),delim.c_str(),nullptr,chop)==nullptr);
    check(Bstrtoken(a.data(),delim.c_str(),nullptr,chop)==nullptr);
    ++tokens;
}
static void deep_path(unsigned count,bool windows,int remove,bool absolute,bool trailing,bool popAll)
{
    char sep=windows?'\\':'/'; std::string in=absolute?std::string(1,sep):"",want=absolute?"/":"";
    for(unsigned i=0;i<count;i++){if(i){in+=sep;want+='/';}in+='x';want+='x';}
    if(popAll){for(unsigned i=0;i<count;i++){in+=sep;in+="..";}want=absolute?"/":"";}
    if(trailing){in+=sep;if(!popAll||!absolute)want+='/';}
    else if(remove){if(!popAll){want.resize(want.size()-1);if(want.size()&&want.back()=='/'&&!(absolute&&want.size()==1))want.pop_back();}if(!(absolute&&want=="/"))want+='/';}
    auto n=in.size();std::vector<char>a(n+10,'\x6a');memcpy(a.data()+2,in.c_str(),n+1);auto b=a;
    AndroidCompatCorrectFilename(a.data()+2,remove,windows);compatCorrectFilename(b.data()+2,remove,windows);
    if(want!=a.data()+2)std::fprintf(stderr,"deep mode %u/%d/%d/%d/%d/%d expected %s got %s\n",count,int(windows),remove,int(absolute),int(trailing),int(popAll),want.c_str(),a.data()+2);
    check(a==b&&want==a.data()+2&&a[0]=='\x6a'&&a[1]=='\x6a');
    for(size_t i=n+4;i<a.size();i++)check(a[i]=='\x6a');
    ++deep;
}
int main(){
    std::mt19937 rng(0xc0de);
    const char *parts[]={"", ".", "..", "...", "a", "a b", "C:", "z.dat", "é", "q\\r", "x"};
    for(unsigned k=0;k<4000;k++){
        std::string s;
        for(unsigned i=0,n=rng()%30;i<n;i++){s+=parts[rng()%11];if(rng()%3)s+=(rng()%2)?'/':'\\';}
        for(bool windows:{false,true})for(int remove:{0,1})same_path(s,windows,remove);
        for(int chop:{0,1})same_token(s,"/\\.",chop);
    }
    for(auto s:{"", "/", "\\", "a", "..", "a/../", "////", "a\\b\\..\\c", "../a//b/.."})
        for(bool windows:{false,true})for(int remove:{0,1})same_path(s,windows,remove);
    for(auto s:{"", "a.b", "...", "a\rb\nc", "a b c", "\x80\xff"})for(auto delim:{"", ".", " \r\n", "\x80\xff"})for(int chop:{0,1})same_token(s,delim,chop);
    for(unsigned n=65;n<=128;n++)for(bool windows:{false,true})for(int remove:{0,1})for(bool absolute:{false,true})for(bool trailing:{false,true})for(bool popAll:{false,true})deep_path(n,windows,remove,absolute,trailing,popAll);
    std::printf("PASS %u pinned safe-path cases, %u token/cursor cases, %u deep-path canary cases\n",paths,tokens,deep);
}
"""
with tempfile.TemporaryDirectory(prefix='compat-path-') as tmp:
    t=Path(tmp)
    (t/'reference.inc').write_text('char *RefToken(char*, const char*, char**, int);\n'+path+'\n'+token,encoding='utf8')
    (t/'wrappers.inc').write_text(wrappers,encoding='utf8')
    (t/'fixture.cpp').write_text(fixture,encoding='utf8')
    for shared in (False,True):
        d=t/('shared' if shared else 'fallback');d.mkdir()
        args=[compiler,'/nologo','/std:c++20','/EHsc','/J','/O2','/utf-8','/I'+str(t),'/I'+str(root/'source/build/include'),'/I'+str(root/'source/build/src')]
        if shared:args+=['/DEDUKE_SHARED_COMPAT_PATH=1']
        exe=d/'path.exe'
        subprocess.run(args+[str(t/'fixture.cpp'),str(root/'android/app/jni/core_compat_path.cpp'),'/Fe:'+str(exe)],cwd=d,check=True)
        subprocess.run([str(exe)],cwd=d,check=True)

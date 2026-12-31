"""Exhaustively exercise actual old/new shared Polymer light invalidation bodies."""
from pathlib import Path
import re, subprocess, sys, tempfile
root=Path(__file__).resolve().parents[2]
source='source/build/src/polymer.cpp'
old=subprocess.check_output(['git','show','4b5f74f7a88185a6ed85e3098950b6a524ea67fa:'+source],cwd=root).decode()
new=(root/source).read_text(encoding='utf-8')
header=(root/'source/build/include/prlights.h').read_text()
limit=lambda name:int(re.search(r'^#define\s+'+name+r'\s+(\d+)',header,re.M)[1])
plane_max=limit('PR_MAXPLANELIGHTS'); light_max=limit('PR_MAXLIGHTS')
assert plane_max==32 and light_max==1024
def function(text,name):
    a=text.index('static FORCE_INLINE void polymer_invalidateplanelights(')
    b=text.index('\n}',a)+2
    return text[a:b].replace('polymer_invalidateplanelights',name)
legacy=function(old,'legacy')
fixed=function(new,'fixed')
condition='((unsigned)plane.lights[i] < PR_MAXPLANELIGHTS)'
assert condition in legacy and fixed==legacy.replace('void legacy','void fixed').replace(condition,condition.replace('PR_MAXPLANELIGHTS','PR_MAXLIGHTS'))
code=f"""
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <climits>
#define PR_MAXPLANELIGHTS {plane_max}
#define PR_MAXLIGHTS {light_max}
#define FORCE_INLINE inline
struct _prplane {{ int lightcount; int16_t lights[PR_MAXPLANELIGHTS]; }};
struct _prlight {{ struct {{ bool active, invalidate; }} flags; }};
static _prlight prlights[PR_MAXLIGHTS];
"""+legacy+"\n"+fixed+r"""
static void require(bool ok){if(!ok)std::abort();}
int main()
{
    int misses=0;
    for(int id=INT16_MIN;id<=INT16_MAX;++id)
        for(int active=0;active<2;++active)
        {
            _prplane plane{}; plane.lightcount=1; plane.lights[0]=int16_t(id);
            memset(prlights,0,sizeof(prlights));
            if(id>=0 && id<PR_MAXLIGHTS)prlights[id].flags.active=active;
            legacy(plane);
            for(int k=0;k<PR_MAXLIGHTS;++k)
                require(prlights[k].flags.invalidate==(id==k&&active&&id<PR_MAXPLANELIGHTS));
            if(id>=PR_MAXPLANELIGHTS && id<PR_MAXLIGHTS && active)++misses;
            memset(prlights,0,sizeof(prlights));
            if(id>=0 && id<PR_MAXLIGHTS)prlights[id].flags.active=active;
            fixed(plane);
            for(int k=0;k<PR_MAXLIGHTS;++k)
                require(prlights[k].flags.invalidate==(id==k&&active));
        }
    require(misses==PR_MAXLIGHTS-PR_MAXPLANELIGHTS);
    // Mixed full plane, repeated IDs, inactive light, negative and upper bound.
    memset(prlights,0,sizeof(prlights));
    for(auto &l:prlights)l.flags.active=true;
    prlights[43].flags.active=false;
    prlights[17].flags.invalidate=true; // untouched outside the plane
    _prplane plane{};plane.lightcount=PR_MAXPLANELIGHTS;
    for(int i=0;i<PR_MAXPLANELIGHTS;++i)plane.lights[i]=int16_t(32+i);
    plane.lights[0]=-1;plane.lights[1]=PR_MAXLIGHTS;plane.lights[2]=1023;plane.lights[3]=1023;
    fixed(plane);
    for(int i=0;i<PR_MAXLIGHTS;++i)
        require(prlights[i].flags.invalidate==(i==17||i==1023||(i>=36&&i<64&&i!=43)));
    std::printf("PASS 131072 signed16 ID/activity traces, %d repaired valid IDs; mixed full plane exact\n",misses);
}
"""
cl=sys.argv[1] if len(sys.argv)>1 else 'cl'
with tempfile.TemporaryDirectory(prefix='polymer-light-invalidate-') as tmp:
    w=Path(tmp); f=w/'bounds.cpp'; f.write_text(code)
    out=w/'bounds.exe'; subprocess.run([cl,'/nologo','/O2','/EHsc','/std:c++17',str(f),'/Fe:'+str(out)],cwd=w,check=True)
    subprocess.run([str(out)],cwd=w,check=True,timeout=30)

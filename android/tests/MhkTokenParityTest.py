"""Run Debug 317's engineLoadMHK and both candidate routes on identical token streams."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
path = 'source/build/src/mhk.cpp'
old = subprocess.check_output(['git', 'show', 'a65492bd3:' + path], cwd=root, text=True)
new = (root / path).read_text()
aliases = re.findall(r'\{ "(\w+)",\s+T_\w+ \}', old)
assert len(aliases) == 30

fixture = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <sstream>
#include <vector>
#define Bstrcasecmp _stricmp
#define Bmemset memset
#define Bstrcpy strcpy
#define LOG_F(...) (++warnings)
#define POLYMER 1
enum { BMAX_PATH=256, MAXSPRITES=4, MAXUNIQHUDID=2, PR_MAXLIGHTS=2, REND_POLYMER=1 };
enum { SPREXT_NOTMD=1, SPREXT_NOMDANIM=2, SPREXT_AWAY1=4, SPREXT_AWAY2=8 };
struct XYZ { int x,y,z; };
struct spriteext_t { int mdangoff,mdpitch,mdroll,flags; XYZ mdpivot_offset,mdposition_offset; };
struct spritesmooth_t { int value; };
spriteext_t spriteext[MAXSPRITES];
spritesmooth_t spritesmooth[MAXSPRITES+MAXUNIQHUDID];
struct _prlight {
    int sector,x,y,z,range,color[3],radius,faderadius,angle,horiz,minshade,maxshade,priority,tilenum,owner;
    struct { int emitshadow,negative; } publicflags;
};
static int warnings, closed, mode=1;
static int videoGetRenderMode() { return mode; }
static int polymer_addlight(_prlight *light) {
    printf("add ");
    fwrite(light,1,sizeof(*light),stdout);
    return 7;
}
static void polymer_deletelight(int id) { printf("del %d ",id); }

struct scriptfile { char *ltextptr; };
static scriptfile file;
static std::vector<std::string> tokens;
static size_t cursor;
static scriptfile *scriptfile_fromfile(const char *fn) {
    printf("open %s ",fn);
    cursor=0;
    return strcmp(fn,"missing") ? &file : nullptr;
}
static void scriptfile_close(scriptfile *) { ++closed; }
static char *scriptfile_gettoken(scriptfile *s) {
    if (cursor==tokens.size()) return nullptr;
    return s->ltextptr=tokens[cursor++].data();
}
static int scriptfile_getnumber(scriptfile *s,int32_t *v) {
    char *t=scriptfile_gettoken(s);
    if (!t) return 1;
    *v=atoi(t);
    printf("read %d ",*v);
    return 0;
}
#define scriptfile_getsymbol scriptfile_getnumber
@LOADER@

static void load(const char *name) {
    int rc=engineLoadMHK(name);
    printf("result %d %zu %d %d ",rc,cursor,warnings,closed);
    fwrite(spriteext,1,sizeof(spriteext),stdout);
    fwrite(spritesmooth,1,sizeof(spritesmooth),stdout);
}
static void scenario(std::string const &input) {
    tokens.clear();
    std::istringstream words(input);
    for (std::string t; words>>t;) tokens.push_back(t);
    load("fixture.mhk");
    load(nullptr);
}
int main() {
    load(nullptr);
    for (std::string name : {@NAMES@}) {
        for (int variant=0; variant<4; ++variant) {
            std::string key=name;
            if (variant==1) for (char &c:key) if (c>='a' && c<='z') c-=32;
            if (variant==2) key+="extra";
            if (variant==3) key="x"+key;
            scenario("sprite 1 pitch 37 away1 "+key+" 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 roll -4");
        }
    }
    std::string light=" light 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16";
    scenario(light+light+light+light);
    mode=0;
    scenario("sprite 1 unknown 12 pitch -7 mhkreset"+light);
    scenario("sprite 2 angoff");
    load("missing");
    load(nullptr);
}
'''
fixture = fixture.replace('@NAMES@', ','.join('"' + alias + '"' for alias in aliases))
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    for route in ('original', 'local', 'shared'):
        src = old if route == 'original' else new
        loader = src[src.index('#ifdef POLYMER'):]
        if route != 'original':
            loader = '#include "mhk_tokens.h"\n' + loader
        (work / 'fixture.cpp').write_text(fixture.replace('@LOADER@', loader))
        flags = ['cl', '/nologo', '/O2', '/EHsc', '/std:c++17', '/J', '/I' + str((root / path).parent)]
        if route == 'shared':
            flags.extend(['/DEDUKE_SHARED_MHK_TOKENS=1', str(root / 'android/app/jni/core_mhk_tokens.cpp')])
        subprocess.run([*flags, 'fixture.cpp', '/Fe:test.exe'], cwd=work, check=True)
        trace = subprocess.check_output([str(work / 'test.exe')], cwd=work, timeout=10)
        if route == 'original':
            expected = trace
        assert trace == expected and trace.count(b'result ') == 249, route
    print(f'PASS 30 commands, 249 loader calls per route, {len(expected)} matching trace bytes')

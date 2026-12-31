"""Prove the pinned post-trigger NBlood thing lookup stays in bounds."""
from pathlib import Path
import re, sys, subprocess, tempfile
root=Path(__file__).resolve().parents[2]
actor=Path(sys.argv[1]).read_text(encoding="utf-8")
compiler=sys.argv[2] if len(sys.argv)>2 else "cl"
stage=Path(sys.argv[3]) if len(sys.argv)>3 else root/"android/tests"
cmake=(root/"android/app/jni/nblood.cmake").read_text()
old,new=(re.search(r'set\(actor_thing_guard_'+key+r' "([^"]+)"\)',cmake)[1] for key in ("old","new"))
assert actor.count(old)==1
assert "actDamageSprite(nShooter, pSprite," in actor
start=actor.index(old)
end=actor.index("int t = thingInfo[pSprite->type - kThingBase].mass;", start)
assert end-start < 150
assert "actPostSprite(nSprite, kStatExplosion);" in actor
assert actor.index("pSprite->type = nType;",actor.index("actPostSprite(nSprite, kStatExplosion);")) > actor.index("actPostSprite(nSprite, kStatExplosion);")
base=400; limit=436
# Pinned generated actor uses the same type constants as the pinned game headers;
# pass these explicitly in the host fixture rather than reproducing game data.
with tempfile.TemporaryDirectory(dir=stage) as s:
    p=Path(s)
    test=p/"test.cpp"
    test.write_text(f"""
#include <cassert>
#include <cstdint>
#include <cstdio>
constexpr int kThingBase={base}, kThingMax={limit};
struct Sprite {{int16_t type;}} sprite, *pSprite=&sprite;
bool vanilla;
bool VanillaMode() {{return vanilla;}}
int old_access() {{ {old} return pSprite->type-kThingBase; return -100000; }}
int new_access() {{ {new} return pSprite->type-kThingBase; return -100000; }}
int main() {{
    int valid=0,rejected=0,legacy_unsafe=0;
    for (int v=0;v<2;++v) {{
        vanilla=v;
        for(int t=-32768;t<=32767;++t) {{
            sprite.type=t;
            int a=old_access(),b=new_access();
            bool inRange=t>=kThingBase&&t<kThingMax;
            if(inRange) {{ assert(a==b && b>=0 && b<kThingMax-kThingBase); ++valid; }}
            else {{ assert(b==-100000); ++rejected; if(a!=-100000)++legacy_unsafe; }}
        }}
    }}
    // Synthetic delayed stat transition: trigger changes type before caller's
    // post queue has changed the object's old status, in both compatibility modes.
    for(int v=0;v<2;++v) {{
        vanilla=v;
        for(int t=0;t<=8;++t)  {{ sprite.type=t; assert(new_access()==-100000); }}
    }}
    assert(valid==72 && rejected==131000 && legacy_unsafe==65500);
    std::printf("PASS valid=%d rejected=%d old-unsafe=%d deferred=18\\n",valid,rejected,legacy_unsafe);
}}
""")
    exe=p/"test.exe"
    subprocess.run([compiler,"/nologo","/std:c++17","/EHsc","/O2","/Fe:"+str(exe),str(test)],cwd=p,check=True)
    subprocess.run([exe],cwd=p,check=True)

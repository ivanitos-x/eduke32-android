"""Exercise staged adapter callbacks. Pass Exhumed menu.cpp, Redneck menus.cpp,
generated nblood-menu.cpp and a host C++17 compiler (cl or c++).
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
inc = root / "source/build/include"
ex, rr, nb = [Path(p).read_text(encoding="utf8") for p in sys.argv[1:4]]
compiler = sys.argv[4]
assert '#include "android_menu_bind.inc"' in rr
assert 'Menu_ApplyAndroidFrameLimit();' in rr and 'Menu_OpenAndroidVideoSetup();' in rr


def between(text, first, last):
    start = text.index(first)
    return text[start:text.index(last, start)]


page = ex.split("void RunVideoPage()\n{", 1)[1]
select = page[:page.index("    int count;")]
step = between(page, "int const totalRates", "break;")
values = between(nb, "const int nFrameLimitValues[]", "};") + "};"
callback = between(nb, "void UpdateVideoModeMenuFrameLimit(CGameMenuItemZCycle *pItem)\n{", "\n}") + "\n}"
video = inc / "android_menu_frame_limit.h"
if not video.exists():
    video = inc / "android_menu_video_settings.h"
apply = between(video.read_text(), "inline void AndroidVideoApplyFrameLimit()", "\n}") + "\n}"
source = """
#include <cassert>
#include <cstdlib>
#include <algorithm>
#include "android_menu_runtime.h"
#define klabs std::abs
int r_maxfps, available, actual, stage, refreshCalls;
uint64_t g_frameDelay;
const int availableRates[]={60,90,120,144,165,180,200,210,220,230,240,250,260,270,280,300};
int AndroidMenuFrameRates(int *out, int cap) {
    assert(cap==16);
    std::copy_n(availableRates,available,out);
    return available;
}
int AndroidMenuCurrentRefreshRate(){ ++refreshCalls;return actual; }
uint64_t calcFrameDelay(int v){assert(v==r_maxfps && stage==0);stage=1;return v+10;}
void AndroidMenuSelectFrameRate(int v){
    assert(v==r_maxfps && g_frameDelay==uint64_t(v+10) && stage==1);stage=2;
}
void CONFIG_WriteSetup(int flags){assert(!flags && stage==2);stage=3;}
void CONFIG_WriteSettings(){assert(stage==2);stage=4;}
struct CGameMenuItemZCycle {int m_nFocus;};
""" + apply + "\n" + values + "\n" + callback + """
void exhumed(int step){
""" + select + step + """
}
int main(){
    int const expected[]={30,60,75,100,120,144,165,240,-2};
    static_assert(sizeof(expected)==sizeof(nFrameLimitValues));
    for(int i=0;i<9;i++){
        stage=0;CGameMenuItemZCycle item{i};
        UpdateVideoModeMenuFrameLimit(&item);
        assert(stage==4 && r_maxfps==expected[i]);
    }
    for(int n:{1,3,16})for(int hz:{30,75,90,105,144,1000})
    for(int value:{-2,-1,0,30,60,75,90,105,120,144,300,1000})for(int dir:{-1,1}){
        available=n;actual=hz;r_maxfps=value;stage=refreshCalls=0;
        int const target=value>0?value:hz;
        int index=0;
        for(int i=1;i<n;i++)
            if(std::abs(availableRates[i]-target)<std::abs(availableRates[index]-target))index=i;
        if(value==-2)index=n;
        int const next=(index+n+1+dir)%(n+1);
        exhumed(dir);
        assert(stage==3 && r_maxfps==(next==n?-2:availableRates[next]));
        assert(refreshCalls==(value==-1||value==0));
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    Path(tmp,"test.cpp").write_text(source)
    for diag in (0,1):
        if Path(compiler).stem.lower()=="cl":
            cmd=[compiler,"/nologo","/EHsc","/std:c++17",f"/I{inc}",f"/DDIAGNOSTICS={diag}","test.cpp"]
        else:
            cmd=[compiler,"-std=c++17",f"-I{inc}",f"-DDIAGNOSTICS={diag}","test.cpp","-o","test"]
        subprocess.run(cmd,cwd=tmp,check=True)
        subprocess.run([str(Path(tmp,"test.exe" if os.name=="nt" else "test"))],cwd=tmp,check=True)
print("PASS Exhumed 432 selections, NBlood 9 callbacks, Redneck binding, diagnostics off/on")

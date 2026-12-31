"""Emit a standalone C++17 differential fixture. Compile it with assertions enabled."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
baseline = 'a7eb37327fc2e768b6a9e1307092d90739376fb3'
old = subprocess.check_output(['git', 'show', baseline + ':source/build/src/mdsprite.cpp'],
                              cwd=root, text=True)
old = old[old.index('// Skin texture names'):old.index('void mdinit()')]
shared = root/'source/build/include/md_texture_cleanup.inc'
fixture = r'''
#include <cassert>
#include <cstdint>
#include <random>
#include <vector>
using GLuint = uint32_t;
constexpr int HICTINT_MEMORY_COMBINATIONS=4, MAXPALOOKUPS=8, MAXVOXELS=4, INVALIDATE_ALL=1;
struct mdmodel_t { int mdnum; GLuint *texid; };
struct mdskinmap_t { mdskinmap_t *next; GLuint texid[4]; };
struct md2model_t : mdmodel_t { int numskins; mdskinmap_t *skinmap; };
struct voxmodel_t : mdmodel_t { GLuint texid8bit; };

static GLuint slots[4][8];
static mdskinmap_t skins[3];
static md2model_t a{{2,slots[0]},2,skins}, b{{3,slots[1]},2,skins+2};
static voxmodel_t x{{1,slots[2]},0}, y{{1,slots[3]},0};
static mdmodel_t *models[]={&x,&a,&b};
static voxmodel_t *voxmodels[MAXVOXELS]={nullptr,&y,nullptr,nullptr};
static int nextmodelid=3;
static std::vector<GLuint> trace;
static void snapshot(){
    for(auto &row:slots) for(auto n:row) trace.push_back(n);
    for(auto &skin:skins) for(auto n:skin.texid) trace.push_back(n);
    trace.push_back(x.texid8bit); trace.push_back(y.texid8bit);
}
static void glDeleteTextures(int count, GLuint const *name){
    assert(count==1 && *name);
    trace.push_back(*name);
    snapshot(); // Observe alias clearing and ordering between successive GL calls.
}
namespace original {
''' + old + r'''
}
namespace candidate {
#include "''' + shared.as_posix() + r'''"
}
static auto exercise(void (*clear)(int32_t), unsigned seed){
    std::mt19937 rng(seed);
    auto name=[&]()->GLuint {return seed ? rng()%9 : 0;};
    trace.clear();
    for(auto &row:slots) for(auto &n:row) n=name();
    for(auto &skin:skins) for(auto &n:skin.texid) n=name();
    skins[0].next=skins+1;
    x.texid8bit=name(); y.texid8bit=name();
    voxmodels[2]=(seed&1) ? &x : nullptr;
    a.numskins=seed%3;
    b.skinmap=(seed&2) ? nullptr : skins+2;
    if(seed&4){clear(0);snapshot();}
    clear(INVALIDATE_ALL);snapshot();
    clear(INVALIDATE_ALL);snapshot();
    return trace;
}
int main(){
    for(unsigned seed=0;seed<4096;++seed){
        auto expected=exercise(original::clearskins,seed);
        assert(expected==exercise(candidate::clearskins,seed));
    }
}
'''
Path(sys.argv[1]).write_text(fixture, encoding='utf-8')

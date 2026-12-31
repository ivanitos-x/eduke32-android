"""Exercise the actual scoped Build movement functions and exact RR canonical replay.
Run from a scratch directory, passing the pinned Rednukem-reference/source path.
"""
from pathlib import Path
import subprocess,sys,tempfile,re,hashlib
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'android'));from legacy_menu_source import legacy_menu_source
ref=Path(sys.argv[1]);rr=legacy_menu_source(ref,'redneck').decode();duke=(root/'source/duke3d/src/menus.cpp').read_text();base=subprocess.check_output(['git','show','3cfde2dd3:source/duke3d/src/menus.cpp'],cwd=root).decode()
patterns=['Menu_RunInput_EntryRangeFloat_MovementVerify','Menu_RunInput_EntryRangeFloat_MovementArbitrary','Menu_RunInput_EntryRangeFloat_Movement']
def func(s,name):
 start=s.index('static void '+name+'(',s.index('static void '+name+'(')+1); brace=s.index('{',start);depth=1;i=brace+1
 while depth:
  depth+=int(s[i]=='{')-int(s[i]=='}');i+=1
 return s[start:i]
def row(s):
 a=s.index('static bool AndroidMouseSensitivityRow(');b=s.index('\n}',a)+2;return s[a:b]
pre=r'''
#include "android_menu_mouse_sensitivity.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <array>
#define fallthrough__ [[fallthrough]]
#define EnforceIntervals 128
using int32_t=std::int32_t;
struct MenuEntry_t{};
struct MenuRangeFloat_t {float *variable; float min,max; int steps,flags;};
enum MenuMovement_t{MM_Left,MM_Right,MM_AllTheWayLeft,MM_AllTheWayRight};
float mouse,axisx,axisy,other; bool reject=false; int writes=0; float offered;
MenuRangeFloat_t MEO_MOUSESETUP_SENSITIVITY{&mouse,MIN_MASTER,50.f,MASTER_STEPS,128},MEO_MOUSESETUP_XSENSITIVITY{&axisx,0.f,AXIS_MAX,AXIS_STEPS,128},MEO_MOUSESETUP_YSENSITIVITY{&axisy,0.f,AXIS_MAX,AXIS_STEPS,128};
static int32_t Menu_EntryRangeFloatModify(MenuEntry_t*,float v){offered=v;return reject;}
static int32_t Menu_EntryRangeFloatDidModify(MenuEntry_t*){++writes;return 0;}
'''
main=r'''
static bool allowed(float v,float lo,float hi){return v>=lo&&v<=hi&&(v==lo||v==std::floor(v));}
int main(){MenuEntry_t entry;int checks=0;
 for(auto *o:{&MEO_MOUSESETUP_SENSITIVITY,&MEO_MOUSESETUP_XSENSITIVITY,&MEO_MOUSESETUP_YSENSITIVITY}){
  // Merely opening/drawing a slider never writes persisted sensitivity.
  *o->variable=56.982f;auto old=*o->variable;auto cursor=AndroidMouseSensitivity::cursorValue(old,o->min,o->max);assert(cursor==o->max&&*o->variable==old);
  // Full traversal from both endpoints through exactly the discrete set.
  Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_AllTheWayLeft);assert(*o->variable==o->min);
  for(float v=std::floor(o->min)+1;v<=o->max;++v){Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Right);assert(*o->variable==v);++checks;}
  Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Right);assert(*o->variable==o->max);
  for(float v=o->max-1;v>=std::ceil(o->min);--v){Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Left);assert(*o->variable==v);++checks;}
  Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Left);assert(*o->variable==o->min);
  Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Left);assert(*o->variable==o->min);
  for(int j=-2000;j<=12000;++j){float v=j/100.f;*o->variable=v;auto before=v;Menu_RunInput_EntryRangeFloat_MovementArbitrary(&entry,o,v);assert(allowed(*o->variable,o->min,o->max));assert(*o->variable==AndroidMouseSensitivity::snap(before,o->min,o->max));
   *o->variable=v;Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Left);assert(allowed(*o->variable,o->min,o->max));
   *o->variable=v;Menu_RunInput_EntryRangeFloat_Movement(&entry,o,MM_Right);assert(allowed(*o->variable,o->min,o->max));++checks;}
  *o->variable=23.987f;reject=true;int oldWrites=writes;Menu_RunInput_EntryRangeFloat_MovementArbitrary(&entry,o,4.3f);assert(offered==4.f&&*o->variable==23.987f&&writes==oldWrites);reject=false;
 }
 // Test old generic behavior against exact335 native movement oracle; no global snapping.
 float a=0,b=0;MenuRangeFloat_t generic{&a,0,1,16,128},oracle{&b,0,1,16,128};
 for(int i=0;i<=1000;++i){a=b=i/1000.f;Menu_RunInput_EntryRangeFloat_MovementArbitrary(&entry,&generic,a);Old_Menu_RunInput_EntryRangeFloat_MovementArbitrary(&entry,&oracle,b);assert(a==b);for(auto d:{MM_Left,MM_Right,MM_AllTheWayLeft,MM_AllTheWayRight}){a=b=i/1000.f;Menu_RunInput_EntryRangeFloat_Movement(&entry,&generic,d);Old_Menu_RunInput_EntryRangeFloat_Movement(&entry,&oracle,d);assert(a==b);++checks;}}
 assert(AndroidMouseSensitivity::fractionalEndpoint(MIN_MASTER,MIN_MASTER)==(MIN_MASTER==.1f));
 std::printf("PASS %d actual mouse/generic native movement traces; min %.1f max axis %.0f\n",checks,MIN_MASTER,AXIS_MAX);
}
'''
for name,s,defines in [('Duke',duke,('#define MIN_MASTER 1.f\n#define MASTER_STEPS 50\n#define AXIS_MAX 50.f\n#define AXIS_STEPS 51\n')),('Redneck',rr,('#define MIN_MASTER .1f\n#define MASTER_STEPS 51\n#define AXIS_MAX 10.f\n#define AXIS_STEPS 11\n'))]:
 old='\n'.join(func(base,n) for n in patterns)
 old=re.sub(r'\b('+'|'.join(patterns)+r')\b',lambda m:'Old_'+m[0],old)
 new='\n'.join(func(s,n) for n in patterns)
 assert 'AndroidMouseSensitivityRow(object)' in new and 'fractionalEndpoint(*object->variable,object->min)' in s
 with tempfile.TemporaryDirectory(dir=Path.cwd(),prefix='mouse-step-') as tmp:
  d=Path(tmp);f=d/'test.cpp';f.write_text(defines+pre+row(s)+'\n'+old+'\n'+new+'\n'+main);exe=d/'proof.exe';subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/O2','/D__ANDROID__','/I'+str(root/'source/build/include'),str(f),'/Fe:'+str(exe)],cwd=d,check=True);subprocess.run([str(exe)],check=True)
 print(name,'PASS actual scoped route')

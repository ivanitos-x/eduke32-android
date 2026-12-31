"""Source-extracted parity for the actual Redneck circular selection branch."""
import argparse, hashlib, re, subprocess, sys, tempfile
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--reference',type=Path,required=True)
p.add_argument('--archive',type=Path,required=True)
p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2])
p.add_argument('--android',type=Path,default=Path(__file__).resolve().parents[1])
p.add_argument('--scratch',type=Path,required=True)
p.add_argument('--compiler',default='cl')
a=p.parse_args()
sys.dont_write_bytecode=True
sys.path.insert(0,str(a.android))
from legacy_redneck_selection_source import legacy_redneck_selection_source, ARCHIVE_SHA, FINAL_SHA, sha
from legacy_menu_source import normalized
old=legacy_redneck_selection_source(a.reference,a.android,baseline_only=True)
new=legacy_redneck_selection_source(a.reference,a.android)
assert old==normalized(a.archive.read_bytes()) and sha(old)==ARCHIVE_SHA and sha(new)==FINAL_SHA
def extract(src):
    text=src.decode()
    begin=text.index('                    int const direction = weaponNum == 10 ? -1 : 1;')
    end=text.index('                }\n                else if (weaponNum == 10 || weaponNum == 11)',begin)
    return text[begin:end]
names=(a.reference/'rr/src/namesdyn.h').read_text()
enum=re.search(r'(?s)enum dukeweapon_t\s*\{.*?\};', names).group()
ids=re.findall(r'\b([A-Z0-9_]+)_WEAPON__STATIC\b',enum)
assert len(ids)==17
decl='\n'.join('int '+n+'_WEAPON='+n+'_WEAPON__STATIC;' for n in ids)
storage=','.join('&'+n+'_WEAPON' for n in ids)
fixture=r"""
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <initializer_list>
#include "selection_cycle.h"
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
"""+enum+"\n"+decl+"\nint* globals[]={"+storage+r"""};
bool RRRA;
int trace[64], traceN;
void record(int v) { if(traceN>=64)std::abort(); trace[traceN++]=v; }
struct Mask {
    uint32_t bits;
    friend uint32_t operator&(Mask const& m,int b) {
        uint32_t x=uint32_t(b); int i=0;
        while(x>1){x>>=1;++i;}
        record(i);
        return m.bits&uint32_t(b);
    }
};
struct Ammo {
    int16_t vals[MAX_WEAPONS];
    int operator[](int i) const { if(i<0||i>=MAX_WEAPONS)std::abort(); record(100+i); return vals[i]; }
};
struct Player { int8_t curr_weapon; Mask gotweapon; Ammo ammo_amount; };
int before(Player* pPlayer,int weaponNum) {
"""+extract(old)+r"""
    return weaponNum;
}
int after(Player* pPlayer,int weaponNum) {
"""+extract(new)+r"""
    return weaponNum;
}
uint64_t countTraces;
void compare(Player& p,int action) {
    traceN=0;
    int exp=before(&p,action), n=traceN;
    int expected[64]; for(int i=0;i<n;++i)expected[i]=trace[i];
    traceN=0;
    int act=after(&p,action);
    if(exp!=act||n!=traceN)std::abort();
    for(int i=0;i<n;++i)if(expected[i]!=trace[i])std::abort();
    ++countTraces;
}
uint32_t state=0x12345678;
uint32_t rnd(){ state=state*1664525u+1013904223u; return state; }
int main(){
    // Every ownership/availability mask over the actual ordered IDs; three
    // ammo/ownership reasons for ineligibility and varying eligible ammo.
    int ids[]={KNEE_WEAPON,SLINGBLADE_WEAPON,PISTOL_WEAPON,SHOTGUN_WEAPON,CHAINGUN_WEAPON,
      RPG_WEAPON,CHICKEN_WEAPON,HANDBOMB_WEAPON,SHRINKER_WEAPON,GROW_WEAPON,DEVISTATOR_WEAPON,
      TRIPBOMB_WEAPON,BOWLINGBALL_WEAPON,FREEZE_WEAPON};
    assert(ARRAY_SIZE(ids)==14);
    for(int expansion=0;expansion<2;++expansion){
        RRRA=expansion;
        for(int mask=0;mask<(1<<14);++mask) for(int phase=0;phase<3;++phase){
            Player p{};
            for(int k=0;k<14;++k){
                int id=ids[k],selected=(mask>>k)&1;
                bool melee=id==KNEE_WEAPON||id==SLINGBLADE_WEAPON;
                if(selected){p.gotweapon.bits|=1u<<id;p.ammo_amount.vals[id]=phase==0?1:phase==1?32767:(melee?-1:2);}
                else if(!melee && phase){p.gotweapon.bits|=1u<<id;p.ammo_amount.vals[id]=phase==1?0:-32768;}
                else p.ammo_amount.vals[id]=1;
            }
            for(int current=-1;current<=MAX_WEAPONS;++current){
                p.curr_weapon=int8_t(current);compare(p,10);compare(p,11);
            }
            for(int current:{-128,127}){p.curr_weapon=int8_t(current);compare(p,10);compare(p,11);}
        }
    }
    // Dynamic native IDs may alias. The old scan uses the last matching slot,
    // including duplicate -1 placeholders; don't replace it with indexOf.
    for(int t=0;t<50000;++t){
        for(int* v:globals)*v=int(rnd()%uint32_t(MAX_WEAPONS+1))-1;
        RRRA=(t&1)!=0;
        Player p{};p.gotweapon.bits=rnd()&((1u<<MAX_WEAPONS)-1);
        for(int16_t& v:p.ammo_amount.vals)v=int16_t(int(rnd()%3)-1);
        p.curr_weapon=int8_t(int(rnd()%uint32_t(MAX_WEAPONS+2))-1);
        compare(p,10);compare(p,11);
    }
    std::printf("PASS %llu Redneck selection/ordered ownership-ammo traces\n", static_cast<unsigned long long>(countTraces));
}
"""
# The fixture must use the actual extracted source, no retyped baseline.
with tempfile.TemporaryDirectory(prefix='rr-selection-',dir=a.scratch) as d:
    work=Path(d); cpp=work/'parity.cpp'; exe=work/'parity.exe'
    cpp.write_text(fixture,encoding='utf-8')
    subprocess.run([a.compiler,'/nologo','/std:c++17','/O2','/EHsc','/I'+str(a.root/'source/build/include'),str(cpp),'/Fe:'+str(exe)],cwd=work,check=True)
    subprocess.run([str(exe)],cwd=work,check=True,timeout=90)

"""Extract actual old/new SW next-weapon action; compare every valid owned/ammo mask."""
from pathlib import Path
import sys,re,subprocess
root,source,out=map(Path,sys.argv[1:4])
revision='e2e30dd64fa415cd9802c7ef286c6de64912f9cd'
old=subprocess.check_output(['git','show',revision+':source/sw/src/game.cpp'],cwd=root,text=True)
new=source.read_text()
def action(text,name):
    a=text.index('if (BUTTON(gamefunc_'+name+'))')
    b=text.index('{',a);depth=1;i=b+1
    while depth:
        if text[i]=='{':depth+=1
        elif text[i]=='}':depth-=1
        i+=1
    return text[a:i]
for name in ('Previous_Weapon','Alt_Weapon_Mode'):
    assert action(old,name)==action(new,name)
damage=(root/'source/sw/src/damage.h').read_text()
ids=re.findall(r'^DAMAGE_ENTRY(?:_WPN)?\((WPN_[A-Z_]+),',damage,re.M)[:14]
assert len(ids)==14 and ids[0]=='WPN_FIST' and ids[1]=='WPN_STAR' and ids[9]=='WPN_HEART' and ids[-1]=='WPN_SWORD'
assert re.search(r'#define MAX_WEAPONS_KEYS\s+10\b',(root/'source/sw/src/game.h').read_text())
stub=r'''
#include <cstdint>
#include <cassert>
#include <cstring>
#include <iostream>
#include <limits>
#include "selection_cycle.h"
#define TRUE true
#define MAX_WEAPONS_KEYS 10
#define BIT(i) (1u<<(i))
#define SET(a,b) ((a)|=(b))
enum {gamefunc_Next_Weapon};
struct Trace { int n=0,vals[24]={},clear=0;void add(int val){assert(n<24);vals[n++]=val;} };
static Trace trace;
static bool enabled;
static bool flag(uint32_t flags,uint32_t bit){trace.add(int(bit));return (flags&bit)!=0;}
#define TEST(a,b) flag(a,b)
#define BUTTON(a) enabled
#define CONTROL_ClearButton(a) (++trace.clear)
struct Ammo {short data[14];short operator[](int i)const{assert(i>=0&&i<14);trace.add(-1-i);return data[i];}};
struct Player {int PlayerSprite=0;uint32_t WpnFlags=0;Ammo WpnAmmo{};};
struct UserType {int8_t WeaponNum;}; using USERp=UserType*;
static UserType user{}; static USERp User[]={&user};
struct Packet{uint32_t bits;};
struct Result {uint32_t bits;Trace t;};
'''
def wrapper(name,body):return f'ComeHere Result {name}(Player*pp,Packet*loc){{int i=0;trace=Trace{{}};\n{body}\nreturn {{loc->bits,trace}};}}\n'.replace('ComeHere ','')
tests=r'''
int main(){
    uint64_t cases=0;
    Player player{};
    auto check=[&](int current,uint32_t initial,bool press){
        enabled=press;user.WeaponNum=int8_t(current);
        Packet a{initial},b{initial};
        auto r=oldAction(&player,&a),s=newAction(&player,&b);
        assert(r.bits==s.bits&&r.t.clear==s.t.clear&&r.t.n==s.t.n);
        assert(!memcmp(r.t.vals,s.t.vals,r.t.n*sizeof(int)));
        cases++;
    };
    for(int current=-1;current<14;current++)
      for(unsigned owned=0;owned<1024;owned++)
        for(unsigned avail=0;avail<1024;avail++){
            player.WpnFlags=owned;
            for(int j=0;j<14;j++) player.WpnAmmo.data[j]=(avail&(1u<<j)) ? ((j+current)&1?short(-32768):short(32767)):0;
            check(current,(owned^avail)&31,true);
        }
    for(int current=14;current<=127;current++){
        player.WpnFlags=0xffffffffu;check(current,0x80000000u,true);
        player.WpnFlags=0;check(current,7,true);
        check(current,0x80000000u,false);
    }
    for(int current=-1;current<=13;current++){
        player.WpnFlags=0xffffffffu;check(current,0x80000000u,false);
    }
    std::cout<<"PASS "<<cases<<" SW next action/ordered flag-ammo/clear/packet traces\n";
}
'''
out.write_text(stub+'\nenum {'+','.join(ids)+'};\n'+wrapper('oldAction',action(old,'Next_Weapon'))+wrapper('newAction',action(new,'Next_Weapon'))+tests)
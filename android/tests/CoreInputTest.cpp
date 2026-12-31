#include "android_core_input.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include <utility>
using namespace CoreInput;
static std::vector<std::pair<int,int>> events;
static void emit(int down,int action) { events.emplace_back(down,action); }
int main() {
    // NBlood counts repeated downs, including overlapping standard/custom actions.
    unsigned holders = 0;
    assert(!updateHolders(holders,false) && holders==0);
    assert(updateHolders(holders,true) && holders==1);
    assert(!updateHolders(holders,true) && holders==2);
    assert(!updateHolders(holders,false) && holders==1);
    assert(updateHolders(holders,false) && holders==0);
    assert(updateHolders(holders,true));
    holders = 0; // reset while held
    assert(!updateHolders(holders,false) && holders==0);

    Bindings b{};
    for (int &v:b.standard) v=-1;
    for (int &v:b.custom) v=-1;
    b.standard[0]=5; b.custom[0]=5; b.standard[9]=0x100;
    b.directions[0]=8; b.menuDown=0x101; b.select=0x104; b.back=0x105;
    b.functions=64; b.emit=emit;
    route(b,Mode::Game,0,true,false);
    route(b,Mode::Game,0,true,false);
    route(b,Mode::Game,0,true,true);
    route(b,Mode::Game,0,true,true);
    assert(events.size()==1 && events[0]==std::make_pair(1,5));
    route(b,Mode::Menu,0,false,false);
    assert(events.size()==1);
    route(b,Mode::Menu,0,false,true);
    assert(events.size()==2 && events[1]==std::make_pair(0,5));
    route(b,Mode::Game,9,true,false);
    route(b,Mode::Menu,9,false,false);
    assert(events[2]==std::make_pair(1,8) && events[3]==std::make_pair(0,8));
    route(b,Mode::Game,256+12,true,true);
    release(b);
    assert(events[4]==std::make_pair(1,12) && events[5]==std::make_pair(0,12));
    route(b,Mode::Menu,0,true,true); route(b,Mode::Menu,0,false,true);
    assert(events.size()==6);
    // The other four clients deduplicate per source before counting holders.
    for (int id : {-1,16,1024}) route(b,Mode::Game,id,true,false);
    for (int id : {-1,21,255,320,1024}) route(b,Mode::Game,id,true,true);
    route(b,Mode::Menu,9,true,false);
    route(b,Mode::Game,9,false,false);
    assert(events.size()==8 && events[6]==std::make_pair(1,0x100) && events[7]==std::make_pair(0,0x100));
    route(b,Mode::Game,0,true,false);
    route(b,Mode::Game,256+5,true,true);
    release(b);
    route(b,Mode::Menu,0,false,false);
    route(b,Mode::Menu,256+5,false,true);
    assert(events.size()==10 && events[8]==std::make_pair(1,5) && events[9]==std::make_pair(0,5));
    // Map icon, semantic custom Map and native function aliases share a holder.
    b.standard[MapAction]=38; b.standard[BackAction]=b.back; b.custom[18]=38;
    events.clear();
    route(b,Mode::Game,MapAction,true,false);
    route(b,Mode::Automap,MapAction,false,false);
    assert(events.size()==2 && events[0]==std::make_pair(1,38) && events[1]==std::make_pair(0,38));
    events.clear();
    for (int a=0;a<16;++a) if (a!=MapAction && a!=BackAction) {
        route(b,Mode::Automap,a,true,false); route(b,Mode::Game,a,false,false);
    }
    for (int a : {0,256+5,256+64}) route(b,Mode::Automap,a,true,true);
    route(b,Mode::Other,MapAction,true,false);
    assert(events.empty());
    route(b,Mode::Automap,MapAction,true,false);
    route(b,Mode::Automap,18,true,true);
    route(b,Mode::Automap,256+38,true,true);
    route(b,Mode::Game,MapAction,false,false);
    route(b,Mode::Game,18,false,true);
    assert(events.size()==1 && events[0]==std::make_pair(1,38));
    release(b);
    route(b,Mode::Game,256+38,false,true);
    assert(events.size()==2 && events[1]==std::make_pair(0,38));
    route(b,Mode::Automap,BackAction,true,false);
    route(b,Mode::Game,BackAction,false,false);
    assert(events.size()==4 && events[2]==std::make_pair(1,b.back) && events[3]==std::make_pair(0,b.back));
    float x=0,y=0; move(1,1); movement(&x,&y);
    assert(std::fabs(x-.7071f)<.001f && std::fabs(y-.7071f)<.001f);
    look(.01f,-.02f,false);
    auto f=poll(5,5,1);
    assert(f.yaw==-16 && f.pitch==-32);
    f=poll(5,5,1); assert(f.yaw==0 && f.pitch==0);
    look(.1f,.1f,true); f=poll(5,5,1); assert(f.yaw==0 && f.pitch==0);
    button(3,true); button(3,false);
    f=poll(5,5,1); assert(f.held==0 && f.pressed==(1ull<<3));
    f=poll(5,5,1); assert(f.pressed==0);
    release(b); movement(&x,&y); assert(x==0 && y==0 && held()==0);
    puts("CoreInput: duplicate sources, menu release, movement, look, deadzone, quick tap and reset passed");
}
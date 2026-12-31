#include "android_cheats.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#include "common-cheats.inc"
namespace SW {
using SWBOOL=bool;
constexpr int MAX_SW_PLAYERS=8,MAXSPRITES=16,PF_DEAD=1;
#define TEST(a,b) ((a)&(b))
struct P{unsigned Flags=0;int PlayerSprite=0;};using PLAYERp=P*;
P Player[MAX_SW_PLAYERS];int fakeUser=1;int *User[MAXSPRITES]{};
bool CommEnabled=false,InMenuLevel=false,DemoMode=false,DemoPlaying=false,ExitLevel=false;
int numplayers=1,Skill=2,myconnectindex=0,connecthead=0,connectpoint2[MAX_SW_PLAYERS];
int calls[5]{};
void GodCheat(PLAYERp p,char*){assert(p==Player+myconnectindex);++calls[0];}
void ClipCheat(PLAYERp p,char*){assert(p==Player+myconnectindex);++calls[1];}
void WeaponCheat(PLAYERp p,char*){assert(p==Player+myconnectindex);++calls[2];}
void MapCheat(PLAYERp p,char*){assert(p==Player+myconnectindex);++calls[3];}
void ItemCheat(PLAYERp p,char*){assert(p==Player+myconnectindex);++calls[4];}
#include "sw-adapter.inc"
void test(){
 User[0]=&fakeUser;connectpoint2[0]=-1;const AndroidCheatDescriptor *rows[AndroidCheatCount]{};
 int const n=AndroidCheatRows(SW_CheatCapabilities,rows,AndroidCheatCount);assert(n==5);
 constexpr AndroidCheat ids[]={AndroidCheat::GodMode,AndroidCheat::NoClip,AndroidCheat::AllWeapons,AndroidCheat::FullMap,AndroidCheat::ItemsWeaponsKeys};
 for(int i=0;i<n;i++){assert(rows[i]->id==ids[i]&&SW_InvokeCheat(ids[i]));assert(calls[i]==1);}
 for(int i=0;i<AndroidCheatCount;i++)if(!(SW_CheatCapabilities&AndroidCheatBit(static_cast<AndroidCheat>(i))))assert(!SW_InvokeCheat(static_cast<AndroidCheat>(i)));
 for(bool *bad:{&CommEnabled,&InMenuLevel,&DemoMode,&DemoPlaying,&ExitLevel}){*bad=true;assert(!SW_InvokeCheat(AndroidCheat::GodMode));*bad=false;}
 numplayers=2;assert(!SW_InvokeCheat(ids[2]));numplayers=1;Skill=3;assert(!SW_InvokeCheat(ids[1]));Skill=2;
 myconnectindex=-1;assert(!SW_InvokeCheat(ids[4]));myconnectindex=0;connecthead=1;assert(!SW_InvokeCheat(ids[3]));connecthead=0;
 connectpoint2[0]=1;assert(!SW_InvokeCheat(ids[0]));connectpoint2[0]=-1;Player[0].Flags=PF_DEAD;assert(!SW_InvokeCheat(ids[0]));Player[0].Flags=0;
 Player[0].PlayerSprite=MAXSPRITES;assert(!SW_InvokeCheat(ids[0]));Player[0].PlayerSprite=0;User[0]=nullptr;assert(!SW_InvokeCheat(ids[0]));User[0]=&fakeUser;
 for(int call:calls)assert(call==1);assert(SW_GrantWeapons()&&SW_GrantItems()&&calls[2]==2&&calls[4]==2);
}
}
namespace Ex {
constexpr int kButtonCheatGodMode=0x40,kButtonCheatGuns=0x20,kButtonCheatKeys=0x80,kButtonCheatItems=0x100,kMaxPlayers=8;
struct P{int invincibility=0;}PlayerList[kMaxPlayers];int nLocalPlayer=0,nNetPlayerCount=0,nTotalPlayers=1,lLocalCodes=0;bool bInDemo=false,bSlipMode=false;
std::vector<int> calls;
void DoPassword(int id){calls.push_back(id);switch(id){case 2:lLocalCodes|=kButtonCheatGuns;break;case 3:lLocalCodes|=kButtonCheatGodMode;break;case 5:lLocalCodes|=kButtonCheatKeys;break;case 6:bSlipMode=!bSlipMode;break;case 9:lLocalCodes|=kButtonCheatItems;break;}}
void OSD_Dispatch(const char *name){if(!std::strcmp(name,"god"))DoPassword(3);else if(!std::strcmp(name,"noclip"))DoPassword(6);else assert(false);}
int choice=-1,shown=0;char const *seen[AndroidCheatCount+1]{},*valueSeen[AndroidCheatCount+1]{};
int ChoosePage(char const *,char const *const *labels,int n,char const *const *values=nullptr,int * =nullptr,int * =nullptr){shown=n;for(int i=0;i<n;i++){seen[i]=labels[i];valueSeen[i]=values?values[i]:nullptr;}return choice;}
#include "ex-adapter.inc"
void test(){
 bool inLevel=true;constexpr AndroidCheat ids[]={AndroidCheat::GodMode,AndroidCheat::NoClip,AndroidCheat::AllWeapons,AndroidCheat::AllKeys,AndroidCheat::Inventory,AndroidCheat::FullMap};constexpr int native[]={3,6,2,5,9,8};
 for(int i=0;i<6;i++){lLocalCodes=0;choice=i;RunCheatsPage(true);assert(shown==7&&calls.back()==native[i]&&!std::strcmp(seen[i],AndroidCheatGet(ids[i])->label));}
 lLocalCodes=0;calls.clear();choice=0;RunCheatsPage(false);assert(shown==2&&calls.empty());bInDemo=true;RunCheatsPage(true);assert(shown==2&&calls.empty());bInDemo=false;
 nNetPlayerCount=1;RunCheatsPage(true);assert(shown==2&&calls.empty());nNetPlayerCount=0;nTotalPlayers=2;RunCheatsPage(true);assert(shown==2&&calls.empty());nTotalPlayers=1;
 PlayerList[0].invincibility=900;assert(!std::strcmp(ExhumedCheatValue(AndroidCheat::GodMode),"OFF"));PlayerList[0].invincibility=-1;assert(!std::strcmp(ExhumedCheatValue(AndroidCheat::GodMode),"ON"));nLocalPlayer=-1;assert(!ExhumedCheatValue(AndroidCheat::GodMode));nLocalPlayer=0;assert(!ExhumedCheatValue(AndroidCheat::FullMap));
 RunCheatsPage(true);assert(calls.size()==1&&calls.back()==3);assert(!std::strcmp(ExhumedCheatValue(AndroidCheat::AllWeapons),"PENDING"));
 for(int i:{0,2,3,4}){choice=i;RunCheatsPage(true);assert(calls.size()==1&&lLocalCodes==kButtonCheatGodMode);}
 choice=5;RunCheatsPage(true);assert(calls.size()==2&&calls.back()==8&&lLocalCodes==kButtonCheatGodMode);
 lLocalCodes=0;choice=2;RunCheatsPage(true);assert(calls.size()==3&&calls.back()==2&&lLocalCodes==kButtonCheatGuns);
 for(int i=0;i<AndroidCheatCount;i++)if(!(ExhumedCheatCapabilities&AndroidCheatBit(static_cast<AndroidCheat>(i))))assert(!AndroidCheatInvoke(ExhumedCheatCapabilities,static_cast<AndroidCheat>(i),&inLevel,ExhumedCheatAllowed,ExhumedCheatExecute));
}
}
int main(){SW::test();Ex::test();std::puts("PASS native cheat capability/gate/dispatch and Ex pending queue, permanent God status, one-shot map");}

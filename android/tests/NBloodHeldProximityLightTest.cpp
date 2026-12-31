// Actual source helpers with a native renderer/lifetime fixture (no assets).
#ifdef _MSC_VER
#define __attribute__(x)
#endif
#include <cstdint>
#include <cassert>
#include <cstdio>
constexpr int kWeaponProxyTNT=7,kStatDude=6,kMaxSprites=16,REND_POLYMER=4,PR_LIGHT_PRIO_HIGH_GAME=1;
struct SPR {int index,statnum,sectnum,z;};
struct XSPR {int health;};
struct PLAYER {int curWeapon,weaponQav,weaponState,weaponTimer,zWeapon;SPR *pSprite;XSPR *pXSprite;};
struct QAV {int nFrames=10,ticksPerFrame=5,at10=50; struct {struct {int picnum;} tiles[8];} frames[10];};
QAV qav; QAV *weaponQAV[28];
struct Size {int x,y;} tilesiz[3300]; struct Anim{int num;} picanm[3300]; intptr_t waloff[3300];
uint32_t values[5]={0x7aab81d4,0x7e70eb5f,0xb16eef45,0xb69b39c6,0xd8040fe6};
uint32_t Bcrc32(const void *p,int n,int seed){assert(n==728&&seed==0);return *static_cast<const uint32_t*>(p);}
SPR sprite[kMaxSprites];struct {int ceilingz,floorz;} sector[1]={{0,1000}};int numsectors=1;
struct {int lightId=-1;int *lightptr=nullptr;int lightcount=0;} gPolymerLight[kMaxSprites];
int pr_lighting=1, mode=REND_POLYMER, lastRange=0, add=0, del=0, live=0; int marker=0;
int videoGetRenderMode(){return mode;}
void NBloodForgetHeldProxSprite(int);
void DeleteLight(int n){NBloodForgetHeldProxSprite(n);auto &v=gPolymerLight[n];if(v.lightptr){++del;--live;}v.lightptr=nullptr;v.lightId=-1;}
void G_AddGameLight(int radius,int n,int z,int range,int color,int priority){assert(!radius&&z==400&&color==(144<<8)&&priority==PR_LIGHT_PRIO_HIGH_GAME);++add;lastRange=range;auto &v=gPolymerLight[n];if(!v.lightptr){v.lightptr=&marker;v.lightId=n;++live;}}
#include "../app/jni/nblood_held_prox.inc"
#include "../app/jni/nblood_held_prox_light.inc"
int main(){
 const int tiles[]={3184,3199,3200,3201,3202}; const int ranges[]={1536,1280,896,512,896};
 for(int i=0;i<5;i++){tilesiz[tiles[i]]={28,26};waloff[tiles[i]]=reinterpret_cast<intptr_t>(&values[i]);qav.frames[2*i].tiles[2].picnum=qav.frames[2*i+1].tiles[2].picnum=tiles[i];}
 weaponQAV[27]=&qav;nbloodOriginalProxIdle=true;sprite[2]={2,kStatDude,0,900};SPR &s=sprite[2];XSPR x{100};PLAYER p{kWeaponProxyTNT,27,7,0,500,&s,&x};
 for(int tick=0;tick<50000;tick++){const int want=ranges[tick%50/10];assert(NBloodHeldProxRange(&p,tick)==want);NBloodUpdateHeldProxLight(&p,tick);assert(lastRange==want&&live==1&&nbloodHeldProxOwner==2&&!gPolymerLight[2].lightcount);}
 // Native QAV27 also remains visually held in state9; timer and gameplay stay native.
 p.weaponState=9;
 for(int tick=0;tick<50000;tick++) { assert(NBloodHeldProxRange(&p,tick)==ranges[tick%50/10]);NBloodUpdateHeldProxLight(&p,tick);assert(live==1&&lastRange==ranges[tick%50/10]); }
 p.weaponState=7;
 // Native slot deletion/renderer reset and recreation must never delete a competitor.
 DeleteLight(2);assert(nbloodHeldProxOwner==-1&&live==0);gPolymerLight[2].lightptr=&marker;gPolymerLight[2].lightId=2;live=1;int calls=add;NBloodUpdateHeldProxLight(&p,0);assert(add==calls&&live==1&&nbloodHeldProxOwner==-1);DeleteLight(2);
 NBloodUpdateHeldProxLight(&p,0);assert(live==1);NBloodForgetHeldProxSprite(-1);gPolymerLight[2].lightptr=nullptr;gPolymerLight[2].lightId=-1;live=0;NBloodUpdateHeldProxLight(&p,0);assert(live==1);
 p.weaponQav=26;NBloodUpdateHeldProxLight(&p,0);assert(!live);p.weaponQav=27;NBloodUpdateHeldProxLight(&p,0);x.health=0;NBloodUpdateHeldProxLight(&p,1);assert(!live);x.health=100;NBloodUpdateHeldProxLight(&p,1);pr_lighting=0;NBloodUpdateHeldProxLight(&p,1);assert(!live);pr_lighting=1;NBloodUpdateHeldProxLight(&p,1);mode=0;NBloodUpdateHeldProxLight(&p,1);assert(!live);mode=REND_POLYMER;
 NBloodUpdateHeldProxLight(&p,0);NBloodUpdateHeldProxLight(nullptr,0);assert(!live);p.weaponState=-1;assert(!NBloodHeldProxRange(&p,0));p.weaponState=7;p.weaponTimer=1;assert(!NBloodHeldProxRange(&p,0));p.weaponTimer=0;values[0]^=1;assert(!NBloodHeldProxRange(&p,0));values[0]^=1;waloff[3184]=0;assert(!NBloodHeldProxRange(&p,0));waloff[3184]=reinterpret_cast<intptr_t>(&values[0]);nbloodOriginalProxIdle=false;assert(!NBloodHeldProxRange(&p,0));
 printf("PASS held proximity 100000 exact QAV phases, no duplicate light, native deletion/reset/replacement/weapon/death/lighting/menu cleanup, custom/cold fallback\n");
}

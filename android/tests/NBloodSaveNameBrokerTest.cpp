// Exercise the exact NBlood adapter with a deterministic common broker.
#include <cassert>
#include <cstdio>
#include <cstring>
struct CGameMenuEvent { int at0, at2; };
enum { kMenuEventEnter=6, sc_Enter=28, sc_kpad_Enter=156 };
struct CGameMenuItemZEditBitmap {
    char *at20; int at24,at28;
    void(*at30)(CGameMenuItemZEditBitmap *,CGameMenuEvent *);
    char bScan=0,at35=1,at37=0;
};
struct { bool m_bScanning=false; } gGameMenuMgr;
static bool gSaveGameActive=true;
static int flushScans,flushChars,clearKeys,requests,cancels,requestId,resultStatus,limit,callbacks;
static bool requestedOverwrite,allowEmpty;
static char draft[80];
static void keyFlushScans(){++flushScans;}
static void keyFlushChars(){++flushChars;}
static void KB_ClearKeyDown(int){++clearKeys;}
static void Bstrncpyz(char *d,const char *s,size_t n){std::strncpy(d,s,n);d[n-1]=0;}
struct AndroidMenuSaveNameResult { int status=0; char name[80]{}; };
int AndroidMenuRequestSaveName(const char *s,bool o,int n,bool empty){++requests;requestId=requests; requestedOverwrite=o;allowEmpty=empty;limit=n;resultStatus=0;Bstrncpyz(draft,s,sizeof(draft));return requestId;}
void AndroidMenuCancelSaveName(int id){assert(id==requestId);++cancels;requestId=0;resultStatus=-1;}
AndroidMenuSaveNameResult AndroidMenuPollSaveName(int id){AndroidMenuSaveNameResult r; if(id!=requestId){r.status=-1;return r;}r.status=resultStatus;Bstrncpyz(r.name,draft,sizeof(r.name)); if(r.status)requestId=0;return r;}
#include "../app/jni/nblood_save_name.inc"
static void save(CGameMenuItemZEditBitmap *r,CGameMenuEvent *e){++callbacks;assert(r->at28==4&&e->at0==kMenuEventEnter&&e->at2==0);assert(!nbSaveNameRow&&!nbSaveNameRequest&&!r->bScan&&!gGameMenuMgr.m_bScanning);NBloodCancelSaveName();}
int main(){
 char data[16]="<EMPTY>"; CGameMenuItemZEditBitmap row{data,16,4,save};row.at37=1;
 char backup[16];memcpy(backup,data,sizeof(data));
 NBloodBeginSaveName(&row);assert(requests==1&&allowEmpty&&limit==15&&!requestedOverwrite&&row.bScan&&gGameMenuMgr.m_bScanning&&data[0]==0);
 Bstrncpyz(draft,"Multi word name",sizeof(draft));assert(NBloodPollSaveName());assert(!strcmp(data,"Multi word name")&&callbacks==0);
 // A second row and repeated poll cannot generate an extra request or save.
 char second[16]="OLD";CGameMenuItemZEditBitmap another{second,16,9,save};NBloodBeginSaveName(&another);NBloodBeginSaveName(&row);assert(requests==1&&callbacks==0);
 resultStatus=-1;assert(NBloodPollSaveName());assert(!memcmp(data,backup,sizeof(data))&&!row.bScan&&!gGameMenuMgr.m_bScanning&&callbacks==0);assert(!NBloodPollSaveName());
 row.at37=0;Bstrncpyz(data,"OLD NAME",sizeof(data));memcpy(backup,data,sizeof(data));NBloodBeginSaveName(&row);const int oldId=requestId;assert(requestedOverwrite&&!strcmp(draft,"OLD NAME"));Bstrncpyz(draft,"Changed name",sizeof(draft));NBloodPollSaveName();NBloodCancelSaveName();assert(cancels==1&&!memcmp(data,backup,sizeof(data))&&callbacks==0);
 // Menu cancellation clears ownership before late Java completion.
 NBloodBeginSaveName(&row);assert(requestId!=oldId);Bstrncpyz(draft,"ABCDEFGHIJKLMNOPQRST",sizeof(draft));resultStatus=1;NBloodPollSaveName();assert(!strcmp(data,"ABCDEFGHIJKLMNO")&&callbacks==1);assert(!NBloodPollSaveName());
 // Non-name load row, missing callback, invalid storage width are never requested.
 another.at35=0;NBloodBeginSaveName(&another);another.at35=1;another.at30=nullptr;NBloodBeginSaveName(&another);another.at30=save;another.at24=1;NBloodBeginSaveName(&another);assert(requests==3&&callbacks==1);
 // Lifecycle cancellation never invokes the native save callback, even if a result is queued.
 NBloodBeginSaveName(&row);resultStatus=1;NBloodCancelSaveName();assert(callbacks==1&&cancels==2&&!NBloodPollSaveName());
 // A blank is an explicit accepted save; native renderer falls back to level name.
 NBloodBeginSaveName(&row);assert(allowEmpty);draft[0]=0;resultStatus=1;NBloodPollSaveName();assert(callbacks==2&&data[0]==0&&!NBloodPollSaveName());
 assert(flushScans==10&&flushChars==10&&clearKeys==10);
 std::puts("PASS NBlood actual save-name adapter: complete IME draft, original callback, 15-char cap, blank confirmation, cancel, stale owner, load untouched");
}

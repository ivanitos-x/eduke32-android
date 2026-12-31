#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

struct Sprite { int statnum, ang, tag7, x, y, bool1; };
using SPRITEp = Sprite *;
struct SECTOR_OBJECTstruct {
    int track, flags, max_damage, xmid, ymid, ang, mid_sector;
    SPRITEp controller, sp_child;
    int sp_num[2];
};
using SECTOR_OBJECTp = SECTOR_OBJECTstruct *;
struct PLAYERstruct {
    SECTOR_OBJECTp sop, sop_control, sop_remote, sop_riding;
    SPRITEp SpriteP, remote_sprite;
    short cursectnum;
    int camq16ang, q16ang, oq16ang, posx, posy, posz, Flags, action;
    int InventoryAmount[1];
    struct { int vel, svel, q16angvel; } input;
};
using PLAYERp = PLAYERstruct *;
struct DamageControl { int MaxHealth; };
constexpr int MAX_SECTOR_OBJECTS=20, SO_TANK=98, SO_TURRET=97, SO_TURRET_MGUN=96, SO_SPEED_BOAT=99;
constexpr int SOBJ_REMOTE_ONLY=1<<23, SOBJ_HAS_WEAPON=1<<11, SOBJ_BROKEN=1<<25;
constexpr int PF_WEAPON_DOWN=1, PF_CRAWLING=2, PF_JUMPING=4, PF_FALLING=8, PF_LOCK_CRAWL=16;
constexpr int INVENTORY_REPAIR_KIT=0, DIGI_USEBROKENVEHICLE=11, v3df_follow=1, v3df_dontpan=2;
constexpr int PLAYER_HEIGHT=48, STAT_SO_SHOOT_POINT=7, SO_DRIVE_SOUND=9, SO_IDLE_SOUND=10;
#define SO_EMPTY(sop) ((sop)->xmid == INT32_MAX)
#define TEST(v,m) ((v)&(m))
#define TEST_BOOL1(sp) ((sp)->bool1)
#define SP_TAG7(sp) ((sp)->tag7)
#define SET(v,m) ((v)|=(m))
#define RESET(v,m) ((v)&=~(m))
#define TRUE 1
#define FALSE 0
static Sprite sprite[32];
static DamageControl child{300};
static DamageControl *User[32];
static SECTOR_OBJECTstruct SectorObject[MAX_SECTOR_OBJECTS];
static PLAYERstruct player;
static SECTOR_OBJECTp playerObject;
static std::vector<int> trace;
static int fix16_from_int(int n) { return n*65536; }
static int getangle(int x,int y) {return x+y;}
SECTOR_OBJECTp PlayerOnObject(short) {return playerObject;}
void DoPlayerBeginRun(PLAYERp p) {trace.push_back(1); p->action=1;}
void PlayerSound(int sound,int*,int*,int*,int,PLAYERp p) {
    trace.push_back(sound); trace.push_back(p->sop ? 1 : 0);
}
void UseInventoryRepairKit(PLAYERp p) {
    trace.push_back(20); trace.push_back(p->sop && p->sop->controller==p->SpriteP);
    p->InventoryAmount[0]=0;
}
void VehicleSetSmoke(SECTOR_OBJECTp s, void *) {
    trace.push_back(21); trace.push_back(s->controller != nullptr);
}
void COVERupdatesector(int,int,short *s){trace.push_back(3); *s=2;}
void getzsofslope(short,int,int,int *cz,int *fz){*cz=120; *fz=230;}
void DoPlayerOperateMatch(PLAYERp,int start){trace.push_back(start?4:5);}
void DoPlayerResetMovement(PLAYERp){trace.push_back(6);}
void PlaySOsound(int,int sound){trace.push_back(sound);}
void StopSOsound(int){trace.push_back(7);}
void DoTankTreads(PLAYERp){trace.push_back(8);}
void DoPlayerBeginOperateTank(PLAYERp p){trace.push_back(30); p->action=SO_TANK;}
void DoPlayerBeginOperateTurret(PLAYERp p){trace.push_back(31); p->action=SO_TURRET;}
void DoPlayerBeginOperateBoat(PLAYERp p){trace.push_back(32); p->action=SO_SPEED_BOAT;}
void PlayerToRemote(PLAYERp){trace.push_back(33);}
void PlayerRemoteInit(PLAYERp){trace.push_back(34);}
void PlayerRemoteReset(PLAYERp p,short s){trace.push_back(35); p->cursectnum=s; p->posx=p->remote_sprite->x; p->posy=p->remote_sprite->y;}
#include "current.inc"
#include "baseline.inc"

static void setup(int track,int damage,int kit,int flags,int vel,int angular,int gun) {
    std::memset(&player,0,sizeof player);
    std::memset(SectorObject,0,sizeof SectorObject);
    std::memset(sprite,0,sizeof sprite);
    std::memset(User,0,sizeof User);
    for (auto &obj:SectorObject) {obj.xmid=INT32_MAX; obj.sp_num[0]=-1;}
    auto &s=SectorObject[3]; s.xmid=313; s.ymid=929; s.ang=123; s.mid_sector=4;
    s.track=track; s.flags=flags; s.max_damage=damage; s.sp_child=&sprite[3];
    s.sp_num[0]=gun?4:-1; s.sp_num[1]=-1; sprite[4].statnum=STAT_SO_SHOOT_POINT;
    playerObject=&s; User[3]=&child; player.SpriteP=&sprite[0];
    player.remote_sprite=&sprite[6]; sprite[5].tag7=3; sprite[5].x=27; sprite[5].y=60;
    player.cursectnum=1; player.posx=11; player.posy=13; player.posz=17;
    player.Flags=PF_CRAWLING|PF_JUMPING|PF_FALLING|PF_LOCK_CRAWL|PF_WEAPON_DOWN;
    player.InventoryAmount[0]=kit; player.input={vel,0,angular};
    trace.clear();
}
struct Snapshot {
    unsigned char p[sizeof player], so[sizeof SectorObject];
    std::vector<int> calls;
    Snapshot() : calls(trace) {
        std::memcpy(p,&player,sizeof p); std::memcpy(so,SectorObject,sizeof so);
    }
    void same(bool compareTrace=true) const {
        assert(std::memcmp(p,&player,sizeof p)==0);
        assert(std::memcmp(so,SectorObject,sizeof so)==0);
        if(compareTrace) assert(calls==trace);
    }
};
int main() {
    int parity=0, rejected=0;
    for(int remote=0;remote<2;remote++)
    for(int track:{96,97,98,99})
    for(int health:{-9999,300,0,-1})
    for(int motion=0;motion<4;motion++)
    for(int gun=0;gun<2;gun++)
    for(int remoteOnly=0;remoteOnly<=remote;remoteOnly++) {
        const int flags=(health<=0&&health!=-9999?SOBJ_BROKEN:0)|(remoteOnly?SOBJ_REMOTE_ONLY:0);
        setup(track,health,1,flags,motion&1,motion&2,gun);
        if(remote){player.remote_sprite=&sprite[5]; OldDoPlayerBeginRemoteOperate(&player,playerObject);}
        else OldDoPlayerBeginOperate(&player);
        Snapshot legacyStart;
        OldDoPlayerStopOperate(&player);
        Snapshot legacyStop;
        setup(track,health,1,flags,motion&1,motion&2,gun);
        if(remote) BeginRemoteOperateTrigger(&player,&sprite[5]);
        else DoPlayerBeginOperate(&player);
        legacyStart.same();
        DoPlayerStopOperate(&player);
        legacyStop.same();
        parity++;
    }
    for(int remote=0;remote<2;remote++)
    for(int health:{300,0})
    for(int track:{-1,0,90,91,92,93,94,95,100,255}) {
        setup(track,health,1,SOBJ_BROKEN,1,1,1);
        Snapshot initial;
        if(remote) BeginRemoteOperateTrigger(&player,&sprite[5]);
        else DoPlayerBeginOperate(&player);
        initial.same(); rejected++;
    }
    for(int remote=0;remote<2;remote++) {
        for(int invalid=0;invalid<5;invalid++){
            setup(98,0,1,SOBJ_BROKEN,1,1,1);
            if(invalid==0) playerObject->controller=&sprite[1];
            if(invalid==1) playerObject->controller=player.SpriteP;
            if(invalid==2) playerObject->xmid=INT32_MAX;
            if(invalid==3) playerObject->sp_child=nullptr;
            if(invalid==4) User[3]=nullptr;
            Snapshot initial;
            if(remote) BeginRemoteOperateTrigger(&player,&sprite[5]);
            else DoPlayerBeginOperate(&player);
            initial.same(); rejected++;
        }
        setup(98,0,0,SOBJ_BROKEN,1,1,1);
        Snapshot initial;
        if(remote) BeginRemoteOperateTrigger(&player,&sprite[5]);
        else DoPlayerBeginOperate(&player);
        initial.same(false); assert((trace==std::vector<int>{11,0})); rejected++;
    }
    setup(98,300,1,SOBJ_REMOTE_ONLY,1,1,1);
    Snapshot remoteOnly; DoPlayerBeginOperate(&player); remoteOnly.same(); rejected++;
    for(int idx=20;idx<=255;idx++) {
        setup(98,300,1,0,1,1,1);
        sprite[5].tag7=idx; Snapshot initial;
        BeginRemoteOperateTrigger(&player,&sprite[5]); initial.same(); rejected++;
    }
    setup(98,300,1,0,1,1,1);
    Snapshot noTrigger; BeginRemoteOperateTrigger(&player,nullptr); noTrigger.same(); rejected++;
    playerObject=nullptr; DoPlayerBeginOperate(&player);
    assert(player.action==1 && trace==std::vector<int>{1}); rejected++;
    setup(98,300,1,0,1,1,1);
    player.sop=player.sop_control=player.sop_remote=playerObject;
    playerObject->controller=&sprite[1];
    DoPlayerStopOperate(&player);
    assert(playerObject->controller==&sprite[1] && player.sop==nullptr && player.sop_control==nullptr && player.sop_remote==nullptr);
    assert((trace==std::vector<int>{6,1})); rejected++;
    setup(98,300,1,0,1,1,1);
    DoPlayerStopOperate(&player);
    assert((trace==std::vector<int>{6,1})); rejected++;
    std::printf("SW entry+stop legacy parity: %d valid cases; %d rejected/stale paths safe\n",parity,rejected);
}

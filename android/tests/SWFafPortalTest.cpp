#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <cstring>
#include "android_sw_faf_portal.h"
#include "polymer_shader_bits.h"
#define TRUE 1
#define FALSE 0
#define DIAGNOSTICS 0
#define ZMAX 400
#define STAT_FAF 0
#define STAT_CEILING_FLOOR_PIC_OVERRIDE 1
#define VIEW_LEVEL1 1
#define VIEW_LEVEL2 2
#define VIEW_THRU_CEILING 3
#define VIEW_THRU_FLOOR 4
#define FAF_MIRROR_PIC 2356
using fix16_t=int32_t;
struct Sect {int floorz, ceilingz, floorpicnum, ceilingpicnum, floorheinum, ceilingheinum;int wallptr,wallnum;};
static Sect sector[3]; static int numsectors=3;
struct Spr {short hitag,lotag,sectnum;int tag3,tag6,ang;};
struct Wall {int x,y,point2,nextsector,nextwall,cstat;};
static Wall wall[8]; static int numwalls=8;
static void getzsofslope(short sec,int,int,int32_t*c,int32_t*f){*c=sector[sec].ceilingz;*f=sector[sec].floorz;}
static Spr sprite[32];static int headspritestat[2],nexts[32],count;
#define TRAVERSE_SPRITE_STAT(head,i,nexti) for(i=head;i>=0;i=nexti) if((nexti=nexts[i]),true)
#define SPRITE_TAG3(i) sprite[i].tag3
#define SPRITE_TAG6(i) sprite[i].tag6
static struct {int zcount,sectnum[ZMAX],zval[ZMAX],pic[ZMAX],slope[ZMAX];} save;
static int regWater,regOpaque,beginWater,beginOpaque,draws,sprites,ends,resets;
static bool findOK,captureOK;static short failMatch=-1;static short findDest;
static Sect before[3];
static void polymer_linkedViewSurface(int,bool){++regWater;}
static void polymer_linkedViewSurfaceOpaque(int slot,int,bool){assert(slot==0);++regOpaque;}
static bool polymer_linkedViewBegin(){++beginWater;return captureOK;}
static bool polymer_linkedViewBeginPortal(int slot,const short* seed,int n){assert(slot==0&&n==1&&*seed==findDest);++beginOpaque;return captureOK;}
static bool find(bool floor,int*x,int*y,short*dest){
    *x+=17;*y-=9;*dest=findDest;
    // Duplicate level markers require LIFO restore.
    for(int k=0;k<2;++k){auto &sec=sector[2];int i=save.zcount++;
        save.sectnum[i]=2;save.zval[i]=floor?sec.floorz:sec.ceilingz;
        save.pic[i]=floor?sec.floorpicnum:sec.ceilingpicnum;save.slope[i]=floor?sec.floorheinum:sec.ceilingheinum;
        if(floor){sec.floorz+=100;sec.floorpicnum+=1;sec.floorheinum+=2;}
        else{sec.ceilingz+=100;sec.ceilingpicnum+=1;sec.ceilingheinum+=2;}
    }
    return findOK;
}
static bool FindFloorView(short match,int*x,int*y,int,short*dest){return match!=failMatch && find(false,x,y,dest);}
static bool FindCeilingView(short match,int*x,int*y,int,short*dest){return match!=failMatch && find(true,x,y,dest);}
static void renderDrawRoomsQ16(int x,int y,int z,fix16_t a,fix16_t h,short d){assert(x==18&&y==-7&&z==3&&a==4&&h==5&&d==findDest);assert(memcmp(before,sector,sizeof(sector))!=0);++draws;}
static void analyzesprites(int,int,int,bool){assert(memcmp(before,sector,sizeof(sector))==0);++sprites;}
static void post_analyzesprites(){}
static void renderDrawMasks(){}
static void polymer_linkedViewEnd(){++ends;}
static void polymer_linkedViewReset(){++resets;}
// INSERT PRODUCTION SW FAF
static void add(int stat,Spr sp){sprite[count]=sp;nexts[count]=headspritestat[stat];headspritestat[stat]=count++;}
static void setup(short level,int overrideKind,bool marker,bool valid){
    short rev=level==VIEW_LEVEL1?VIEW_LEVEL2:VIEW_LEVEL1;
    for(int i=0;i<3;++i)sector[i]={1000+i,50+i,12,13,4,7};
    if(level==VIEW_LEVEL1)sector[0].ceilingpicnum=marker?FAF_MIRROR_PIC:77;else sector[0].floorpicnum=marker?FAF_MIRROR_PIC:77;
    failMatch=-1;headspritestat[0]=headspritestat[1]=-1;count=0;save.zcount=0;
    add(STAT_FAF,{level,7,0,0,0});add(STAT_FAF,{rev,7,2,0,0});
    add(STAT_FAF,{VIEW_THRU_CEILING,7,0,0,0});if(valid)add(STAT_FAF,{VIEW_THRU_FLOOR,7,2,0,0});
    if(overrideKind)add(STAT_CEILING_FLOOR_PIC_OVERRIDE,{0,0,0,level==VIEW_LEVEL2,overrideKind==2?256:0});
    memcpy(before,sector,sizeof(sector));regWater=regOpaque=beginWater=beginOpaque=draws=sprites=ends=resets=0;
}
int main(){
    int tests=0;
    for(short level:{(short)VIEW_LEVEL1,(short)VIEW_LEVEL2})for(int overrideKind=0;overrideKind<3;++overrideKind)
    for(int marker=0;marker<2;++marker)for(int valid=0;valid<2;++valid)for(int found=0;found<2;++found)
    for(int dst=0;dst<2;++dst)for(int capture=0;capture<2;++capture){
        setup(level,overrideKind,marker,valid);findOK=found;findDest=dst?2:-1;captureOK=capture;
        auto kind=AndroidSWFAF::classify(marker,overrideKind!=0,overrideKind==2);assert(SW_LinkedSurfaces(7,level,false)==kind);
        SW_DrawPolymerFAF(1,2,3,4,5,0,7,level);
        assert(save.zcount==0&&memcmp(before,sector,sizeof(sector))==0);
        bool begin=kind&&valid&&found&&dst;
        assert(regWater==(begin&&kind==AndroidSWFAF::Water));assert(regOpaque==(begin&&kind==AndroidSWFAF::Opaque));
        assert(beginWater==regWater&&beginOpaque==regOpaque);
        assert(draws==(begin&&capture)&&sprites==draws&&ends==draws);
        ++tests;
    }
    // Airplane's floor535 is connected to untagged537 through reciprocal
    // wall3116(cstat1); masked side walls (cstat25) are not fallback sources.
    // Synthetic topology uses 0=portal535,1=neighbor537,2=remote422.
    for(int masked=0;masked<2;++masked)for(int closed=0;closed<2;++closed)
    for(int reciprocal=0;reciprocal<2;++reciprocal)for(int markerAngle=0;markerAngle<2;++markerAngle)
    for(short level:{(short)VIEW_LEVEL1,(short)VIEW_LEVEL2}){
        setup(level,0,true,true);
        sector[0].wallptr=0;sector[0].wallnum=2;
        sector[1].wallptr=2;sector[1].wallnum=2;
        wall[0]={0,0,1,1,2,17};wall[1]={100,0,0,-1,-1,0};
        wall[2]={100,0,3,0,reciprocal?0:-1,masked?25:1};
        wall[3]={0,0,2,-1,-1,0};
        if(closed)sector[1].floorz=sector[1].ceilingz;
        if(markerAngle)sprite[0].ang=1536;
        memcpy(before,sector,sizeof(sector));findOK=captureOK=true;findDest=2;
        assert(SW_PolymerFAFMatch(1,level,false)==-1);
        bool const expected=!masked&&!closed&&reciprocal&&!markerAngle;
        assert((SW_AdjacentPolymerFAF(1,level)==7)==expected);
        SW_DrawPolymerOverlap(1,2,3,4,5,1);
        assert(draws==int(expected));assert(save.zcount==0);
        ++tests;
    }
    // Mixed current tags: valid ceiling retains preference. A failed
    // destination resolve, or an unsupported ceiling tag, permits floor.
    for(int failure=0;failure<3;++failure){
        setup(VIEW_LEVEL1,0,true,true);sector[0].floorpicnum=FAF_MIRROR_PIC;
        add(STAT_FAF,{VIEW_LEVEL2,8,0,0,0});
        add(STAT_FAF,{VIEW_THRU_FLOOR,8,0,0,0});
        add(STAT_FAF,{VIEW_THRU_CEILING,8,2,0,0});
        if(failure==1)failMatch=7;
        if(failure==2)sector[0].ceilingpicnum=77;
        memcpy(before,sector,sizeof(sector));findOK=captureOK=true;findDest=2;
        assert(SW_PolymerFAFMatch(0,VIEW_LEVEL2,false)==8);
        SW_DrawPolymerOverlap(1,2,3,4,5,0);assert(draws==1);
        assert(save.zcount==0&&memcmp(before,sector,sizeof(sector))==0);
        ++tests;
    }
    // Conflicting authored adjacent matches must not pick one arbitrarily.
    setup(VIEW_LEVEL2,0,true,true);
    add(STAT_FAF,{VIEW_LEVEL2,8,0,0,0});
    add(STAT_FAF,{VIEW_THRU_FLOOR,8,0,0,0});
    add(STAT_FAF,{VIEW_THRU_CEILING,8,2,0,0});
    assert(SW_PolymerFAFMatch(0,VIEW_LEVEL2,true)==-2);
    // Failed begin clears registrations; no stale surface is retained.
    setup(VIEW_LEVEL1,0,true,true);findOK=true;findDest=2;captureOK=false;
    assert(!SW_DrawPolymerFAF(1,2,3,4,5,0,7,VIEW_LEVEL1));assert(resets==1);
    // Test actual shared shader fragment table for both layouts; no GL context.
    for(bool blood:{false,true}){
        auto bits=EDukePolymerShaderBits(blood);int n=blood?24:23;
        bool intMode=false, water=false,opaque=false,mirror=false;
        for(int i=0;i<n;++i){
            intMode|=strstr(bits[i].frag_def,"uniform int linkedView;")!=nullptr;
            water|=strstr(bits[i].frag_prog,"linkedView == 1")&&strstr(bits[i].frag_prog,"mix(mirrorTexel.rgb");
            opaque|=strstr(bits[i].frag_prog,"linkedView == 2) gl_FragColor = vec4(mirrorTexel.rgb, 1.0)")!=nullptr;
            mirror|=strstr(bits[i].frag_prog,"linkedView == 0")&&strstr(bits[i].frag_prog,"mirrorCoords");
        }
        assert(intMode&&water&&opaque&&mirror);
    }
    printf("PASS %d SW FAF policy/capture/restoration cases and both shared shader fragment modes\n",tests);
}

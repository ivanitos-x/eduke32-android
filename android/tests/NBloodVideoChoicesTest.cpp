#include "android_menu_runtime.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <limits>
static void check(bool v){if(!v)std::abort();}
extern "C" const char *AndroidMenuTextureFilterName(int i){static const char *names[]={"Nearest","Bilinear","Nearest mipmap","Bilinear mipmap","Nearest + mip blend","Trilinear"};return names[i];}
extern "C" const char *AndroidMenuAnisotropyName(int i){static const char *names[]={"Off","2x","4x","8x","16x"};return names[i];}
using GLuint=unsigned;using bssize_t=int;enum {TEXFILTER_OFF=0,TEXFILTER_ON=5,NUMGLFILTERMODES=6,REND_CLASSIC=0,REND_POLYMOST=3,REND_POLYMER=4,GL_TEXTURE0=0,GL_TEXTURE_2D=1,GL_TEXTURE_MAG_FILTER=2,GL_TEXTURE_MIN_FILTER=3,GL_TEXTURE_MAX_ANISOTROPY_EXT=4,GL_NEAREST=10,GLTEXCACHEADSIZ=2,HICTINT_MEMORY_COMBINATIONS=2,PTH_INDEXED=1,PTH_FORCEFILTER=2,PTH_HASFULLBRIGHT=4,HICR_FORCEFILTER=8,INVALIDATE_ART=9};
static int mode=REND_POLYMOST,gltexfiltermode=0,glanisotropy=1,unit=7,saves=0,savedFilter=-1,savedAniso=-1,invalidations=0,polymerInvalidations=0,resets=0;static unsigned bound=999;static struct {float maxanisotropy=16.f;} glinfo;static struct {int mag,min;} glfiltermodes[6]={{10,10},{11,11},{10,12},{11,13},{10,14},{11,15}};static GLuint polymosttext=777;
struct pthtyp {int flags;unsigned glpic;pthtyp *next,*ofb;};static struct {pthtyp *list[2]{};} texcache;
struct mdskinmap_t {unsigned texid[2];int flags;mdskinmap_t *next;};struct md2model_t{int mdnum,numskins;unsigned *texid;mdskinmap_t *skinmap;};static md2model_t *models[2]{};static int nextmodelid=0;
struct Write{int unit;unsigned texture;int param;float value;};static std::vector<Write> glWrites;
static int videoGetRenderMode(){return mode;}static void buildgl_resetSamplerObjects(){++resets;glanisotropy=std::clamp(glanisotropy,1,int(glinfo.maxanisotropy));gltexfiltermode=std::clamp(gltexfiltermode,0,5);}static void buildgl_activeTexture(int i){unit=i;}static void buildgl_bindTexture(int,unsigned t){bound=t;}static void glTexParameteri(int,int p,int v){glWrites.push_back({unit,bound,p,float(v)});}static void glTexParameterf(int,int p,float v){glWrites.push_back({unit,bound,p,v});}static float polymost_getanisotropy(){return float(std::clamp(glanisotropy,1,int(glinfo.maxanisotropy)));}
#define __ANDROID__ 1
#include "apply.inc"
#undef __ANDROID__
static void gltexinvalidatetype(int i){check(i==INVALIDATE_ART);++invalidations;}static void polymer_texinvalidate(){++polymerInvalidations;}
static void AndroidVideoApplyTextureFilter(){gltexinvalidatetype(INVALIDATE_ART);if(mode==REND_POLYMER)polymer_texinvalidate();gltexapplyprops();}
static void CONFIG_WriteSettings(){++saves;savedFilter=gltexfiltermode;savedAniso=glanisotropy;}
template<class T>static T clamp(T v,T lo,T hi){return std::clamp(v,lo,hi);}
struct CGameMenuItemZCycle {int m_nFocus=0,m_nItems=0;bool bEnable=true,bCanSelect=true;const char **names=nullptr;void (*callback)(CGameMenuItemZCycle*);CGameMenuItemZCycle(const char*,int,int,int,int,int,void(*cb)(CGameMenuItemZCycle*),const char **s,int n,int):m_nItems(n),names(s),callback(cb){}void SetTextArray(const char **s,int n,int i){names=s;m_nItems=n;m_nFocus=i;}};
#include "choices.inc"
static void verifyTexture(unsigned texture,int filter,int aniso){int n=0;for(auto w:glWrites)if(w.texture==texture){check(w.unit==0);if(w.param==GL_TEXTURE_MAG_FILTER)check(w.value==glfiltermodes[filter].mag);if(w.param==GL_TEXTURE_MIN_FILTER)check(w.value==glfiltermodes[filter].min);if(w.param==GL_TEXTURE_MAX_ANISOTROPY_EXT)check(w.value==aniso);++n;}check(n==3);}
int main(){
 NBloodAnisotropyChoices ac;for(int cap=1;cap<=20;++cap)for(int stored=-2;stored<=20;++stored){ac.read(stored,float(cap));check(ac.count<=ac.capacity&&ac.selected>=0&&ac.selected<ac.count);check(ac.values[ac.selected]==(stored==0?0:std::clamp(stored,1,std::min(cap,16))));for(int i=0;i<ac.count;++i)check(ac.values[i]>=0&&ac.values[i]<=std::min(cap,16));if(stored==0)check(!strcmp(ac.names[0],"Off (legacy)"));}ac.read(16,std::numeric_limits<float>::quiet_NaN());check(ac.limit==1);
 pthtyp bright{0,203,nullptr,nullptr},zero{0,0,nullptr,nullptr},forced{PTH_FORCEFILTER,104,&zero,nullptr},normal{PTH_HASFULLBRIGHT,102,&forced,&bright},indexed{PTH_INDEXED,101,&normal,nullptr};texcache.list[0]=&indexed;unsigned ids[]{301,0};mdskinmap_t skin{{303,0},HICR_FORCEFILTER,nullptr};md2model_t model{2,1,ids,&skin};models[0]=&model;nextmodelid=1;
 glanisotropy=0;gltexfiltermode=0;BloodRefreshVideoChoices();check(saves==0&&resets==0&&glanisotropy==0&&bloodFilterRow.m_nItems==6&&bloodAnisoRow.m_nFocus==0&&!strcmp(bloodAnisoRow.names[0],"Off (legacy)"));for(int i=0;i<6;++i)check(!strcmp(bloodFilterRow.names[i],AndroidMenuTextureFilterName(i)));bloodFilterRow.m_nFocus=2;BloodApplyMenuFilter(&bloodFilterRow);check(saves==1&&savedFilter==2&&savedAniso==0&&glanisotropy==0&&invalidations==1&&polymerInvalidations==0&&unit==0&&bound==777);verifyTexture(102,2,1);verifyTexture(203,2,1);verifyTexture(104,5,1);verifyTexture(301,2,1);verifyTexture(303,5,1);for(auto w:glWrites)check(w.texture!=0&&w.texture!=101&&w.texture!=999);check(glWrites.back().texture==777&&glWrites.back().value==GL_NEAREST);
 glWrites.clear();mode=REND_POLYMER;BloodRefreshVideoChoices();bloodFilterRow.m_nFocus=5;BloodApplyMenuFilter(&bloodFilterRow);check(saves==2&&polymerInvalidations==1&&savedAniso==0);BloodRefreshVideoChoices();for(int i=0;i<bloodAnisoChoices.count;++i)if(bloodAnisoChoices.values[i]==4)bloodAnisoRow.m_nFocus=i;glWrites.clear();BloodApplyMenuAniso(&bloodAnisoRow);check(saves==3&&savedFilter==5&&savedAniso==4);verifyTexture(102,5,4);BloodApplyMenuAniso(&bloodAnisoRow);check(saves==3);
 glinfo.maxanisotropy=3;BloodRefreshVideoChoices();check(bloodAnisoChoices.values[bloodAnisoChoices.selected]==3&&glanisotropy==4&&saves==3);glinfo.maxanisotropy=1;BloodRefreshVideoChoices();check(!bloodAnisoRow.bEnable);BloodApplyMenuAniso(&bloodAnisoRow);check(saves==3&&glanisotropy==4);mode=REND_CLASSIC;BloodRefreshVideoChoices();check(!bloodFilterRow.bEnable&&!bloodAnisoRow.bEnable);BloodApplyMenuFilter(&bloodFilterRow);BloodApplyMenuAniso(&bloodAnisoRow);check(saves==3&&gltexfiltermode==5&&glanisotropy==4);
 puts("PASS actual common NB GL texture0 bind routes: indexed/zero skip, ART/fullbright/forced/model skins/text filters; 460 anisotropy catalog cases, Classic/cap gates, Polymer invalidation, no open/no-op writes, unrelated raw setting preserved");
}

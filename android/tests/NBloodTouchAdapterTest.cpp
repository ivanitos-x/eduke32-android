#include "android_touch_settings.h"
#include "android_touch_input.h"
#include "android_menu_runtime.h"
#include "nblood_touch_move.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cmath>
static void check(bool x){if(!x)std::abort();}
static int writes=0;static bool failWrite=false;static CoreInput::TouchSettings state;
namespace CoreInput {
struct TouchSettingsOwner::Impl {};
TouchSettingsOwner::TouchSettingsOwner():impl(nullptr){} TouchSettingsOwner::~TouchSettingsOwner(){}
Load TouchSettingsOwner::open(char const*,Settings const &fallback){state={fallback,TouchInvert::Unset};return Load::Missing;}
TouchSettings TouchSettingsOwner::snapshot()const{return state;}
int touchSliderIndex(float v){return int(std::lround((v-1.f)*2.f));}
TouchEdit TouchSettingsOwner::setStep(TouchAxis axis,int step){++writes;if(failWrite)return TouchEdit::Unavailable;float *v[]={&state.axes.forward,&state.axes.strafe,&state.axes.pitch,&state.axes.yaw};*v[unsigned(axis)]=1.f+.5f*step;return TouchEdit::Applied;}
TouchEdit TouchSettingsOwner::setInvert(TouchInvert v){++writes;if(failWrite)return TouchEdit::Unavailable;state.invert=v;return TouchEdit::Applied;}
}
int32_t gMouseAimingFlipped=0;
#define SDL_Log(...) ((void)0)
#include "owner.inc"
enum {kMenuEventEnter=1,kMenuEventRight=2,kMenuSliderValue=1};
struct CGameMenuEvent{int at0;};
struct CGameMenuItem{virtual ~CGameMenuItem(){};const char *m_pzText=nullptr;void(*pPreDrawCallback)(CGameMenuItem*)=nullptr;};
struct CGameMenu{std::vector<CGameMenuItem*> rows;void Add(CGameMenuItem *p,bool){rows.push_back(p);}}; CGameMenu menuOptions;
struct CGameMenuItemSlider:CGameMenuItem{int nValue=0,nRangeLow=0,nRangeHigh=0,nStep=0;void(*pCallback)(CGameMenuItemSlider*)=nullptr;CGameMenuItemSlider()=default;CGameMenuItemSlider(const char *name,int,int,int,int,int value,int low,int high,int step,void(*cb)(CGameMenuItemSlider*),int,int,int){m_pzText=name;nValue=value;nRangeLow=low;nRangeHigh=high;nStep=step;pCallback=cb;}virtual bool Event(CGameMenuEvent& e){if(e.at0==kMenuEventRight){nValue++;pCallback(this);}else if(e.at0==kMenuEventEnter)pCallback(this);return false;}};
struct CGameMenuItemTitle:CGameMenuItem{CGameMenuItemTitle(const char *name,int,int,int,int){m_pzText=name;}};
struct CGameMenuItemChain:CGameMenuItem{CGameMenu *child;void(*callback)(CGameMenuItemChain*);CGameMenuItemChain(const char *name,int,int,int,int,int,CGameMenu *c,int,void(*cb)(CGameMenuItemChain*),int):child(c),callback(cb){m_pzText=name;}};
struct CGameMenuItemZBool:CGameMenuItem{bool at20;void(*cb)(CGameMenuItemZBool*);CGameMenuItemZBool(const char *name,int,int,int,int,bool v,void(*f)(CGameMenuItemZBool*),const char*,const char*):at20(v),cb(f){m_pzText=name;}};
extern "C" void AndroidOpenControlLayout(){}
extern "C" const AndroidMenuItem *AndroidMenuItems(AndroidMenuScreen screen,int *count){static constexpr AndroidMenuItem setup[]={AndroidMenuItem::Sensitivity,AndroidMenuItem::Buttons,AndroidMenuItem::Arrange},sens[]={AndroidMenuItem::RunSensitivity,AndroidMenuItem::StrafeSensitivity,AndroidMenuItem::LookSensitivity,AndroidMenuItem::TurnSensitivity,AndroidMenuItem::Spacer,AndroidMenuItem::Invert};if(screen==AndroidMenuScreen::TouchSetup){*count=3;return setup;}check(screen==AndroidMenuScreen::TouchSensitivity);*count=6;return sens;}
#include "menu.inc"
int main(){
 loadTouchSensitivity();check(writes==0);state.axes.forward=5.2f;addBloodTouchSetup();check(writes==0&&menuOptions.rows.size()==1);auto *setup=static_cast<CGameMenuItemChain*>(menuOptions.rows[0])->child;check(setup->rows.size()==3&&!strcmp(setup->rows[1]->m_pzText,"SENSITIVITY")&&!strcmp(setup->rows[2]->m_pzText,"ARRANGE TOUCH CONTROLS"));auto *sens=static_cast<CGameMenuItemChain*>(setup->rows[1])->child;check(sens->rows.size()==6);
 for(int i=0;i<4;++i){auto &row=touchRows[i];check(row.nRangeLow==0&&row.nRangeHigh==16&&row.nStep==1&&NBloodIsTouchSensitivitySlider(&row));row.pPreDrawCallback(&row);check(writes==0);}CGameMenuEvent enter{kMenuEventEnter};touchRows[0].Event(enter);check(writes==0&&state.axes.forward==5.2f);touchRows[0].pCallback(&touchRows[0]);check(writes==1&&state.axes.forward==5.f);touchRows[0].pCallback(&touchRows[0]);check(writes==1);
 CGameMenuEvent right{kMenuEventRight};touchRows[1].Event(right);check(writes==2&&state.axes.strafe==5.5f&&state.axes.pitch==5.f);failWrite=true;touchRows[2].Event(right);check(writes==3&&touchRows[2].nValue==8&&state.axes.pitch==5.f);failWrite=false;
 auto *invert=static_cast<CGameMenuItemZBool*>(sens->rows[5]);gMouseAimingFlipped=1;invert->pPreDrawCallback(invert);check(invert->at20&&writes==3);invert->at20=false;invert->cb(invert);check(writes==4&&state.invert==CoreInput::TouchInvert::Normal&&gMouseAimingFlipped==1&&!invert->at20);invert->cb(invert);check(writes==4);gMouseAimingFlipped=0;check(!NBloodTouchGetInvert());
 uint64_t traces=0;for(int x=-100;x<=100;++x)for(int y=-100;y<=100;++y){float a=x/100.f,b=y/100.f;auto old=NBloodTouchMove::mix(11,-13,a,b,true);CoreInput::scaleTouchMovement(a,b,CoreInput::Settings{});auto cur=NBloodTouchMove::mix(11,-13,a,b,true);check(old.forward==cur.forward&&old.strafe==cur.strafe);++traces;}CoreInput::Settings nondefault{};nondefault.forward=2.5f;nondefault.strafe=9.f;float a=0.f,b=1.f;CoreInput::scaleTouchMovement(a,b,nondefault);check(a==0&&b==.5f);a=1;b=1;CoreInput::scaleTouchMovement(a,b,nondefault);check(a*a+b*b<=1.00001f);
 AndroidLookAxis x,y;x.AddRelative(.25);y.AddRelative(.25);check(x.Read(5.f,AndroidLookAxis::YawScale)==y.Read(5.f,AndroidLookAxis::YawScale,1.f));x.AddRelative(.25);y.AddRelative(.25);check(x.Read(5.f,AndroidLookAxis::YawScale,1.f)==400&&y.Read(2.5f,AndroidLookAxis::YawScale,.5f)==200);
 printf("PASS NB native Touch Setup/Sensitivity widgets; deliberate off-grid edit, no focus/open/Enter/repeated writes, rollback/invert fallback, %llu default tick movement pairs and independent gains\n",(unsigned long long)traces);
}

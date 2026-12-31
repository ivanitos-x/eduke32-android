#include "android_nblood_menu_choices.h"
#include <cstdlib>
static void check(bool x){if(!x)std::abort();}
enum {kMenuEventUp,kMenuEventDown,kMenuEventLeft,kMenuEventRight,kMenuEventEnter};
struct CGameMenuEvent {int at0;};
struct Menu { void FocusPrevItem(){} void FocusNextItem(){} };static Menu menu;
struct CGameMenuItem {bool Event(CGameMenuEvent &){return true;}};
struct CGameMenuItemSliderFloat:CGameMenuItem {float fValue=0,*pValue=nullptr,fStep=1.f,fRangeLow=0.f,fRangeHigh=100.f;void(*pCallback)(CGameMenuItemSliderFloat*)=nullptr;Menu *pMenu=&menu;bool Event(CGameMenuEvent&);};
CGameMenuItemSliderFloat itemOptionsControlMouseSensitivity,itemOptionsControlMouseXSensitivity,itemOptionsControlMouseYSensitivity,another;
static float ClipRangeF(float v,float lo,float hi){return std::clamp(v,lo,hi);}
#include "identity.inc"
#include "event.inc"
static int calls=0;static void apply(CGameMenuItemSliderFloat *row){*row->pValue=row->fValue;++calls;}
int main(){for(auto row : {&itemOptionsControlMouseSensitivity,&itemOptionsControlMouseXSensitivity,&itemOptionsControlMouseYSensitivity,&another}){float v=10.4f;row->pValue=&v;row->pCallback=apply;CGameMenuEvent enter{kMenuEventEnter},right{kMenuEventRight},left{kMenuEventLeft},up{kMenuEventUp};row->Event(up);check(v==10.4f);row->Event(enter);check(v==10.4f);row->Event(right);check(v==(row==&another?11.4f:11.f));row->Event(left);check(v==(row==&another?10.4f:10.f));v=100.f;row->Event(right);check(v==100.f);v=0.f;row->Event(left);check(v==0.f);}check(calls==20);puts("PASS actual generated NB native Event: three row identities, stored fractional values unchanged on focus/Enter, stepped +/- only target rows, callback parity and endpoints");}

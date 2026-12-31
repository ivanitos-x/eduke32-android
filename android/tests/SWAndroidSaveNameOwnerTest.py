"""Source-derived SW save owner retirement fixture using the real shared broker."""
from pathlib import Path
import argparse,os,re,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2]);p.add_argument('--broker-root',type=Path);a=p.parse_args();root=a.root.resolve();broker=(a.broker_root or root).resolve();source=(root/'source/sw/src/menus.cpp').read_text(encoding='utf8')
def get(name):
 m=re.search(r'(?:static )?(?:void|bool) '+name+r'\([^\n]*\)\n\{',source);assert m,name
 i=m.end();depth=1
 while depth:
  c=source[i];depth+=int(c=='{')-int(c=='}');i+=1
 return source[m.start():i]
assert re.search(r'ExitMenus\(void\)\s*\{\s*#ifdef EDUKE_ANDROID_VOIDSW\s*SW_CancelSaveName\(\);',source)
assert 'if(swSaveNameRequest && !SW_SaveNameOwnerValid()){SW_CancelSaveName();return TRUE;}' in source
code=r'''
#include "android_menu_runtime.h"
#include <cassert>
#include <cstdio>
#define FALSE false
struct MenuGroup{int cursor;};
MenuGroup SaveGameGroup{},other{};MenuGroup *currentmenu=&SaveGameGroup;
bool UsingMenus=true,InMenuLevel=false,MenuInputMode=true,SavePrompt=true;
int swSaveNameRequest=0,swSaveNameSlot=-1,cancels=0,flushes=0,clears=0;
void AndroidMenuCancelSaveName(int request){++cancels;AndroidMenuAbortSaveName(request);}
void KB_FlushKeyboardQueue(){++flushes;}
void KB_ClearKeysDown(){++clears;}
'''+ '\n'.join(get(n) for n in ('SW_CancelSaveName','SW_SaveNameOwnerValid','SW_SaveDialogPending'))+r'''
int begin(int slot){UsingMenus=true;InMenuLevel=false;currentmenu=&SaveGameGroup;currentmenu->cursor=slot;swSaveNameSlot=slot;swSaveNameRequest=AndroidMenuBeginSaveName(79,false);MenuInputMode=SavePrompt=true;return swSaveNameRequest;}
int main(){
 int good=begin(3);assert(SW_SaveDialogPending() && AndroidMenuSaveNamePending(good) && cancels==0);
 AndroidMenuSubmitSaveName(good,"accepted",true);assert(SW_SaveDialogPending() && cancels==0);
 assert(AndroidMenuPollSaveName(good).status==1);swSaveNameRequest=0;swSaveNameSlot=-1;
 for(int bad=0;bad<6;++bad){
  int req=begin(4);AndroidMenuSubmitSaveName(req,"must not save",true);
  switch(bad){case 0:UsingMenus=false;break;case 1:currentmenu=&other;break;case 2:currentmenu=nullptr;break;case 3:swSaveNameSlot=10;break;case 4:currentmenu->cursor=5;break;case 5:InMenuLevel=true;break;}
  assert(!SW_SaveDialogPending());assert(swSaveNameRequest==0&&swSaveNameSlot==-1&&!MenuInputMode&&!SavePrompt);
  assert(AndroidMenuPollSaveName(req).status==-1);assert(!SW_SaveDialogPending());assert(cancels==bad+1&&flushes==bad+1&&clears==bad+1);
 }
 int old=begin(1);int newer=AndroidMenuBeginSaveName(24,false);SW_CancelSaveName();assert(AndroidMenuSaveNamePending(newer)&&AndroidMenuPollSaveName(old).status==-1);assert(cancels==7);
 AndroidMenuSubmitSaveName(newer,"new",true);assert(AndroidMenuPollSaveName(newer).status==1);
 SW_CancelSaveName();assert(cancels==7);
 puts("SW native save owner valid commit, six invalidations, repeated cancel/stale owner PASS");
}
'''
with tempfile.TemporaryDirectory(prefix='sw-save-owner-',dir=str(root) if a.broker_root else None) as tmp:
 tmp=Path(tmp);src=tmp/'test.cpp';src.write_text(code,encoding='utf8');exe=tmp/('test.exe' if os.name=='nt' else 'test');inc=broker/'source/build/include';runtime=broker/'android/app/jni/menu_runtime.cpp'
 if os.name=='nt':cmd=['cl','/nologo','/EHsc','/std:c++17','/O2','/DDIAGNOSTICS=1','/I'+str(inc),str(runtime),str(src),'/Fe:'+str(exe)]
 else:cmd=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-pthread','-DDIAGNOSTICS=1','-I'+str(inc),str(runtime),str(src),'-o',str(exe)]
 subprocess.run(cmd,cwd=tmp,check=True);subprocess.run([str(exe)],cwd=tmp,check=True)

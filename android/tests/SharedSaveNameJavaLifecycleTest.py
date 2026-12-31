"""Run actual GameActivity inline editor owner/show/cancel/finish methods in a UI mock.
This is an ordering fixture, not an Android device/IME integration claim.
"""
from pathlib import Path
import argparse,re,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[2]);p.add_argument('--javac',default='javac');p.add_argument('--java',default='java');a=p.parse_args();root=a.root.resolve();source=(root/'android/app/src/main/java/com/codex/eduke32/GameActivity.java').read_text(encoding='utf8')
def method(name):
 m=re.search(r'    private (?:void|boolean) '+name+r'\([^\n]*\) \{',source);assert m,name
 i=m.end();depth=1
 while depth:
  c=source[i];depth+=int(c=='{')-int(c=='}');i+=1
 return source[m.start():i]
# Actual Activity owns the only delayed and callback routes (not synthetic tests).
begin=method('beginInlineSaveName');assert begin.index('if(!nativeSaveNamePending(request))return')<begin.index('if(inlineSaveInput!=null)finishInlineSave(false)')
assert 'ownsInlineSave(this,request)' in begin and begin.count('ownsInlineSave(input,request)')>=3
assert re.search(r'onPause\(\) \{\s*inlineSavePaused=true;[^}]*if\(inlineSaveInput!=null\)inlineSaveShowPending=true;',source)
assert 'inlineSavePaused=false;\n        if(inlineSaveShowPending)showInlineSaveKeyboard();' in source
assert re.search(r'onDestroy\(\) \{\s*inlineSaveDestroying=true;\s*inlineSaveShowPending=false;\s*if\(inlineSaveInput!=null&&!mBrokenLibraries\)finishInlineSave\(false\);',source)
body='\n'.join(method(n) for n in ('ownsInlineSave','showInlineSaveKeyboard','cancelInlineSaveName','finishInlineSave'))
body=body.replace('android.widget.EditText','EditText').replace('android.view.inputmethod.InputMethodManager','InputMethodManager')
code=r'''
import java.util.*;
public class SaveNameUiTest {
  static class ViewGroup { int removed; void removeView(EditText v){removed++;} }
  static class EditText { String text="draft"; ViewGroup parent=new ViewGroup(); int focused; String getText(){return text;} Object getWindowToken(){return this;} Object getParent(){return parent;} void requestFocus(){focused++;} }
  static class InputMethodManager { static final int SHOW_IMPLICIT=1; int shown,hidden; void showSoftInput(EditText input,int flag){shown++;} void hideSoftInputFromWindow(Object token,int flags){hidden++;} }
  static class Window { int mode; void setSoftInputMode(int m){mode=m;} }
  EditText inlineSaveInput,mSurface=new EditText(); int inlineSaveRequest,previousSaveSoftInputMode=42;
  boolean inlineSavePaused,inlineSaveDestroying,inlineSaveShowPending,focus=true;
  final InputMethodManager imm=new InputMethodManager(); final Window window=new Window(); int restores;
  final Set<Integer> pending=new HashSet<>(); final List<String> results=new ArrayList<>(); final ArrayDeque<Runnable> queued=new ArrayDeque<>();
  static final String INPUT_METHOD_SERVICE="input";
  boolean nativeSaveNamePending(int r){return pending.contains(r);}
  void nativeSaveNameResult(int r,String name,boolean accepted){results.add(r+":"+name+":"+accepted);pending.remove(r);}
  Object getSystemService(String key){return imm;}
  Window getWindow(){return window;}
  boolean hasWindowFocus(){return focus;}
  void restoreGameWindow(){restores++;}
  void runOnUiThread(Runnable runnable){queued.add(runnable);}
  void open(int r){inlineSaveRequest=r;inlineSaveInput=new EditText();pending.add(r);}
  static void check(boolean value){if(!value)throw new AssertionError();}
'''+body+r'''
  public static void main(String[] args){
    SaveNameUiTest h=new SaveNameUiTest();h.open(1);EditText old=h.inlineSaveInput;
    h.cancelInlineSaveName(1); // old cancellation queued before next owner appears
    h.open(2);h.queued.remove().run();check(h.ownsInlineSave(h.inlineSaveInput,2));check(!h.ownsInlineSave(old,1));check(h.results.isEmpty());
    h.inlineSavePaused=true;h.showInlineSaveKeyboard();check(h.inlineSaveShowPending&&h.imm.shown==0&&h.inlineSaveInput.text.equals("draft"));
    h.inlineSavePaused=false;h.focus=false;h.showInlineSaveKeyboard();check(h.inlineSaveShowPending&&h.imm.shown==0);
    h.focus=true;h.showInlineSaveKeyboard();check(!h.inlineSaveShowPending&&h.imm.shown==1&&h.inlineSaveInput.focused==1);
    h.pending.remove(2);h.showInlineSaveKeyboard();check(h.inlineSaveInput==null&&h.results.equals(List.of("2:draft:false"))&&h.restores==1);
    h.open(3);h.inlineSaveDestroying=true;h.finishInlineSave(false);check(h.inlineSaveInput==null&&h.restores==1&&h.mSurface.focused==1&&h.results.get(1).equals("3:draft:false"));
    h.inlineSaveDestroying=false;h.open(4);h.finishInlineSave(true);h.finishInlineSave(true);check(h.results.size()==3&&h.results.get(2).equals("4:draft:true")&&h.window.mode==42);
    System.out.println("Actual shared Java save editor owner/cancel/pause/destroy ordering PASS");
  }
}
'''
with tempfile.TemporaryDirectory(prefix='save-name-ui-',dir=str(root) if (root/'native-proof.py').exists() else None) as folder:
 folder=Path(folder);src=folder/'SaveNameUiTest.java';src.write_text(code,encoding='utf8');subprocess.run([a.javac,str(src)],cwd=folder,check=True);subprocess.run([a.java,'-cp',str(folder),'SaveNameUiTest'],cwd=folder,check=True)

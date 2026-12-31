"""Compile the actual Activity raw dispatch and mode refresh methods with fake MotionEvents."""
from pathlib import Path
import tempfile, subprocess, sys

root=Path(__file__).resolve().parents[2]
source=(root/"android/app/src/main/java/com/codex/eduke32/GameActivity.java").read_text()
owner=root/"android/app/src/main/java/com/codex/eduke32/SharedMenuPointerOwner.java"
javac=sys.argv[1] if len(sys.argv)>1 else "javac"
java=sys.argv[2] if len(sys.argv)>2 else "java"
def method(anchor):
    start=source.index(anchor)
    brace=source.index("{",start)
    depth=1; end=brace+1
    while depth:
        if source[end]=="{":depth+=1
        if source[end]=="}":depth-=1
        end+=1
    return source[start:end]
raw=method("private void trackSharedMenuPointer(MotionEvent event)")
update=method("void updateInputMode()")
# Keep assertions on integration anchors, not a copied model of dispatch.
dispatch=method("public boolean dispatchTouchEvent(MotionEvent event)")
assert dispatch.index("trackSharedMenuPointer(event)") < dispatch.index("super.dispatchTouchEvent(event)",dispatch.index("trackSharedMenuPointer(event)"))
assert "cancelPointers(false)" in method("private void cancelPointers()")
assert "if(!keepSharedMenu)sharedMenuOwner.cancel(sharedMenuSink);" in method("private void cancelPointers(boolean keepSharedMenu)")
child=method("public boolean onTouchEvent(MotionEvent event)")
# GameActivity has other onTouchEvent handlers; isolate the real TouchControls one.
start=source.index("@Override public boolean onTouchEvent(MotionEvent event)",source.index(raw))
tail=source[start:]
assert "Raw SW cancel was already owned at Activity dispatch." in tail and "cancelPointers(true);" in tail
assert "cancelPointers();" in method("protected void onPause()")
assert "cancelPointers();" in method("public void onWindowFocusChanged(boolean hasFocus)")
assert "cancelPointers();" in method("protected void onSizeChanged(int w,int h,int oldw,int oldh)")
assert "cancelPointers();" in method("public void openControlLayout()")

stub=r"""
package com.codex.eduke32;
import java.util.ArrayList;
import java.util.List;
public class ActualSwMenuRoute {
    enum GamePreset { SHADOWWARRIOR; static GamePreset fromId(String name){return SHADOWWARRIOR;} }
    static class Intent { String getStringExtra(String key){return "shadowwarrior";} }
    static class Activity { Intent getIntent(){return new Intent();} void releaseBlankTap(){} }
    static class MotionEvent {
        static final int ACTION_DOWN=0,ACTION_UP=1,ACTION_MOVE=2,ACTION_CANCEL=3,ACTION_POINTER_UP=6;
        final int action, id, x,y;final long time;
        MotionEvent(int action,long time,int id,int x,int y){this.action=action;this.time=time;this.id=id;this.x=x;this.y=y;}
        int getActionMasked(){return action;} int getActionIndex(){return 0;} long getDownTime(){return time;}
        int getPointerCount(){return id<0?0:1;} int getPointerId(int i){return id;}
        int findPointerIndex(int pointer){return pointer==id?0:-1;}
    }
    final SharedMenuPointerOwner sharedMenuOwner=new SharedMenuPointerOwner();
    final List<String> trace=new ArrayList<>();
    final SharedMenuPointerOwner.Sink sharedMenuSink=(p,x,y)->trace.add(p+":"+x+":"+y);
    final Activity activity=new Activity();
    final int TOUCH_BLANK=1,TOUCH_GAME=5;
    int inputMode=5,mode=5,deathTapCount; boolean gameInputMode=true,deathTap;
    String[] gameFunctions;
    int nativeTouchMode(){return mode;}
    String[] nativeGameFunctions(){return new String[0];}
    void cancelPointers(boolean keepSharedMenu){if(!keepSharedMenu)sharedMenuOwner.cancel(sharedMenuSink);}
    void invalidate(){}
    float menuX(MotionEvent e,int i){return e.x;}
    float menuY(MotionEvent e,int i){return e.y;}
"""
driver=r"""
    void event(int action,long time,int id,int x,int y){
        // This order matches actual Activity dispatch then TouchControls update.
        trackSharedMenuPointer(new MotionEvent(action,time,id,x,y));updateInputMode();
    }
    void check(String... expected){
        if(!trace.equals(List.of(expected)))throw new AssertionError(trace+" != "+List.of(expected));
        trace.clear();
    }
    public static void main(String[] args){
        ActualSwMenuRoute t=new ActualSwMenuRoute();
        t.mode=3;t.event(0,100,0,160,80);t.event(1,100,0,160,80);
        t.check("0:160.0:80.0","2:160.0:80.0");
        t.mode=4;t.event(0,200,0,160,145);t.event(2,200,0,160,100);t.event(1,200,0,160,100);
        t.check("0:160.0:145.0","1:160.0:100.0","2:160.0:100.0");
        t.event(0,210,0,160,190);t.event(1,210,0,160,190);
        t.check("0:160.0:190.0","2:160.0:190.0");
        for(int i=0;i<4;++i){
            t.event(0,300+i,1,160,80);t.cancelPointers(false);
            t.event(2,300+i,1,170,90);t.event(1,300+i,1,170,90);t.event(3,300+i,-1,0,0);
            t.check("0:160.0:80.0","3:0.0:0.0");
        }
        t.event(0,400,1,160,80);t.cancelPointers(false);
        t.event(0,410,1,160,190);
        t.event(2,400,1,170,90);t.event(1,400,1,170,90);t.event(3,400,-1,0,0);
        t.event(1,410,1,160,190);
        t.check("0:160.0:80.0","3:0.0:0.0","0:160.0:190.0","2:160.0:190.0");
        t.event(0,500,2,160,80);t.mode=3;t.updateInputMode();
        t.event(1,500,2,160,80);
        t.check("0:160.0:80.0","3:0.0:0.0");
        t.event(0,600,2,160,80);t.event(3,600,-1,0,0);
        t.check("0:160.0:80.0","3:0.0:0.0");
        System.out.println("Actual Activity SW raw route: taps/drag/footer, mode-before-refresh, lifecycle, late events passed");
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    src=d/"ActualSwMenuRoute.java";src.write_text(stub+raw+update+driver)
    subprocess.run([javac,"-d",str(d),str(owner),str(src)],check=True)
    subprocess.run([java,"-cp",str(d),"com.codex.eduke32.ActualSwMenuRoute"],check=True)

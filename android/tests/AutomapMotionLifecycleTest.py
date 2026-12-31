"""Host contract test of verbatim GameActivity blank-tap and automap methods.

MotionEvent, native JNI calls, Handler and ScaleGestureDetector are fakes.
This tests Java routing/reset/pan/rotation and delayed action bookkeeping,
not the Android framework's detector internals or actual input delivery.
Run: python android/tests/AutomapMotionLifecycleTest.py [javac] [java]
"""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
java_root = root / "android/app/src/main/java/com/codex/eduke32"
source = (java_root / "GameActivity.java").read_text(encoding="utf-8")


def method(signature):
    start = source.index(signature)
    assert source.count(signature) == 1, signature
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


methods = [
    "private enum BlankTap",
    "private void releaseBlankTap()",
    "private void beginBlankTap()",
    "public boolean dispatchTouchEvent(MotionEvent event)",
    "protected void onPause()",
    "private void pulseAction(int action)",
    "private void releaseTapActions()",
    "void updateInputMode()",
    "private void cancelPointers()",
    "protected void onSizeChanged(int w,int h,int oldw,int oldh)",
    "private void handleMapRotation(MotionEvent event)",
    "private void handleMapTouch(MotionEvent event)",
]
fixture = r"""
import java.util.*;

class FakeSDL {
    int forwarded;
    public boolean dispatchTouchEvent(AutomapMotionLifecycleTest.MotionEvent event){forwarded++;return false;}
    protected void onPause(){}
}
class android { static class view { static class inputmethod { static class InputMethodManager {
    static int SHOW_IMPLICIT=1;
    void showSoftInput(Object target,int flags){throw new AssertionError();}
}}}}
class org { static class libsdl { static class app { static class BuildConfig {
    static boolean DIAGNOSTICS=false;
}}}}
public class AutomapMotionLifecycleTest extends FakeSDL {
    static final int ACTION_MENU_SELECT=7, INPUT_METHOD_SERVICE=0;
    static final int TOUCH_BLANK=1;
    BlankTap blankTap=BlankTap.IDLE;
    AutomapMotionLifecycleTest touchControls=this;
    boolean mBrokenLibraries, volumeKeyCaptured, tileInspectorForeground, diagnosticsEnabled;
    Object controlLayout;
    Runnable refreshTouchVisibility;
    static class Overlay {
        void clearTileInspector(){} void background(boolean value){} void requestFocus(){}
        void cancel(){} boolean touch(MotionEvent event){return false;}
    }
    Overlay diagnostics, inlineSaveInput, demoControls, soundtrack=new Overlay();
    void traceSession(String label){} void trackSharedMenuPointer(MotionEvent event){}
    Object getSystemService(int name){throw new AssertionError();}
    static final int TOUCH_GAME=5, TOUCH_AUTOMAP=6;
    static class MotionEvent {
        static final int ACTION_DOWN=0,ACTION_UP=1,ACTION_MOVE=2,ACTION_CANCEL=3,
            ACTION_POINTER_DOWN=5,ACTION_POINTER_UP=6;
        final int action; final int[] ids; final float[] x,y;
        MotionEvent(int action,int[] ids,float[] x,float[] y) {
            this.action=action;this.ids=ids;this.x=x;this.y=y;
        }
        int getActionMasked(){return action;}
        int getPointerCount(){return ids.length;}
        int getPointerId(int i){return ids[i];}
        float getX(){return getX(0);} float getY(){return getY(0);}
        float getX(int i){return x[i];} float getY(int i){return y[i];}
    }
    static class Handler {
        Set<Runnable> pending=new HashSet<>();
        void removeCallbacks(Runnable r){pending.remove(r);}
        void postDelayed(Runnable r,long ms){check(ms==100);pending.add(r);}
    }
    static class Keys {
        int size(){return 0;} void clear(){}
    }
    static class Pointer {int role;}
    static class Pointers {
        int size(){return 0;} Pointer valueAt(int i){throw new AssertionError();}
        void removeAt(int i){throw new AssertionError();}
    }
    // Only records delivery to the framework boundary; no emulation of the
    // real detector's state machine. A device test is required for that.
    static class ScaleDetector {
        int cancels,events; boolean active;
        void onTouchEvent(MotionEvent event){
            events++;
            active=event.getPointerCount()>1 && event.action!=MotionEvent.ACTION_CANCEL;
            if(event.action==MotionEvent.ACTION_CANCEL)cancels++;
        }
        boolean isInProgress(){return active;}
    }
    final AutomapMotionLifecycleTest activity=this;
    final Handler mainHandler=new Handler();
    final HashMap<Integer,Runnable> pendingTapReleases=new HashMap<>();
    final Keys keyPointers=new Keys();
    final Pointers pointers=new Pointers();
    final ScaleDetector mapScale=new ScaleDetector();
    final List<String> actions=new ArrayList<>();
    int mode=TOUCH_GAME,inputMode=TOUCH_GAME,tapId=-1;
    int mapPanPointer=-1;
    float mapPanX,mapPanY,moveAxisX,moveAxisY,lookAxisX,lookAxisY;
    int width=1000,height=500,resetCount,panCount,rotateCount;
    float panX,panY,rotation;
    boolean gameInputMode=true,deathTap,mapRotationActive;
    double mapPreviousAngle;
    String[] gameFunctions;
    int getWidth(){return width;} int getHeight(){return height;}
    void invalidate(){} void loadLayout(){} boolean held(int role){return false;}
    void setButton(int role,boolean down){throw new AssertionError();}
    boolean handleKeys(MotionEvent event){return false;}
    boolean interactive(){return false;}
    void releaseFireSources(){}
    void nativeWorldTap(int a,int b,int c,int d){}
    int nativeTouchMode(){return mode;}
    String[] nativeGameFunctions(){return new String[0];}
    void nativeAction(int a,boolean d){actions.add(a+":"+d);}
    void nativeMove(float x,float y){check(x==0&&y==0);}
    void nativeLookJoystick(float x,float y){check(x==0&&y==0);}
    void nativeReset(){check(blankTap!=BlankTap.HELD);resetCount++;if(recordReset)actions.add("reset");}
    boolean recordReset;
    void touch(int action){check(dispatchTouchEvent(one(action,0,2,3)));}
    void blankTests(){
        recordReset=true;
        for(int interruption=0;interruption<8;interruption++) {
            mode=1;updateInputMode();actions.clear();
            touch(MotionEvent.ACTION_DOWN);
            touch(MotionEvent.ACTION_POINTER_UP);
            check(actions.equals(List.of("reset","7:true")));
            actions.clear();
            switch(interruption) {
                case 0: touch(MotionEvent.ACTION_UP);break;
                case 1: touch(MotionEvent.ACTION_CANCEL);break;
                case 2: onPause();focus(false);break;
                case 3: focus(false);focus(false);onPause();break;
                case 4: mode=TOUCH_GAME;updateInputMode();break;
                case 5: mode=TOUCH_AUTOMAP;updateInputMode();break;
                case 6: onSizeChanged(1000,600,1000,500);break;
                case 7: touchControls=null;onPause();focus(false);touchControls=this;break;
            }
            if(interruption>=2) {
                focus(true);
                touch(MotionEvent.ACTION_MOVE);
                touch(MotionEvent.ACTION_UP);
            }
            check(actions.get(0).equals("7:false"));
            if(interruption>=2)check(actions.contains("reset"));
            actions.removeIf("reset"::equals);
            check(actions.equals(List.of("7:false")) && forwarded==0 && blankTap==BlankTap.IDLE);
        }
        mode=TOUCH_GAME;updateInputMode();actions.clear();
        mode=1;touch(MotionEvent.ACTION_DOWN);
        mode=TOUCH_GAME;updateInputMode();
        check(actions.equals(List.of("reset","7:true","7:false")));
        touch(MotionEvent.ACTION_UP);
        check(actions.size()==3 && forwarded==0);
        mode=1;updateInputMode();actions.clear();
        pulseAction(7);
        touch(MotionEvent.ACTION_DOWN);
        check(mainHandler.pending.isEmpty());
        focus(false);focus(true);
        // Android may begin a fresh stream without delivering the previous UP.
        touch(MotionEvent.ACTION_DOWN);touch(MotionEvent.ACTION_UP);
        actions.removeIf("reset"::equals);
        check(actions.equals(List.of("7:true","7:false","7:true","7:false","7:true","7:false")));
        mode=TOUCH_GAME;updateInputMode();
        check(!dispatchTouchEvent(one(MotionEvent.ACTION_DOWN,0,0,0)) && forwarded==1);
        System.out.println("PASS blank Enter pairing, interrupted streams, delayed release and reset order");
    }
    void nativeMapPan(float x,float y){check(mode==TOUCH_AUTOMAP);panCount++;panX=x;panY=y;}
    void nativeMapRotate(float radians){check(mode==TOUCH_AUTOMAP);rotateCount++;rotation=radians;}
    static void check(boolean v){if(!v)throw new AssertionError();}
    static MotionEvent one(int action,int id,float x,float y){
        return new MotionEvent(action,new int[]{id},new float[]{x},new float[]{y});
    }
    static MotionEvent two(int action,float x,float y){
        return new MotionEvent(action,new int[]{3,7},new float[]{0,x},new float[]{0,y});
    }
    void test(){
        pulseAction(15); pulseAction(15);
        check(actions.equals(List.of("15:true")) && mainHandler.pending.size()==1);
        mode=TOUCH_AUTOMAP;updateInputMode();
        check(actions.equals(List.of("15:true","15:false")) && mainHandler.pending.isEmpty());
        check(!gameInputMode && mapPanPointer==-1 && resetCount==1);
        pulseAction(15);
        check(actions.get(2).equals("15:true"));
        handleMapTouch(one(MotionEvent.ACTION_DOWN,3,100,100));
        handleMapTouch(one(MotionEvent.ACTION_MOVE,3,200,150));
        check(panCount==1 && Math.abs(panX-.1)<1e-6 && Math.abs(panY-.1)<1e-6);
        handleMapTouch(two(MotionEvent.ACTION_POINTER_DOWN,100,0));
        handleMapTouch(two(MotionEvent.ACTION_MOVE,0,100));
        check(rotateCount==1 && Math.abs(rotation-Math.PI/2)<1e-6 && mapPanPointer==-1);
        handleMapTouch(two(MotionEvent.ACTION_POINTER_UP,0,100));
        handleMapTouch(one(MotionEvent.ACTION_MOVE,3,900,400));
        check(panCount==1 && !mapRotationActive);
        handleMapTouch(one(MotionEvent.ACTION_MOVE,3,910,410));
        check(panCount==2);
        // Actual map cancellation path also retires the pending pulse.
        handleMapTouch(one(MotionEvent.ACTION_CANCEL,3,910,410));
        check(mapScale.cancels==1 && mapPanPointer==-1 && !mapRotationActive);
        check(mainHandler.pending.isEmpty() && actions.get(3).equals("15:false"));
        handleMapTouch(one(MotionEvent.ACTION_MOVE,3,999,499));
        check(panCount==2);
        // Resize and mode exits cancel Java-owned pan/rotation baselines.
        onSizeChanged(1200,600,1000,500);
        check(mapPanPointer==-1 && !mapRotationActive);
        handleMapTouch(two(MotionEvent.ACTION_POINTER_DOWN,100,0));
        mode=7;updateInputMode();check(!mapRotationActive && mapPanPointer==-1);
        mode=TOUCH_AUTOMAP;updateInputMode();
        handleMapTouch(two(MotionEvent.ACTION_MOVE,0,100));check(rotateCount==1);
        // Focus/pause's actual cancelPointers call clears native state too.
        int before=resetCount;cancelPointers();
        check(resetCount==before+1 && !mapRotationActive && mapPanPointer==-1);
        mode=TOUCH_GAME;updateInputMode();check(gameInputMode);
        System.out.println("PASS verbatim Java automap lifecycle: pulse, pan, rotation, multi-pointer, cancel, resize, mode and focus reset");
    }
    public static void main(String[] args){new AutomapMotionLifecycleTest().test();new AutomapMotionLifecycleTest().blankTests();}
"""
# Execute the production focus-loss block without the unrelated display code.
focus = method("public void onWindowFocusChanged(boolean hasFocus)")
block = method("if(!hasFocus && !mBrokenLibraries)")
assert block in focus
fixture += "void focus(boolean hasFocus) {" + block + "}\n"
fixture += "\n".join(method(sig) for sig in methods) + "\n}\n"
# Tie the tested methods to the actual production lifecycle entry points.
for anchor in ("if (inputMode == TOUCH_AUTOMAP) {", "handleMapTouch(event);",
               "if (touchControls != null) touchControls.cancelPointers();"):
    assert anchor in source, anchor
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    test = work / "AutomapMotionLifecycleTest.java"
    test.write_text(fixture, encoding="utf-8")
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else "javac", str(test)], cwd=work, check=True)
    subprocess.run([sys.argv[2] if len(sys.argv)>2 else "java", "-cp", str(work), "AutomapMotionLifecycleTest"], cwd=work, check=True)

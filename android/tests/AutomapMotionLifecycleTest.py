"""Host contract test of verbatim GameActivity blank, death, shortcut and automap routing.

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
    "private void cancelPointers(boolean keepSharedMenu)",
    "protected void onSizeChanged(int w,int h,int oldw,int oldh)",
    "private void handleMapRotation(MotionEvent event)",
    "private void handleMapTouch(MotionEvent event)",
    "private void cancelDeathGesture()",
    "private void handleDeathPromptTouch(MotionEvent event)",
    "public boolean onTouchEvent(MotionEvent event)",
]
fixture = r"""
import java.util.*;

class FakeSDL {
    int forwarded;
    public boolean dispatchTouchEvent(AutomapMotionLifecycleTest.MotionEvent event){forwarded++;return false;}
    protected void onPause(){}
}
class android { static class view {
static class ViewConfiguration {
    static ViewConfiguration get(Object context){return new ViewConfiguration();}
    int getScaledTouchSlop(){return 8;}
}
static class inputmethod { static class InputMethodManager {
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
        void clearTileInspector(){} void setFrameGraphForeground(boolean foreground){} void background(boolean value){} void requestFocus(){}
        void cancel(){} boolean touch(MotionEvent event){return false;}
    }
    Overlay diagnostics, inlineSaveInput, demoControls, soundtrack=new Overlay();
    boolean inlineSavePaused, inlineSaveShowPending;
    void showInlineSaveKeyboard(){throw new AssertionError("unrelated save UI in touch fixture");}
    void traceSession(String label){} void trackSharedMenuPointer(MotionEvent event){}
    Object getSystemService(int name){throw new AssertionError();}
    static final int TOUCH_GAME=5, TOUCH_AUTOMAP=6, TOUCH_CONSOLE=7, TOUCH_DEATH_PROMPT=9, TOUCH_DEATH_CAMERA=10;
    static class TouchScreenMode { static boolean routesShortcutKeys(int mode){return mode==5||mode==8;} }
    static class Resources {
        static class Metrics { float density=1; }
        Metrics getDisplayMetrics(){return new Metrics();}
    }
    Resources getResources(){return new Resources();}
    Object getContext(){return this;}
    FakeSDL mSurface;
    void trackTap(MotionEvent e){throw new AssertionError("unexpected gameplay tap");}
    void beginPointer(MotionEvent e,int i){throw new AssertionError("unexpected gameplay down");}
    void movePointer(MotionEvent e,int i){throw new AssertionError("unexpected gameplay move");}
    void endPointer(int id){throw new AssertionError("unexpected gameplay up");}
    void sendMenuBack(){pulseAction(8);}
    static class MotionEvent {
        static final int ACTION_DOWN=0,ACTION_UP=1,ACTION_MOVE=2,ACTION_CANCEL=3,
            ACTION_POINTER_DOWN=5,ACTION_POINTER_UP=6;
        final int action, index; final int[] ids; final float[] x,y; final long downTime;
        MotionEvent(int action,int[] ids,float[] x,float[] y) {
            this(action,0,1,ids,x,y);
        }
        MotionEvent(int action,int index,long downTime,int[] ids,float[] x,float[] y) {
            this.action=action;this.index=index;this.downTime=downTime;this.ids=ids;this.x=x;this.y=y;
        }
        int getActionMasked(){return action;}
        int getPointerCount(){return ids.length;}
        int getPointerId(int i){return ids[i];}
        int getActionIndex(){return index;}
        long getDownTime(){return downTime;}
        int findPointerIndex(int id){for(int i=0;i<ids.length;i++)if(ids[i]==id)return i;return -1;}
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
    final SharedMenuPointerOwner sharedMenuOwner=new SharedMenuPointerOwner();
    final SharedMenuPointerOwner.Sink sharedMenuSink=(phase,x,y)->{throw new AssertionError("unexpected raw menu pointer");};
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
    int deathPointerId=-1;
    long deathDownTime;
    float deathTouchX,deathTouchY;
    boolean nativeResetClearsKeys=true;
    final Set<Integer> nativeHeld=new HashSet<>();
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
    void nativeAction(int a,boolean d){actions.add(a+":"+d);if(d)nativeHeld.add(a);else nativeHeld.remove(a);}
    void nativeMove(float x,float y){check(x==0&&y==0);}
    void nativeLookJoystick(float x,float y){check(x==0&&y==0);}
    void nativeReset(){
        check(blankTap!=BlankTap.HELD);
        check(pendingTapReleases.isEmpty() && nativeHeld.isEmpty());
        check(deathPointerId<0);
        if(nativeResetClearsKeys) nativeHeld.clear();
        resetCount++;if(recordReset)actions.add("reset");
    }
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
    void pulseTests() {
        recordReset=true;
        // Models the important native distinction: CoreInput releases
        // mapped keys on reset; Blood SDL key events need explicit Java UP.
        for(boolean coreRelease:new boolean[]{true,false}) {
            nativeResetClearsKeys=coreRelease;
            for(int reason=0;reason<6;reason++) {
                mode=TOUCH_GAME;updateInputMode();actions.clear();
                pulseAction(8);
                Runnable old=pendingTapReleases.get(8);
                pulseAction(8); // same-generation repeat extends the pulse
                Runnable retired=pendingTapReleases.get(8);
                check(old!=retired && actions.equals(List.of("8:true")));
                old.run(); // already-canceled callback can't release current owner
                check(actions.equals(List.of("8:true")) && pendingTapReleases.get(8)==retired);
                switch(reason) {
                    case 0: mode=3;updateInputMode();break;
                    case 1: onSizeChanged(1200,600,1000,500);break;
                    case 2: onPause();break;
                    case 3: focus(false);break;
                    case 4: onTouchEvent(one(MotionEvent.ACTION_CANCEL,1,0,0));break;
                    case 5: cancelPointers();break;
                }
                check(actions.get(1).equals("8:false") && actions.get(2).equals("reset"));
                check(nativeHeld.isEmpty() && pendingTapReleases.isEmpty() && mainHandler.pending.isEmpty());
                pulseAction(8);
                Runnable current=pendingTapReleases.get(8);
                retired.run(); // late callback must not retire the new generation
                check(pendingTapReleases.get(8)==current && nativeHeld.contains(8));
                mainHandler.removeCallbacks(current);current.run();
                actions.removeIf("reset"::equals);
                check(actions.equals(List.of("8:true","8:false","8:true","8:false")));
                check(pendingTapReleases.isEmpty() && nativeHeld.isEmpty());
            }
        }
        System.out.println("PASS shortcut pulses: all reset reasons, explicit UP-before-reset and stale callback ownership");
    }
    static MotionEvent deathEvent(int action,long stamp,int id,float x,float y) {
        return new MotionEvent(action,0,stamp,new int[]{id},new float[]{x},new float[]{y});
    }
    void drainPulses(){
        for(Runnable r:List.copyOf(mainHandler.pending)){mainHandler.removeCallbacks(r);r.run();}
    }
    void deathTests() {
        recordReset=true;
        for(int target:new int[]{TOUCH_DEATH_PROMPT,TOUCH_DEATH_CAMERA}) {
            mode=target;updateInputMode();actions.clear();
            onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,100,3,500,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_UP,100,3,500,250));
            drainPulses();check(actions.equals(List.of("7:true","7:false")));
            actions.clear();
            // A valid edge gesture can move beyond tap slop before crossing
            // the Back threshold. It may fire exactly one Back, never Enter.
            onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,101,3,5,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,101,3,25,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,101,3,90,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,101,3,150,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_UP,101,3,150,250));
            drainPulses();check(actions.equals(List.of("8:true","8:false")));
            actions.clear();
            onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,102,3,500,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,102,3,520,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_UP,102,3,520,250));
            check(actions.isEmpty());
            onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,103,3,995,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,103,3,910,250));
            onTouchEvent(deathEvent(MotionEvent.ACTION_UP,103,3,910,250));
            drainPulses();check(actions.equals(List.of("8:true","8:false")));
            for(int reason=0;reason<7;reason++) {
                mode=target;updateInputMode();actions.clear();
                long stamp=200+reason;
                onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,stamp,3,5,250));
                switch(reason) {
                    case 0: cancelPointers();break;
                    case 1: focus(false);focus(true);break;
                    case 2: onPause();break;
                    case 3: onSizeChanged(1200,600,1000,500);break;
                    case 4: mode=TOUCH_GAME;updateInputMode();mode=target;updateInputMode();break;
                    case 5: // framework CANCEL may lack pointer coordinates
                        onTouchEvent(new MotionEvent(MotionEvent.ACTION_CANCEL,0,stamp,new int[0],new float[0],new float[0]));break;
                    case 6:
                        onTouchEvent(new MotionEvent(MotionEvent.ACTION_POINTER_DOWN,1,stamp,new int[]{3,4},new float[]{5,100},new float[]{250,250}));break;
                }
                onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,stamp,3,90,250));
                onTouchEvent(deathEvent(MotionEvent.ACTION_UP,stamp,3,90,250));
                actions.removeIf("reset"::equals);check(actions.isEmpty());
                // A fresh gesture may reuse a pointer ID. Stale events with
                // the canceled stream's downTime must not retire it.
                onTouchEvent(deathEvent(MotionEvent.ACTION_DOWN,stamp+1000,3,500,250));
                onTouchEvent(deathEvent(MotionEvent.ACTION_MOVE,stamp,3,90,250));
                onTouchEvent(deathEvent(MotionEvent.ACTION_UP,stamp,3,90,250));
                onTouchEvent(new MotionEvent(MotionEvent.ACTION_CANCEL,0,stamp,new int[0],new float[0],new float[0]));
                check(actions.isEmpty());
                onTouchEvent(deathEvent(MotionEvent.ACTION_UP,stamp+1000,3,500,250));
                drainPulses();check(actions.equals(List.of("7:true","7:false")));
            }
        }
        System.out.println("PASS death prompt/camera: valid taps, both edge swipes, drag/multipointer, 14 cancellations and stale stream ownership");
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
    public static void main(String[] args){
        new AutomapMotionLifecycleTest().test();
        new AutomapMotionLifecycleTest().blankTests();
        new AutomapMotionLifecycleTest().pulseTests();
        new AutomapMotionLifecycleTest().deathTests();
    }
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
    owner = work / "SharedMenuPointerOwner.java"
    owner.write_text((java_root / owner.name).read_text(encoding="utf-8").replace("package com.codex.eduke32;", "", 1), encoding="utf-8")
    subprocess.run([sys.argv[1] if len(sys.argv)>1 else "javac", str(test), str(owner)], cwd=work, check=True)
    subprocess.run([sys.argv[2] if len(sys.argv)>2 else "java", "-cp", str(work), "AutomapMotionLifecycleTest"], cwd=work, check=True)

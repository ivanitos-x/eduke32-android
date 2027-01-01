"""Run the GameActivity shutdown path with deterministic SDL and SAF gates."""
import os, subprocess, tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'app/src/main/java/com/codex/eduke32/GameActivity.java').read_text()
start=src.index('mainHandler.removeCallbacksAndMessages(null);',src.index('protected void onDestroy()'))
body=src[src.index('\n',start):src.index('\n    }',start)]
fixture=r'''
import java.util.concurrent.*;
class SDL {
    static CountDownLatch sdl=new CountDownLatch(1), release=new CountDownLatch(1),
        timer=new CountDownLatch(1), flushing=new CountDownLatch(1), saved=new CountDownLatch(1);
    static volatile Thread watchdog,mSDLThread;
    static volatile boolean mBrokenLibraries;
    static volatile int kills;
    static void waitFor(CountDownLatch gate) {
        try { if(!gate.await(5,TimeUnit.SECONDS)) throw new AssertionError(); }
        catch(InterruptedException e){throw new AssertionError(e);}
    }
    void onDestroy(){sdl.countDown(); waitFor(release);}
}
class GameActivity extends SDL {
    String attempt="test",session="live",safResources="tree";
    static volatile Boolean ack;
    static volatile boolean flushResult=true;
    SessionLeaseClient.GameLease exclusiveLease;
    boolean nativeStartAuthorized=true;
    static class SessionLeaseClient {static class GameLease{void acknowledge(boolean value){ack=value;}void abortBeforeStart(){ack=true;}}}
    boolean isFinishing(){return true;}
    boolean isChangingConfigurations(){return false;}
    static class android {
        static class os {
            static class SystemClock {
                static void sleep(int millis){assert millis==4000;watchdog=Thread.currentThread();waitFor(timer);}
            }
            static class Process {
                static int myPid(){return 1;}
                static void killProcess(int pid){kills++;}
            }
        }
        static class util {static class Log {static void w(String a,String b){}}}
    }
    static class DiagnosticApp {static void phase(String a,String b){}}
    static class SaveFolderSync {static boolean flush(){flushing.countDown();waitFor(saved);return flushResult;}}
    void onDestroy(){
''' + body + r'''
    }
    public static void main(String[] args)throws Exception {
        GameActivity activity=new GameActivity();
        boolean coordinated=args[0].startsWith("handoff");
        if(coordinated)activity.exclusiveLease=new SessionLeaseClient.GameLease();
        boolean alive=args[0].equals("handoffNativeStillAlive");
        boolean preNative=args[0].equals("handoffPreNativeAbort");
        if(preNative)activity.nativeStartAuthorized=false;
        if(alive){mSDLThread=new Thread(()->waitFor(saved));mSDLThread.start();}
        flushResult=!args[0].equals("handoffFailed");
        Thread ui=new Thread(activity::onDestroy);
        ui.start();waitFor(sdl);
        boolean blocked=args[0].equals("blockedSDL");
        if(coordinated){
            assert watchdog==null && kills==0 && ack==null;
            release.countDown();
            if(alive){ui.join(3000);assert !ui.isAlive()&&Boolean.FALSE.equals(ack)&&kills==0&&flushing.getCount()==1;saved.countDown();mSDLThread.join(3000);}
            else if(preNative){ui.join(3000);assert !ui.isAlive()&&Boolean.TRUE.equals(ack)&&kills==1&&flushing.getCount()==1;}
            else{
                waitFor(flushing);
                assert watchdog==null && kills==0 && ack==null;
                saved.countDown();ui.join(3000);
                assert !ui.isAlive() && Boolean.valueOf(flushResult).equals(ack) && kills==1;
            }
        }else{
            if(!blocked){release.countDown();waitFor(flushing);}
            timer.countDown();
            long until=System.nanoTime()+TimeUnit.SECONDS.toNanos(3);
            while(watchdog==null && System.nanoTime()<until)Thread.yield();
            watchdog.join(3000);
            int during=kills;
            release.countDown();saved.countDown();ui.join(3000);
            assert !watchdog.isAlive() && !ui.isAlive();
            assert during==(blocked?1:0):"premature kills="+during;
            assert kills==during+1;
        }
        System.out.println("PASS "+args[0]);
    }
}
'''
jdk=Path(os.environ['JAVA_HOME'])/'bin'
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'GameActivity.java'
    f.write_text(fixture)
    subprocess.run([jdk/'javac',f],check=True)
    for case in ['blockedSDL','blockedSAF','handoffSaved','handoffFailed','handoffNativeStillAlive','handoffPreNativeAbort']:
        subprocess.run([jdk/'java','-ea','-cp',d,'GameActivity',case],check=True,timeout=15)


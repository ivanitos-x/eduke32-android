"""Run the actual observer/start/schedule/sync/flush methods with a gated provider."""
from pathlib import Path
import os, subprocess, tempfile

java = Path(__file__).resolve().parents[1]/'app/src/main/java/com/codex/eduke32'
source = (java/'SaveFolderSync.java').read_text()
fields = source[source.index('    private static final ScheduledExecutorService'):source.index('    private static final class Binding')]
methods = source[source.index('    static synchronized void start('):source.index('    private static boolean syncLocked(')]
activity = (java/'GameActivity.java').read_text()
assert activity.index('SaveFolderSync.flush();') < activity.index('android.os.Process.killProcess',activity.index('SaveFolderSync.flush();'))
assert source.count('FileLock ignored = lock.getChannel().lock()') == 2
fixture = r"""
import java.io.*;
import java.util.*;
import java.util.concurrent.*;
class SaveFolderSync {
    static class Context {Context getApplicationContext(){return this;}}
    static class GameSession {static int value;static int pid(Context c){return value;}}
    static class SessionLeaseClient {static boolean launching;static boolean localLaunching(){return launching;}}
    static class Uri {static Uri parse(String v){return new Uri();}}
    static class GamePreset {static GamePreset fromId(String id){return new GamePreset();}}
    static class Binding {
        final File profile; final GamePreset game;
        Binding(Context c,GamePreset g,Uri u,File p)throws IOException{
            profile=p; game=g;
            if(p.getName().equals("fail"))throw new IOException();
        }
    }
    static class NativeSaveFiles {static boolean allowed(GamePreset g,String path){return path.endsWith(".sav");}}
    static class DiagnosticApp {static void stage(String detail){}}
    static void warn(Context c,Exception e){}
    static CountDownLatch entered=new CountDownLatch(1),release=new CountDownLatch(1),stopped=new CountDownLatch(1);
    abstract static class FileObserver {
        static final int CLOSE_WRITE=8,MOVED_TO=128;
        FileObserver(String path,int events){}
        void startWatching(){}
        void stopWatching(){stopped.countDown();}
        abstract void onEvent(int event,String path);
    }
    static void await(CountDownLatch l){
        try{if(!l.await(5,TimeUnit.SECONDS))throw new AssertionError("timeout");}
        catch(InterruptedException e){throw new AssertionError(e);}
    }
    static volatile int local=1;
    static List<String> writes=new CopyOnWriteArrayList<>();
    static boolean syncLocked(Binding b){
        assert Thread.holdsLock(io) && !Thread.holdsLock(events) && !Thread.holdsLock(SaveFolderSync.class);
        writes.add(b.profile.getName()+local);
        if(writes.size()==1){entered.countDown();await(release);}
        return true;
    }
    static void start(String name){start(new Context(),"rr","tree",name);}
    public static void main(String[] args)throws Exception{
        ExecutorService callers=Executors.newCachedThreadPool();
        try{
            start("A");FileObserver first=observer;
            await(entered);
            local=2;
            callers.submit(()->first.onEvent(8,"slot.sav")).get(2,TimeUnit.SECONDS);
            ScheduledFuture<?> scheduled=pending;
            first.onEvent(8,"config.cfg");assert pending==scheduled;
            first.onEvent(128,"slot.sav");assert scheduled.isCancelled();
            Future<?> finalWrite=callers.submit(SaveFolderSync::flush);
            await(stopped);assert !finalWrite.isDone();
            callers.submit(()->first.onEvent(8,"late.sav")).get(2,TimeUnit.SECONDS);
            assert active==null && pending==null;
            release.countDown();assert Boolean.TRUE.equals(finalWrite.get(3,TimeUnit.SECONDS));
            assert writes.equals(Arrays.asList("A1","A2")):writes;
            start("B");Binding old=active;FileObserver second=observer;
            CountDownLatch running=new CountDownLatch(1);
            Future<?> obsolete;
            synchronized(io){
                obsolete=callers.submit(()->{running.countDown();sync(old);});
                await(running);
                start("C");ScheduledFuture<?> latest=pending;
                second.onEvent(8,"late.sav");assert pending==latest;
            }
            obsolete.get(2,TimeUnit.SECONDS);
            assert flush();assert !flush();
            assert writes.equals(Arrays.asList("A1","A2","C2")):writes;
            start("D");start("fail");flush();
            assert writes.size()==3 && active==null && observer==null;
            File closed=java.nio.file.Files.createTempDirectory("closed-session-test").toFile();
            try {
                GameSession.value=42;assert !recoverClosed(new Context(),new GamePreset(),new Uri(),closed);
                GameSession.value=0;SessionLeaseClient.launching=true;assert !recoverClosed(new Context(),new GamePreset(),new Uri(),closed);
                SessionLeaseClient.launching=false;assert recoverClosed(new Context(),new GamePreset(),new Uri(),closed);
                assert writes.size()==4;
            }finally{closed.delete();}
            System.out.println("PASS blocked provider, debounce, final save, stale binding and failed start");
        }finally{release.countDown();worker.shutdownNow();callers.shutdownNow();}
    }
"""
jdk = Path(os.environ['JAVA_HOME'])/'bin' if 'JAVA_HOME' in os.environ else None
with tempfile.TemporaryDirectory() as d:
    f=Path(d)/'SaveFolderSync.java'
    f.write_text(fixture+fields+methods+'}')
    subprocess.run([str(jdk/'javac') if jdk else 'javac',str(f)],check=True)
    subprocess.run([str(jdk/'java') if jdk else 'java','-ea','-cp',d,'SaveFolderSync'],check=True,timeout=20)

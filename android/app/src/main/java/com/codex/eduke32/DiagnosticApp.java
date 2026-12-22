package com.codex.eduke32;

import android.app.Application;
import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.os.Build;
import android.os.Process;
import android.util.Log;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.List;

/** App-owned diagnostics, available even when SDL/native initialization never starts. */
public final class DiagnosticApp extends Application {
    private static File directory;
    private static String process = "unknown";

    static String attempt(String id) {
        return id!=null && id.matches("[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}") ? id : "unknown";
    }
    static void phase(String id,String event) {
        stage("bootMs="+android.os.SystemClock.elapsedRealtime()+" pid="+Process.myPid()
                +" attempt="+attempt(id)+" phase="+event);
    }
    private static String pendingId(Context context) {
        try (FileInputStream in=new FileInputStream(new File(context.getFilesDir(),"last-launch.json"))) {
            byte[] id=new byte[36];
            if(in.read(id)==36)return new String(id,StandardCharsets.US_ASCII);
        } catch(IOException ignored) {}
        return null;
    }

    @Override public void onCreate() {
        super.onCreate();
        directory = new File(getFilesDir(), "diagnostics");
        directory.mkdirs();
        process = getPackageName();
        try {
            if (Build.VERSION.SDK_INT >= 28) process = Application.getProcessName();
            else {
                ActivityManager am=(ActivityManager)getSystemService(ACTIVITY_SERVICE);
                List<ActivityManager.RunningAppProcessInfo> list=am.getRunningAppProcesses();
                if(list!=null) for(ActivityManager.RunningAppProcessInfo p:list)
                    if(p.pid==Process.myPid()) process=p.processName;
            }
        } catch (Exception ignored) { }
        final String pending=process.endsWith(":game")?pendingId(this):null;
        phase(pending,"DiagnosticApp.create pending_only");
        final Thread.UncaughtExceptionHandler previous=Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((thread,error)->{
            stage("UNCAUGHT JAVA " + thread.getName() + "\n" + Log.getStackTraceString(error));
            if(previous!=null) previous.uncaughtException(thread,error);
            else { phase(pending,"DiagnosticApp.uncaught kill_no_handler"); Process.killProcess(Process.myPid()); System.exit(10); }
        });
        stage("Application start; process="+process+" pid="+Process.myPid());
    }

    // Share Log is the only logcat reader when optional tracing is off.
    private static void appendWarnings(Context context, PrintWriter out, GameDiagnostics.Session session) {
        File snapshot = null;
        java.lang.Process child = null;
        android.os.Handler handler = new android.os.Handler(android.os.Looper.getMainLooper());
        Runnable stop = null;
        try {
            snapshot = File.createTempFile("warnings-", ".txt", context.getCacheDir());
            child = new ProcessBuilder("logcat", "-d", "-t", "500", "-b", "main", "-b", "system", "-b", "crash",
                    "--uid="+Process.myUid(), "--pid="+session.pid, "-v", "threadtime", "*:W")
                    .redirectErrorStream(true).start();
            stop = child::destroy;
            handler.postDelayed(stop, 1800);
            // Drain the pipe on the export thread. ProcessBuilder.redirectOutput
            // is unavailable on the oldest supported Android releases.
            try (InputStream input=child.getInputStream(); FileOutputStream saved=new FileOutputStream(snapshot)) {
                byte[] bytes=new byte[8192];
                int count;
                while ((count=input.read(bytes))>0) saved.write(bytes,0,count);
            }
            if (child.waitFor() == 0) {
                out.println("\n=== Recent session warnings and errors (on demand) ===");
                DiagnosticExcerpt.appendSession(out, snapshot, session.started, session.pid, true);
            } else out.println("Recent Android warnings unavailable.");
        } catch (Exception e) { out.println("Warning capture unavailable: "+e.getClass().getSimpleName()); }
        finally {
            if (stop != null) handler.removeCallbacks(stop);
            if (child != null) child.destroy();
            if (snapshot != null) snapshot.delete();
        }
    }

    static synchronized void stage(String text) {
        Log.i("EDuke32Diag",text);
        if(directory==null)return;
        File file=new File(directory,process.endsWith(":game")?"game-startup.txt":"launcher-startup.txt");
        try {
            if(file.length()>512*1024) {
                File old=new File(file.getPath()+".previous");
                if(old.exists())old.delete();file.renameTo(old);
            }
            try(FileOutputStream out=new FileOutputStream(file,true)) {
                out.write((System.currentTimeMillis()+" "+text+"\n").getBytes(StandardCharsets.UTF_8));
            }
        } catch(Exception ignored) { }
    }

    // Registration can fail before GameDiagnostics.begin. Include only structured
    // phase markers belonging to the latest pending request, even without a session.
    private static void appendAttempt(PrintWriter out, File file, String id) {
        if ("unknown".equals(id)) return;
        try (RandomAccessFile input=new RandomAccessFile(file,"r")) {
            input.seek(Math.max(0,input.length()-32768));
            if (input.getFilePointer()>0) input.readLine();
            String line;
            int remaining=32;
            while (remaining>0 && (line=input.readLine())!=null) {
                if (line.length()<=256 && line.matches("[0-9]+ bootMs=[0-9]+ pid=[0-9]+ attempt="
                        +id+" phase=[A-Za-z0-9_. =-]+")) {
                    out.println(line);
                    remaining--;
                }
            }
        } catch(IOException ignored) { out.println("Attempt markers unavailable"); }
    }

    static File export(Context context) throws IOException {
        File folder=new File(context.getFilesDir(),"shared-logs");
        if(!folder.isDirectory()&&!folder.mkdirs())throw new IOException("Cannot create export folder");
        File result=new File(folder,"eduke32-runtime.txt");
        try(PrintWriter out=new PrintWriter(new OutputStreamWriter(new FileOutputStream(result),StandardCharsets.UTF_8))) {
            out.println("EDuke32 extended diagnostics; local report, no automatic upload");
            try { out.println("App: "+context.getPackageManager().getPackageInfo(context.getPackageName(),0).versionName); }
            catch(Exception ignored) { }
            out.println("Device: "+Build.MANUFACTURER+" "+Build.MODEL+" / "+Build.DEVICE);
            out.println("Android: "+Build.VERSION.RELEASE+" SDK "+Build.VERSION.SDK_INT);
            out.println("ABIs: "+java.util.Arrays.toString(Build.SUPPORTED_ABIS));
            out.println("Fingerprint: "+Build.FINGERPRINT);
            try { out.println("Page size: "+android.system.Os.sysconf(android.system.OsConstants._SC_PAGESIZE)); }
            catch(Exception e) { out.println("Page size unavailable: "+e); }
            out.println("Native library dir: "+context.getApplicationInfo().nativeLibraryDir);
            String latest=attempt(pendingId(context));
            out.println("\n=== Latest launch attempt "+latest+" ===");
            for(String source:new String[]{"launcher-startup.txt","game-startup.txt"})
                appendAttempt(out,new File(directory,source),latest);
            GameDiagnostics.Session session=GameDiagnostics.append(context,out,latest);
            if (session!=null) appendWarnings(context,out,session);
            File[] diagnostics=new File(context.getFilesDir(),"diagnostics").listFiles();
            if(diagnostics!=null) {
                java.util.Arrays.sort(diagnostics,java.util.Comparator.comparing(File::getName));
                for(File file:diagnostics) if(file.isFile()) {
                    String name=file.getName();
                    boolean game=name.startsWith("game-startup");
                    boolean logcat=name.startsWith("android-logcat");
                    if(game || logcat) {
                        if(session==null) continue;
                        out.println("\n=== Session diagnostics: "+name+" ===");
                        DiagnosticExcerpt.appendSession(out,file,session.started,session.pid,logcat);
                    } else {
                        out.println("\n=== Launcher diagnostic history: "+name+" ===");
                        DiagnosticExcerpt.append(out,file,512*1024);
                    }
                }
            }
            out.println("\n=== Historical process exits ===");
            if(Build.VERSION.SDK_INT>=30) appendExitHistory(context,out);
            else out.println("Android < 11: ApplicationExitInfo unavailable; inspect Java/logcat sections.");
            if(out.checkError())throw new IOException("Report write failed");
        }
        return result;
    }

    @android.annotation.TargetApi(30)
    private static void appendExitHistory(Context context,PrintWriter out) {
        try {
            ActivityManager am=(ActivityManager)context.getSystemService(Context.ACTIVITY_SERVICE);
            List<ApplicationExitInfo> exits=am.getHistoricalProcessExitReasons(context.getPackageName(),0,32);
            ApplicationExitInfo crash=null;
            for(ApplicationExitInfo info:exits) {
                if(info.getReason()==ApplicationExitInfo.REASON_CRASH || info.getReason()==ApplicationExitInfo.REASON_CRASH_NATIVE) {
                    if(crash==null || info.getTimestamp()>crash.getTimestamp()) crash=info;
                }
            }
            if(crash!=null) {
                out.println("Most recent crash:");
                appendExit(out,crash);
            } else out.println("No crash found in the last 32 process exits.");
            out.println("Recent process exit history:");
            int count=0;
            for(ApplicationExitInfo info:exits) {
                if(info==crash) continue;
                if(count++>=6) break;
                appendExit(out,info);
            }
        } catch(Exception e) {out.println("Exit history unavailable: "+e);}
    }

    @android.annotation.TargetApi(30)
    private static void appendExit(PrintWriter out,ApplicationExitInfo info) {
        out.println("time="+DiagnosticExcerpt.timestamp(info.getTimestamp())+" process="+info.getProcessName()+" pid="+info.getPid()
                +" reason="+info.getReason()+" status="+info.getStatus()+" description="+info.getDescription()
                +" PSS="+info.getPss()+" RSS="+info.getRss());
        // Android 12+ may return a native tombstone protobuf.
        try(InputStream trace=info.getTraceInputStream()) {
            if(trace==null) {out.println("No trace supplied by Android.");return;}
            ByteArrayOutputStream bytes=new ByteArrayOutputStream();byte[] buffer=new byte[8192];int n;
            while(bytes.size()<256*1024 && (n=trace.read(buffer,0,Math.min(buffer.length,256*1024-bytes.size())))>0)bytes.write(buffer,0,n);
            out.println("TRACE_BASE64_BEGIN (up to 256 KiB; may be protobuf)");
            out.println(android.util.Base64.encodeToString(bytes.toByteArray(),android.util.Base64.NO_WRAP));
            out.println("TRACE_BASE64_END");
        } catch(Exception e) {out.println("Trace unavailable: "+e);}
    }
}
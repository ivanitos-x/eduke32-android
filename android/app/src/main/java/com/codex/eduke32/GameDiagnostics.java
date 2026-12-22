package com.codex.eduke32;

import android.content.Context;
import android.content.Intent;
import android.os.Process;
import java.io.File;
import java.io.IOException;
import java.io.PrintWriter;
import org.json.JSONArray;
import org.json.JSONObject;

/** Identity of the last game that actually entered GameActivity, not the launcher selection. */
final class GameDiagnostics {
    private static File record(Context c) { return new File(c.getFilesDir(), "last-game-diagnostics.json"); }

    static String logName(String preset) {
        if ("shadowwarrior".equals(preset)) return "voidsw.log";
        if ("nblood".equals(preset)) return "nblood.log";
        if ("redneck".equals(preset)) return "rednukem.log";
        if ("exhumed".equals(preset)) return "pcexhumed.log";
        if ("duke3d".equals(preset) || "bloodcm".equals(preset)) return "eduke32.log";
        return null;
    }

    static void begin(Context c, Intent intent) {
        try {
            String preset=intent.getStringExtra("game_preset");
            String name=logName(preset);
            String signature=intent.getStringExtra(GameSession.SIGNATURE);
            if (name==null || signature==null) return;
            String profile=new JSONArray(signature).getString(LaunchIdentity.PROFILE);
            File log=new File(profile,name);
            JSONObject data=new JSONObject().put("preset",preset)
                    .put("renderer",intent.getStringExtra("session_renderer"))
                    .put("request",intent.getStringExtra(GameSession.REQUEST))
                    .put("pid",Process.myPid()).put("started",System.currentTimeMillis())
                    .put("log",log.getAbsolutePath()).put("oldModified",log.lastModified())
                    .put("oldLength",log.length());
            write(c,data);
            if ("shadowwarrior".equals(preset) && org.libsdl.app.BuildConfig.DIAGNOSTICS) {
                File trace=File.createTempFile("voidsw-startup-", ".log", c.getCacheDir());
                StorageText.write(trace,"VoidSW session "+data.getString("request")+" pid="+Process.myPid()+"\n");
                data.put("startup",trace.getAbsolutePath());
                write(c,data);
                android.system.Os.setenv("VOIDSW_STARTUP_LOG",trace.getAbsolutePath(),true);
            }
        } catch (Exception e) { DiagnosticApp.stage("Cannot record diagnostic session: "+e.getClass().getSimpleName()); }
    }

    static void renderer(Context c, String renderer) {
        try {
            JSONObject data=read(c);
            if (data==null || data.getInt("pid")!=Process.myPid()) return;
            data.put("renderer",renderer);
            write(c,data);
        } catch (Exception e) { DiagnosticApp.stage("Cannot update diagnostic renderer"); }
    }

    private static JSONObject read(Context c) throws Exception {
        File file=record(c);
        return file.isFile() ? new JSONObject(StorageText.read(file)) : null;
    }

    private static void write(Context c, JSONObject data) throws IOException {
        File tmp=new File(c.getFilesDir(),"last-game-diagnostics.tmp");
        StorageText.write(tmp,data.toString());
        if (!tmp.renameTo(record(c))) throw new IOException("Cannot commit diagnostic identity");
    }

    static final class Session { final long started; final int pid; Session(long started,int pid) { this.started=started; this.pid=pid; } }
    static boolean matchesAttempt(String latest, String recorded) {
        return "unknown".equals(latest) || latest.equals(recorded);
    }

    static Session append(Context c, PrintWriter out, String latest) {
        out.println("\n=== Last started game session ===");
        try {
            JSONObject data=read(c);
            if (data==null) { out.println("No recorded game session."); return null; }
            if (!matchesAttempt(latest,data.optString("request"))) {
                out.println("Current launch did not register a matching game session. Previous logs omitted.");
                return null;
            }
            if (data.has("startup")) {
                out.println("VoidSW native startup checkpoints");
                File trace=new File(data.getString("startup"));
                if (trace.isFile()) DiagnosticExcerpt.append(out,trace,128*1024);
                else out.println("Startup trace unavailable.");
            }
            long started=data.getLong("started");
            out.println("preset="+data.getString("preset")+" renderer="+data.optString("renderer","unknown")
                    +" pid="+data.getInt("pid")+" request="+data.optString("request","unknown")
                    +" started="+DiagnosticExcerpt.timestamp(started));
            File log=new File(data.getString("log"));
            out.println("Native log: "+log.getName());
            if (!log.isFile()) out.println("Not created (engine may not have started).");
            else if (log.lastModified()==data.optLong("oldModified",-1) && log.length()==data.optLong("oldLength",-1))
                out.println("Previous log unchanged; omitted to avoid mixing sessions.");
            else DiagnosticExcerpt.append(out,log,512*1024);
            return new Session(started,data.getInt("pid"));
        } catch (Exception e) { out.println("Session identity unavailable: "+e); return null; }
    }
}
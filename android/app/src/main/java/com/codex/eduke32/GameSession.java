package com.codex.eduke32;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.*;
import android.os.Build;
import android.net.Uri;
import java.io.File;
import java.io.IOException;
import org.json.JSONObject;

// The launcher and SDL run in separate processes. Only the live Activity
// publishes its identity. A saved launcher preference is not a liveness check.
final class GameSession extends BroadcastReceiver {
    static final String SIGNATURE = "launch_signature";
    static final String REQUEST = "launch_request";
    private static File pending(Context c) { return new File(c.getFilesDir(),"last-launch.json"); }
    private static File retry(Context c) { return new File(c.getFilesDir(),"launch-retry.txt"); }
    static void recordRequest(Context c, Intent intent) throws IOException {
        File tmp=new File(c.getFilesDir(),"last-launch.tmp");
        StorageText.write(tmp,intent.getStringExtra(REQUEST)+"\n"+intent.getStringExtra(SIGNATURE));
        if (!tmp.renameTo(pending(c))) throw new IOException("Cannot commit launch request");
    }
    // Only after the coordinator proves both game processes and launch prep are quiescent.
    static boolean recoverClosedSession(Context c,String request){
        try {
            if(pid(c)!=0||SessionLeaseClient.localLaunching())return false;
            String[] record=StorageText.read(pending(c)).split("\\n",2);
            if(record.length!=2||!request.equals(record[0]))return false;
            org.json.JSONArray wire=new org.json.JSONArray(record[1]);
            String game=wire.getString(0),custom=wire.getString(LaunchIdentity.CUSTOM);
            if(!game.equals(GamePreset.fromId(game).id))return false;
            int split=custom.lastIndexOf('|');
            if(split<0)return false;
            Uri tree=Uri.parse(custom.substring(split+1));
            if(!"content".equals(tree.getScheme()))return false;
            return SaveFolderSync.recoverClosed(c,GamePreset.fromId(game),tree,new File(wire.getString(LaunchIdentity.PROFILE)));
        }catch(Exception error){DiagnosticApp.stage("Closed game recovery could not verify its profile");return false;}
    }
    static boolean expected(Context c, Intent i) {
        try {
            String id=i.getStringExtra(REQUEST), signature=i.getStringExtra(SIGNATURE);
            if (id==null || signature==null || !(id+"\n"+signature).equals(StorageText.read(pending(c)))) return false;
            org.json.JSONArray plan=new org.json.JSONArray(signature);
            String game=plan.getString(0);
            if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
                String tree=i.getStringExtra("saf_tree"),profile=i.getStringExtra("saf_profile");
                if(tree==null||profile==null||!plan.getString(LaunchIdentity.CUSTOM).endsWith("|"+tree)
                        ||!profile.equals(plan.getString(LaunchIdentity.PROFILE)))return false;
            }
            String folder=i.getStringExtra("session_folder");
            if (folder==null || !game.equals(i.getStringExtra("game_preset"))
                    || !game.equals(GamePreset.fromId(game).id)) return false;
            if (game.equals(GamePreset.NBLOOD.id) && (!folder.equals(i.getStringExtra("nblood_data_dir"))
                    || !plan.getString(LaunchIdentity.PROFILE).equals(i.getStringExtra("nblood_profile_dir")))) return false;
            if (game.equals(GamePreset.SHADOWWARRIOR.id)
                    && !plan.getString(LaunchIdentity.PROFILE).equals(i.getStringExtra("shadowwarrior_profile_dir"))) return false;
            Object[] wire=new Object[plan.length()];
            for(int n=0;n<wire.length;n++) wire[n]=plan.get(n);
            return LaunchIdentity.matches(wire,game,folder,i.getBooleanExtra("emergency_start",false),
                    i.getBooleanExtra("session_debug",false),i.getStringArrayExtra("game_arguments"));
        } catch (Exception e) { return false; }
    }
    // Only the launcher holding this exact, freshly dispatched plan may retry.
    // A restored task cannot choose a game, replay its old arguments or retry
    // an invalid current intent. Fatal native-load failures never reach here.
    static void acknowledgeExpiredTask(Context c, Intent old) {
        try {
            File current = pending(c);
            long age = System.currentTimeMillis() - current.lastModified();
            if (age < 0 || age > 10000) return;
            String id = StorageText.read(current).split("\n", 2)[0];
            if (!id.isEmpty() && !id.equals(old.getStringExtra(REQUEST))) StorageText.write(retry(c),id);
        } catch (IOException e) { DiagnosticApp.stage("Stale SDL request unavailable"); }
    }
    private static File attempted(Context c) { return new File(c.getFilesDir(),"launch-retry-attempt.txt"); }
    static boolean consumeRetry(Context c,String id) {
        try {
            File file=retry(c);
            if (!file.isFile() || !id.equals(StorageText.read(file))) return false;
            if (!file.delete()) return false;
            File attempt=attempted(c);
            if (attempt.isFile() && id.equals(StorageText.read(attempt))) {
                DiagnosticApp.stage("SDL launch retry limit reached");
                return false;
            }
            StorageText.write(attempt,id);
            return true;
        } catch (IOException e) { return false; }
    }
    static void retryAfterExit(Activity a,Intent i) {
        try {
            if (!expected(a,i)) return;
            StorageText.write(retry(a),i.getStringExtra(REQUEST));
            DiagnosticApp.phase(i.getStringExtra(REQUEST),"GameSession.retryAfterExit task_handoff");
            a.finishAndRemoveTask();
        } catch (IOException e) { DiagnosticApp.stage("Cannot record launch retry"); }
    }
    private final Activity owner;
    private final String token = java.util.UUID.randomUUID().toString();
    private static File record(Context c) { return new File(c.getFilesDir(), "game-session.json"); }
    private static String stop(Context c) { return c.getPackageName()+".END_GAME"; }

    private static String video(Context c) { return c.getPackageName()+".CHANGE_RENDERER"; }
    GameSession(Activity a) {
        owner = a;
        IntentFilter filter = new IntentFilter(stop(a));
        filter.addAction(video(a));
        if (Build.VERSION.SDK_INT >= 33) a.registerReceiver(this, filter, Context.RECEIVER_NOT_EXPORTED);
        else a.registerReceiver(this, filter);
        publish(a.getIntent().getStringExtra("session_renderer"));
    }
    void publish(String renderer) {
        Activity a = owner;
        try {
            JSONObject data = new JSONObject().put("pid", android.os.Process.myPid())
                    .put("task", a.getTaskId()).put("token", token)
                    .put("preset", a.getIntent().getStringExtra("game_preset"))
                    .put("renderer", renderer)
                    .put("signature", a.getIntent().getStringExtra(SIGNATURE));
            File tmp = new File(a.getFilesDir(), "game-session.tmp");
            StorageText.write(tmp,data.toString());
            if (!tmp.renameTo(record(a))) throw new IOException("Cannot commit session");
            DiagnosticApp.phase(a.getIntent().getStringExtra(REQUEST),"GameSession.published");
        } catch (Exception e) { DiagnosticApp.stage("Session registration failed: "+e.getClass().getSimpleName()); }
    }
    @Override public void onReceive(Context context, Intent intent) {
        if (video(owner).equals(intent.getAction()) && token.equals(intent.getStringExtra("token"))
                && !owner.isFinishing() && !owner.isDestroyed()) {
            String id = intent.getStringExtra("renderer");
            for (RendererMode mode : RendererMode.values())
                if (mode.id.equals(id)) ((GameActivity)owner).requestLiveRenderer(mode);
            return;
        }
        if (stop(owner).equals(intent.getAction()) && token.equals(intent.getStringExtra("token"))
                && !owner.isFinishing()) {
            DiagnosticApp.stage("Confirmed game switch; stopping SDL pid="+android.os.Process.myPid());
            DiagnosticApp.phase(owner.getIntent().getStringExtra(REQUEST),"GameSession.onReceive confirmed_stop");
            owner.finishAndRemoveTask();
        }
    }
    void detach() {
        owner.unregisterReceiver(this);
        Live live=read(owner,android.os.Process.myPid());
        if (live!=null && token.equals(live.token)) record(owner).delete();
    }

    static int pid(Context c) {
        ActivityManager am = (ActivityManager)c.getSystemService(Context.ACTIVITY_SERVICE);
        java.util.List<ActivityManager.RunningAppProcessInfo> list = am.getRunningAppProcesses();
        if (list == null) return -1;
        for (ActivityManager.RunningAppProcessInfo p : list)
            if (p.uid == android.os.Process.myUid() && (c.getPackageName()+":game").equals(p.processName)) return p.pid;
        return 0;
    }

    static final class Live {
        final int pid, task;
        final String token, signature, preset, renderer;
        Live(JSONObject o) throws org.json.JSONException {
            pid=o.getInt("pid"); task=o.getInt("task"); token=o.getString("token");
            renderer=o.optString("renderer","");
            signature=o.getString("signature"); preset=o.getString("preset");
        }
        boolean current(Context c) {
            Live now=read(c,GameSession.pid(c));
            return now!=null && token.equals(now.token);
        }
        void requestRenderer(Context c, RendererMode mode) {
            if (!current(c)) return;
            c.sendBroadcast(new Intent(video(c)).setPackage(c.getPackageName())
                    .putExtra("token",token).putExtra("renderer",mode.id)
                    .addFlags(Intent.FLAG_RECEIVER_FOREGROUND));
        }
        void requestStop(Context c) {
            c.sendBroadcast(new Intent(stop(c)).setPackage(c.getPackageName()).putExtra("token",token)
                    .addFlags(Intent.FLAG_RECEIVER_FOREGROUND));
        }
        boolean bringBack(Activity a) {
            if (!current(a)) return false;
            ActivityManager am=(ActivityManager)a.getSystemService(Context.ACTIVITY_SERVICE);
            try {
                for (ActivityManager.AppTask t:am.getAppTasks()) {
                    ActivityManager.RecentTaskInfo info=t.getTaskInfo();
                    int id=Build.VERSION.SDK_INT>=29 ? info.taskId : info.id;
                    if (id==task && id!=a.getTaskId() && current(a)) { t.moveToFront(); return true; }
                }
                if (task>=0 && task!=a.getTaskId() && current(a)) {
                    am.moveTaskToFront(task,0);
                    return true;
                }
            } catch (RuntimeException ignored) { DiagnosticApp.stage("Session task no longer available"); }
            return false;
        }
    }
    static Live read(Context c,int pid) {
        if (pid<=0) return null;
        try {
            Live live=new Live(new JSONObject(StorageText.read(record(c))));
            return live.pid==pid && !live.token.isEmpty() ? live : null;
        } catch (Exception ignored) { return null; }
    }
}

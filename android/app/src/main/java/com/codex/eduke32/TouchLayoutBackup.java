package com.codex.eduke32;

import android.app.Activity;
import android.content.SharedPreferences;
import android.os.Environment;
import android.util.AtomicFile;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;

/** Touch layout is separate from launcher presets and is retained on uninstall. */
final class TouchLayoutBackup {
    private static final String READY = "layout_backup_initialized";
    private static final int MAX_BYTES = 128 * 1024;
    private final Activity activity;
    private final SharedPreferences prefs;
    private final AtomicFile file;
    TouchLayoutBackup(Activity activity) {
        this.activity = activity;
        prefs = activity.getSharedPreferences("touch_controls", Activity.MODE_MULTI_PROCESS);
        String directory = activity.getPackageName().equals("com.codex.eduke32") ? "Presets" : "Presets-debug";
        File documents = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS);
        file = new AtomicFile(new File(new File(new File(documents, "EDuke32"), directory), "touch-layout.json"));
    }
    private boolean scoped(){return org.libsdl.app.BuildConfig.SAF_EXPERIMENT;}
    private boolean accessible(){return scoped()?ScopedLauncherBackup.enabled(activity):DirectGameStorage.hasAccess(activity);}
    boolean exists() {
        if(scoped()) {
            if(ScopedLauncherBackup.selected(activity)==null)return false;
            try{return ScopedLauncherBackup.latest(activity,"layout")!=null;}catch(Exception error){return true;}
        }
        File base = file.getBaseFile();
        return base.isFile() || new File(base.getPath() + ".bak").isFile();
    }
    boolean initialized() { return prefs.getBoolean(READY, false); }
    private static float finite(double value, float lo, float hi) throws IOException {
        if (!Double.isFinite(value) || value < lo || value > hi) throw new IOException("Invalid button coordinate or size");
        return (float)value;
    }
    void save() throws Exception {
        if (!accessible()) throw new IOException("Storage access is required");
        JSONObject positions = new JSONObject();
        for (int i=0; i<ControlLayoutView.PREF_IDS.length; i++) {
            if (i == GameActivity.LEGACY_SATCHEL_SLOT) continue;
            String id = ControlLayoutView.PREF_IDS[i];
            positions.put(id, new JSONObject()
                .put("x", prefs.getFloat("x_"+id, ControlLayoutView.defaultX(i)))
                .put("y", prefs.getFloat("y_"+id, ControlLayoutView.defaultY(i)))
                .put("size", prefs.getFloat("size_"+id, ControlLayoutView.defaultSize(id))));
        }
        JSONArray custom = new JSONArray();
        for (CustomTouchButtons.Button button : CustomTouchButtons.load(activity)) {
            custom.put(new JSONObject().put("action", button.action).put("binding", button.binding)
                .put("x", button.x).put("y", button.y).put("size", button.size));
        }
        byte[] bytes = new JSONObject().put("schema",1).put("positions",positions)
            .put("custom",custom).toString(2).getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES) throw new IOException("Touch layout too large");
        if(scoped()){
            ScopedLauncherBackup.store(activity,"layout",bytes);
            if (!prefs.edit().putBoolean(READY,true).commit())throw new IOException("Cannot record layout backup");
            return;
        }
        File parent = file.getBaseFile().getParentFile();
        if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Cannot create layout folder");
        FileOutputStream out=null;
        try {
            out=file.startWrite(); out.write(bytes); file.finishWrite(out);
        } catch (IOException error) {
            if (out!=null) file.failWrite(out);
            throw error;
        }
        if (!prefs.edit().putBoolean(READY,true).commit()) throw new IOException("Cannot record layout backup");
    }
    void migrate() throws Exception {
        if(!accessible()) return;
        if(scoped() && GameSession.pid(activity)!=0)return;
        if(scoped() && !initialized()) {
            byte[] data=ScopedLauncherBackup.latest(activity,"layout");
            if(data!=null) {
                restoreBytes(data,true);
            }
        }
        if (scoped() || !exists()) save();
    }
    void changed() throws Exception {
        if (!accessible() || (!initialized() && exists())) return;
        save();
    }
    void restore() throws Exception {
        if (scoped()?ScopedLauncherBackup.selected(activity)==null:!DirectGameStorage.hasAccess(activity)) throw new IOException("Storage access is required");
        byte[] bytes;
        if(scoped()){
            bytes=ScopedLauncherBackup.latest(activity,"layout");
            if(bytes==null)throw new IOException("No saved touch layout");
            if(bytes.length>MAX_BYTES)throw new IOException("Touch layout too large");
        } else try (java.io.InputStream in=file.openRead(); java.io.ByteArrayOutputStream out=new java.io.ByteArrayOutputStream()) {
            byte[] buffer=new byte[4096];
            for (int n; (n=in.read(buffer))!=-1;) {
                if (out.size()+n>MAX_BYTES) throw new IOException("Touch layout too large");
                out.write(buffer,0,n);
            }
            bytes=out.toByteArray();
        }
        restoreBytes(bytes,scoped());
    }
    private void restoreBytes(byte[] bytes,boolean missingOnly) throws Exception {
        if(bytes.length>MAX_BYTES)throw new IOException("Touch layout too large");
        JSONObject root=new JSONObject(new String(bytes,StandardCharsets.UTF_8));
        if (root.getInt("schema")!=1) throw new IOException("Unsupported touch layout version");
        JSONObject positions=root.getJSONObject("positions");
        JSONArray custom=root.getJSONArray("custom");
        if (custom.length()>CustomTouchButtons.LIMIT) throw new IOException("Too many custom buttons");
        SharedPreferences.Editor editor=prefs.edit();
        for (int i=0;i<ControlLayoutView.PREF_IDS.length;i++) {
            if (i==GameActivity.LEGACY_SATCHEL_SLOT) continue;
            String id=ControlLayoutView.PREF_IDS[i];
            JSONObject p=positions.getJSONObject(id);
            float x=finite(p.getDouble("x"),0,1), y=finite(p.getDouble("y"),0,1);
            float size=finite(p.getDouble("size"),.65f,1.5f);
            if(!missingOnly||!prefs.contains("x_"+id))editor.putFloat("x_"+id,x);
            if(!missingOnly||!prefs.contains("y_"+id))editor.putFloat("y_"+id,y);
            if(!missingOnly||!prefs.contains("size_"+id))editor.putFloat("size_"+id,size);
        }
        ArrayList<CustomTouchButtons.Button> buttons=new ArrayList<>();
        for (int i=0;i<custom.length();i++) {
            JSONObject p=custom.getJSONObject(i);
            int action=p.getInt("action");
            String binding=p.optString("binding","");
            if ((action<0 || action>=CustomTouchButtons.LABELS.length) && binding.isEmpty())
                throw new IOException("Invalid custom button");
            if (binding.length()>128) throw new IOException("Invalid button binding");
            CustomTouchButtons.Button b=new CustomTouchButtons.Button(action);
            b.binding=binding.isEmpty()?null:binding;
            b.x=finite(p.getDouble("x"),0,1); b.y=finite(p.getDouble("y"),0,1);
            b.size=finite(p.getDouble("size"),.65f,1.5f); buttons.add(b);
        }
        if ((!missingOnly||!CustomTouchButtons.hasSavedLayout(activity)) && !CustomTouchButtons.save(activity,buttons))
            throw new IOException("Cannot restore custom buttons");
        if (!editor.putBoolean(READY,true).commit()) throw new IOException("Cannot restore touch layout");
    }
}

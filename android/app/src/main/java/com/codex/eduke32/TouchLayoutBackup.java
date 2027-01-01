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
    private static final class LayoutData {
        final float[][] positions=new float[ControlLayoutView.PREF_IDS.length][3];
        final ArrayList<CustomTouchButtons.Button> custom=new ArrayList<>();
    }
    private byte[] capture() throws Exception {
        LayoutData data=new LayoutData();
        for(int i=0;i<ControlLayoutView.PREF_IDS.length;i++){
            if(i==GameActivity.LEGACY_SATCHEL_SLOT)continue;
            String id=ControlLayoutView.PREF_IDS[i];
            data.positions[i][0]=prefs.getFloat("x_"+id,ControlLayoutView.defaultX(i));
            data.positions[i][1]=prefs.getFloat("y_"+id,ControlLayoutView.defaultY(i));
            data.positions[i][2]=prefs.getFloat("size_"+id,ControlLayoutView.defaultSize(id));
        }
        data.custom.addAll(CustomTouchButtons.load(activity));
        return encode(data);
    }
    private static byte[] encode(LayoutData data)throws Exception {
        JSONObject positions=new JSONObject();
        for(int i=0;i<ControlLayoutView.PREF_IDS.length;i++){
            if(i==GameActivity.LEGACY_SATCHEL_SLOT)continue;
            float[] p=data.positions[i];
            positions.put(ControlLayoutView.PREF_IDS[i],new JSONObject().put("x",p[0]).put("y",p[1]).put("size",p[2]));
        }
        JSONArray custom=new JSONArray();
        for(CustomTouchButtons.Button b:data.custom){
            custom.put(new JSONObject().put("action",b.action).put("binding",b.binding)
                    .put("x",b.x).put("y",b.y).put("size",b.size));
        }
        byte[] bytes=new JSONObject().put("schema",1).put("positions",positions)
                .put("custom",custom).toString(2).getBytes(StandardCharsets.UTF_8);
        if(bytes.length>MAX_BYTES)throw new IOException("Touch layout too large");
        return bytes;
    }
    private boolean virgin() {
        if(initialized()||CustomTouchButtons.hasSavedLayout(activity))return false;
        for(String id:ControlLayoutView.PREF_IDS)
            if(prefs.contains("x_"+id)||prefs.contains("y_"+id)||prefs.contains("size_"+id))return false;
        return true;
    }
    ScopedLauncherBackup.MigrationSnapshot migrationSnapshot(){
        return new ScopedLauncherBackup.MigrationSnapshot(){
            @Override public byte[] capture()throws Exception{return TouchLayoutBackup.this.capture();}
            @Override public boolean virgin(){return TouchLayoutBackup.this.virgin();}
            @Override public byte[] normalized(byte[] bytes)throws Exception{return encode(decode(bytes));}
            @Override public void apply(byte[] bytes)throws Exception{restoreBytes(bytes,false);}
        };
    }
    private boolean syncScoped()throws Exception {
        if(!accessible()||GameSession.pid(activity)!=0)return false;
        boolean changed=ScopedLauncherBackup.syncShared(activity,"layout",migrationSnapshot());
        if(!prefs.edit().putBoolean(READY,true).commit())throw new IOException("Cannot record layout backup");
        return changed;
    }
    void save() throws Exception {
        if (!accessible()) throw new IOException("Storage access is required");
        if(scoped()){syncScoped();return;}
        byte[] bytes=capture();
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
    boolean migrate() throws Exception {
        if(!accessible())return false;
        if(scoped())return syncScoped();
        if(!exists())save();
        return false;
    }
    void changed() throws Exception {
        if(!accessible())return;
        // In-game edits are durable locally and published after the game exits.
        if(scoped()){syncScoped();return;}
        if(!initialized()&&exists())return;
        save();
    }
    void restore() throws Exception {
        if (scoped()?ScopedLauncherBackup.selected(activity)==null:!DirectGameStorage.hasAccess(activity)) throw new IOException("Storage access is required");
        byte[] bytes;
        if(scoped()){
            if(!accessible())throw new IOException("Enable backup access first");
            syncScoped();
            return;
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
    private static LayoutData decode(byte[] bytes)throws Exception {
        if(bytes==null||bytes.length>MAX_BYTES)throw new IOException("Touch layout too large");
        JSONObject root=new JSONObject(new String(bytes,StandardCharsets.UTF_8));
        if(root.getInt("schema")!=1)throw new IOException("Unsupported touch layout version");
        JSONObject positions=root.getJSONObject("positions");
        JSONArray custom=root.getJSONArray("custom");
        if(custom.length()>CustomTouchButtons.LIMIT)throw new IOException("Too many custom buttons");
        LayoutData result=new LayoutData();
        for(int i=0;i<ControlLayoutView.PREF_IDS.length;i++){
            if(i==GameActivity.LEGACY_SATCHEL_SLOT)continue;
            JSONObject p=positions.getJSONObject(ControlLayoutView.PREF_IDS[i]);
            result.positions[i][0]=finite(p.getDouble("x"),0,1);
            result.positions[i][1]=finite(p.getDouble("y"),0,1);
            result.positions[i][2]=finite(p.getDouble("size"),.65f,1.5f);
        }
        for(int i=0;i<custom.length();i++){
            JSONObject p=custom.getJSONObject(i);
            int action=p.getInt("action");
            String binding=p.optString("binding","");
            if((action<0||action>=CustomTouchButtons.LABELS.length)&&binding.isEmpty())
                throw new IOException("Invalid custom button");
            if(binding.length()>128)throw new IOException("Invalid button binding");
            // CustomTouchButtons.load normalizes invalid numeric aliases if
            // a valid named binding is present. Produce that exact local form.
            if(action<0||action>=CustomTouchButtons.LABELS.length)action=0;
            CustomTouchButtons.Button b=new CustomTouchButtons.Button(action);
            b.binding=binding.isEmpty()?null:binding;
            b.x=finite(p.getDouble("x"),0,1);b.y=finite(p.getDouble("y"),0,1);
            b.size=finite(p.getDouble("size"),.65f,1.5f);result.custom.add(b);
        }
        return result;
    }
    private void restoreBytes(byte[] bytes,boolean missingOnly)throws Exception {
        LayoutData data=decode(bytes); // validate the complete layout before any mutation
        SharedPreferences.Editor editor=prefs.edit();
        for(int i=0;i<ControlLayoutView.PREF_IDS.length;i++){
            if(i==GameActivity.LEGACY_SATCHEL_SLOT)continue;
            String id=ControlLayoutView.PREF_IDS[i];
            float[] p=data.positions[i];
            if(!missingOnly||!prefs.contains("x_"+id))editor.putFloat("x_"+id,p[0]);
            if(!missingOnly||!prefs.contains("y_"+id))editor.putFloat("y_"+id,p[1]);
            if(!missingOnly||!prefs.contains("size_"+id))editor.putFloat("size_"+id,p[2]);
        }
        if((!missingOnly||!CustomTouchButtons.hasSavedLayout(activity))&&!CustomTouchButtons.save(activity,data.custom))
            throw new IOException("Cannot restore custom buttons");
        if(!editor.putBoolean(READY,true).commit())throw new IOException("Cannot restore touch layout");
    }
}

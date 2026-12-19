package com.codex.eduke32;

import android.app.Activity;
import android.content.SharedPreferences;
import android.os.Environment;
import android.util.AtomicFile;
import org.json.JSONObject;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.Iterator;

/** User-owned, versioned metadata backup; never contains game resources. */
final class PresetBackup {
    private static final String READY = "preset_backup_initialized";
    private static final int MAX_BYTES = 2 * 1024 * 1024;
    private final Activity activity;
    private final SharedPreferences settings;
    private final AtomicFile file;
    private final File seed;
    private boolean checked;
    private byte[] known;

    PresetBackup(Activity activity) {
        this.activity = activity;
        settings = activity.getSharedPreferences("launcher_settings", Activity.MODE_PRIVATE);
        File documents = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS);
        String packageName = activity.getPackageName();
        boolean standardDebug = packageName.equals("com.codex.eduke32.debug");
        seed=standardDebug ? new File(documents,"EDuke32/Presets/presets.json") : null;
        String directory = packageName.equals("com.codex.eduke32") ? "Presets"
                : standardDebug ? "Presets-debug" : "Presets-"+packageName;
        file = new AtomicFile(new File(new File(new File(documents, "EDuke32"), directory), "presets.json"));
    }

    File recoveryDirectory(){ return file.getBaseFile().getParentFile(); }

    boolean accessible() { return DirectGameStorage.hasAccess(activity); }
    boolean exists() {
        File base = file.getBaseFile();
        return base.isFile() || new File(base.getPath() + ".bak").isFile();
    }
    boolean initialized() { return settings.getBoolean(READY, false); }
    boolean hasLocalData() {
        if (!settings.getString("custom_presets", "{}").equals("{}") || initialized()
                || !"duke3d".equals(settings.getString("game_preset","duke3d"))) return true;
        for(String key:settings.getAll().keySet())if(key.startsWith("args:"))return true;
        for(GamePreset game:GamePreset.values())
            if(legacy(game).isFile() || settings.contains(game.id+"_builtin_folder")
                    || settings.contains(game.id+"_batch") || settings.contains(game.rendererKey+"_mode")
                    || settings.contains(game.rendererKey))return true;
        for (GamePreset game : GamePreset.values())
            if (DirectGameStorage.marker(activity, game).isFile()) return true;
        return false;
    }
    private File legacy(GamePreset game){
        return new File(activity.getFilesDir(),".config/eduke32/"+game.directoryMarker);
    }
    private static boolean validGame(String id) { return GamePreset.fromId(id).id.equals(id); }
    private static boolean validBatch(String name) {
        return !name.contains("/") && !name.contains("\\") && !name.equals(".") && !name.equals("..");
    }
    private static void validateFolder(String value) throws IOException {
        if (!value.isEmpty() && (!new File(value).isAbsolute() || value.indexOf('\0') >= 0))
            throw new IOException("Invalid saved folder");
    }
    private static void validateCustom(JSONObject custom) throws Exception {
        for (Iterator<String> ids = custom.keys(); ids.hasNext();) {
            String id = ids.next();
            JSONObject entry = custom.getJSONObject(id);
            if (id.isEmpty() || !validGame(entry.getString("game")) || entry.getString("name").trim().isEmpty()
                    || entry.getString("folder").isEmpty() || !validBatch(entry.optString("batch")))
                throw new IOException("Invalid custom preset");
            validateFolder(entry.getString("folder"));
        }
    }
    private JSONObject snapshot() throws Exception {
        JSONObject root = new JSONObject();
        JSONObject custom = new JSONObject(settings.getString("custom_presets", "{}"));
        validateCustom(custom);
        root.put("schema", 1).put("custom", custom)
            .put("selected", settings.getString("game_preset", "duke3d"))
            .put("active", settings.getString("active_custom_preset", ""));
        JSONObject games = new JSONObject();
        for (GamePreset game : GamePreset.values()) {
            File selected = DirectGameStorage.selected(activity, game);
            String path = selected == null ? "" : selected.getAbsolutePath();
            if(selected==null && !settings.contains(game.id+"_builtin_folder") && legacy(game).isFile()){
                path=StorageText.read(legacy(game)).trim();
                validateFolder(path);
            }
            JSONObject entry = new JSONObject();
            entry.put("folder", path)
                .put("builtinFolder", settings.getString(game.id + "_builtin_folder", path))
                .put("batch", settings.getString(game.id + "_batch", ""))
                .put("builtinBatch", settings.getString(game.id + "_builtin_batch", ""))
                .put("renderer", settings.getString(game.rendererKey + "_mode",
                    settings.getBoolean(game.rendererKey, false) ? "polymer" : "classic"));
            if(!path.isEmpty() || !entry.getString("builtinFolder").isEmpty()
                    || !entry.getString("batch").isEmpty() || !entry.getString("builtinBatch").isEmpty()
                    || settings.contains(game.rendererKey+"_mode") || settings.contains(game.rendererKey))
                games.put(game.id, entry);
        }
        JSONObject arguments=new JSONObject();
        for(String key:settings.getAll().keySet())
            if(key.startsWith("args:"))arguments.put(key,settings.getString(key,""));
        return root.put("arguments",arguments).put("games", games);
    }
    private void save() throws Exception {
        if (!accessible()) throw new IOException("Storage access is required");
        byte[] bytes = snapshot().toString(2).getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES) throw new IOException("Preset backup is too large");
        if(java.util.Arrays.equals(bytes,known))return;
        if(!java.util.Arrays.equals(load(file.getBaseFile()),known))
            throw new IOException("Preset file changed before save");
        File parent = file.getBaseFile().getParentFile();
        if (!parent.isDirectory() && !parent.mkdirs()) throw new IOException("Cannot create preset backup folder");
        FileOutputStream out = null;
        try {
            out = file.startWrite();
            out.write(bytes);
            file.finishWrite(out);
        } catch (IOException error) {
            if (out != null) file.failWrite(out);
            throw error;
        }
        known=bytes;
        if (!settings.edit().putBoolean(READY, true).commit()) throw new IOException("Cannot store backup state");
    }
    // Only ENOENT means absent. Never use AtomicFile.openRead on the release
    // seed because that API can rename or delete its recovery files.
    private static boolean present(File path)throws IOException{
        try{
            android.system.StructStat st=android.system.Os.lstat(path.getAbsolutePath());
            if(!android.system.OsConstants.S_ISREG(st.st_mode))throw new IOException("Invalid preset file");
            return true;
        }catch(android.system.ErrnoException e){
            if(e.errno==android.system.OsConstants.ENOENT)return false;
            throw new IOException("Cannot inspect preset file",e);
        }
    }
    private static byte[] load(File base)throws IOException{
        File recovery=new File(base.getPath()+".bak");
        File source=present(recovery)?recovery:base;
        if(!present(source)){
            if(present(new File(base.getPath()+".new")))throw new IOException("Incomplete preset backup");
            return null;
        }
        byte[] bytes;
        try(java.io.InputStream in=new java.io.FileInputStream(source);
            java.io.ByteArrayOutputStream out=new java.io.ByteArrayOutputStream()){
            byte[] buffer = new byte[4096];
            for (int n; (n = in.read(buffer)) != -1;) {
                if (out.size() + n > MAX_BYTES) throw new IOException("Preset backup is too large");
                out.write(buffer, 0, n);
            }
            bytes = out.toByteArray();
        }
        return bytes;
    }

    void autoSave() throws Exception {
        if(!accessible())return;
        byte[] current=load(file.getBaseFile());
        if(!checked || (known==null && current!=null)){
            boolean local=hasLocalData();
            if(current!=null){
                restore(current,!local);
                if(local && !initialized())throw new IOException("Local presets and backup both exist, keeping both unchanged");
                known=current;
            }else if(!local && seed!=null){
                byte[] release=load(seed);
                if(release!=null)restore(release,true);
            }
            checked=true;
        }else if(!java.util.Arrays.equals(known,current)){
            if(current!=null)throw new IOException("Preset file changed outside the launcher");
            known=null;
        }
        if(known!=null || hasLocalData())save();
    }

    private void restore(byte[] bytes,boolean apply) throws Exception {
        JSONObject root = new JSONObject(new String(bytes, StandardCharsets.UTF_8));
        if (root.getInt("schema") != 1) throw new IOException("Unsupported preset backup version");
        JSONObject custom = root.getJSONObject("custom");
        validateCustom(custom);
        JSONObject games = root.getJSONObject("games");
        String selected = root.getString("selected");
        String active = root.optString("active");
        if (!validGame(selected)) throw new IOException("Invalid selected game");
        if (!active.isEmpty()) {
            JSONObject entry = custom.optJSONObject(active);
            if (entry == null || !selected.equals(entry.getString("game"))) active = "";
        }
        // Parse and validate the entire backup before touching local state.
        for (GamePreset game : GamePreset.values()) {
            if(!games.has(game.id))continue;
            JSONObject entry = games.getJSONObject(game.id);
            validateFolder(entry.getString("folder"));
            validateFolder(entry.getString("builtinFolder"));
            if (!validBatch(entry.getString("batch")) || !validBatch(entry.getString("builtinBatch")))
                throw new IOException("Invalid saved script");
            String renderer = entry.getString("renderer");
            if (!RendererMode.fromId(renderer).id.equals(renderer)) throw new IOException("Invalid renderer");
        }
        JSONObject arguments=root.has("arguments")?root.getJSONObject("arguments"):new JSONObject();
        for(Iterator<String> keys=arguments.keys();keys.hasNext();){
            String key=keys.next();
            if(!key.startsWith("args:") || !(arguments.get(key) instanceof String)
                    || arguments.getString(key).length()>65536)throw new IOException("Invalid launch arguments");
        }
        if(!apply)return;
        SharedPreferences.Editor editor = settings.edit().putString("custom_presets", custom.toString())
            .putString("game_preset", selected).putString("active_custom_preset", active);
        for (GamePreset game : GamePreset.values()) {
            if(!games.has(game.id))continue;
            JSONObject entry = games.getJSONObject(game.id);
            String path = entry.getString("folder");
            if (!path.isEmpty()) {
                // Preserve the path even if media was removed; launcher checks data before starting games.
                DirectGameStorage.bind(activity, game, new File(path));
            } else {
                File marker = DirectGameStorage.marker(activity, game);
                if (marker.exists() && !marker.delete()) throw new IOException("Cannot reset preset marker");
            }
            editor.putString(game.id + "_builtin_folder", entry.getString("builtinFolder"))
                .putString(game.id + "_batch", entry.getString("batch"))
                .putString(game.id + "_builtin_batch", entry.getString("builtinBatch"))
                .putString(game.rendererKey + "_mode", entry.getString("renderer"));
        }
        for(Iterator<String> keys=arguments.keys();keys.hasNext();){
            String key=keys.next();
            editor.putString(key,arguments.getString(key));
        }
        if (!editor.putBoolean(READY, true).commit()) throw new IOException("Cannot restore preset settings");
    }
}

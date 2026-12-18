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

    PresetBackup(Activity activity) {
        this.activity = activity;
        settings = activity.getSharedPreferences("launcher_settings", Activity.MODE_PRIVATE);
        File documents = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOCUMENTS);
        String directory = activity.getPackageName().equals("com.codex.eduke32") ? "Presets" : "Presets-debug";
        file = new AtomicFile(new File(new File(new File(documents, "EDuke32"), directory), "presets.json"));
    }

    boolean accessible() { return DirectGameStorage.hasAccess(activity); }
    boolean exists() {
        File base = file.getBaseFile();
        return base.isFile() || new File(base.getPath() + ".bak").isFile();
    }
    boolean initialized() { return settings.getBoolean(READY, false); }
    boolean hasLocalData() {
        if (!settings.getString("custom_presets", "{}").equals("{}")) return true;
        for (GamePreset game : GamePreset.values())
            if (DirectGameStorage.marker(activity, game).isFile()) return true;
        return false;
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
            JSONObject entry = new JSONObject();
            entry.put("folder", path)
                .put("builtinFolder", settings.getString(game.id + "_builtin_folder", path))
                .put("batch", settings.getString(game.id + "_batch", ""))
                .put("builtinBatch", settings.getString(game.id + "_builtin_batch", ""))
                .put("renderer", settings.getString(game.rendererKey + "_mode",
                    settings.getBoolean(game.rendererKey, false) ? "polymer" : "classic"));
            games.put(game.id, entry);
        }
        return root.put("games", games);
    }
    void save() throws Exception {
        if (!accessible()) throw new IOException("Storage access is required");
        byte[] bytes = snapshot().toString(2).getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES) throw new IOException("Preset backup is too large");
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
        if (!settings.edit().putBoolean(READY, true).commit()) throw new IOException("Cannot store backup state");
    }
    void autoSave() throws Exception {
        if (!accessible() || (!initialized() && exists()) || (!hasLocalData() && !initialized())) return;
        save();
    }
    void restore() throws Exception {
        if (!accessible()) throw new IOException("Storage access is required");
        byte[] bytes;
        try (java.io.InputStream in = file.openRead(); java.io.ByteArrayOutputStream out = new java.io.ByteArrayOutputStream()) {
            byte[] buffer = new byte[4096];
            for (int n; (n = in.read(buffer)) != -1;) {
                if (out.size() + n > MAX_BYTES) throw new IOException("Preset backup is too large");
                out.write(buffer, 0, n);
            }
            bytes = out.toByteArray();
        }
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
            JSONObject entry = games.getJSONObject(game.id);
            validateFolder(entry.getString("folder"));
            validateFolder(entry.getString("builtinFolder"));
            if (!validBatch(entry.getString("batch")) || !validBatch(entry.getString("builtinBatch")))
                throw new IOException("Invalid saved script");
            String renderer = entry.getString("renderer");
            if (!RendererMode.fromId(renderer).id.equals(renderer)) throw new IOException("Invalid renderer");
        }
        SharedPreferences.Editor editor = settings.edit().putString("custom_presets", custom.toString())
            .putString("game_preset", selected).putString("active_custom_preset", active);
        for (GamePreset game : GamePreset.values()) {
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
        if (!editor.putBoolean(READY, true).commit()) throw new IOException("Cannot restore preset settings");
    }
}

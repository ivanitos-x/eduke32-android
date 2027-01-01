package com.codex.eduke32;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Matrix;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.content.ClipData;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.widget.ScrollView;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FileInputStream;
import java.io.InputStream;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import java.util.zip.CRC32;

public class LauncherActivity extends Activity {
    private static final int PICK_GAME_FOLDER = 1002;
    private File gameData;
    private File gameDirMarker;
    private GamePreset preset;
    private GamePreset pendingDirectPreset;
    private PresetBackup presetBackup;
    private TouchLayoutBackup touchLayoutBackup;
    private boolean backupAccessPending;

    private boolean backupWarningShown;
    private static volatile boolean progressImportRunning;

    private File baseConfigDir() { return new File(getFilesDir(), ".config/eduke32"); }
    private File presetConfigDir() {
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return scopedProfile(preset,safPrefFor(preset));
        if (preset == GamePreset.SHADOWWARRIOR) return new File(baseConfigDir(), "presets/shadowwarrior");
        File direct=DirectGameStorage.selected(this,preset);
        if (direct != null && preset == GamePreset.NBLOOD) return new File(direct, "nblood-android");
        if(direct!=null)return direct;
        return preset == GamePreset.BLOODCM
                ? new File(baseConfigDir(), "presets/bloodcm") : baseConfigDir();
    }
    private boolean available(GamePreset game) {
        return game != GamePreset.NBLOOD || getResources().getBoolean(org.libsdl.app.R.bool.nblood_enabled);
    }
    private void choosePreset() {
        final android.app.Dialog dialog = new android.app.Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        float density = getResources().getDisplayMetrics().density;
        int inset = (int)(20*density);
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setPadding(inset,inset,inset,inset);
        GradientDrawable background = new GradientDrawable();
        background.setColor(0xFF101216);
        background.setCornerRadius(24*density);
        panel.setBackground(background);
        TextView heading = new TextView(this);
        heading.setText("Game preset");
        heading.setTextColor(0xFFF4F6F8);
        heading.setTextSize(23);
        heading.setTypeface(null,android.graphics.Typeface.BOLD);
        panel.addView(heading,new LinearLayout.LayoutParams(-1,-2));
        TextView caption = new TextView(this);
        caption.setText("Choose a game. Select its files in Game folder & mods.");
        caption.setTextColor(0xFFADB5C0);
        caption.setTextSize(13);
        caption.setPadding(0,(int)(6*density),0,(int)(16*density));
        panel.addView(caption,new LinearLayout.LayoutParams(-1,-2));
        org.json.JSONObject presets = customPresets();
        String activeId = activeCustomPreset(presets);
        for (GamePreset option : GamePreset.values()) {
            if (!available(option)) continue;
            boolean selected = option == preset && activeId.isEmpty();
            String detail = option == GamePreset.NBLOOD ? "Original Blood 1.21" :
                    option == GamePreset.BLOODCM ? "Blood Crossmatching" :
                    option == GamePreset.REDNECK ? "Redneck and Rides Again" :
                    option == GamePreset.EXHUMED ? "PCExhumed DOS game data" :
                    option == GamePreset.SHADOWWARRIOR ? "Original Shadow Warrior SW.GRP" : "Original game & Duke mods";
            addLauncherAction(panel, selected ? "✓" : option == GamePreset.BLOODCM ? "BCM" : "D3D",
                    option.title, selected ? "Selected · " + detail : detail, () -> {
                        if (!selectBuiltInPreset(option)) return;
                        dialog.dismiss();
                        showLauncher();
                    }, selected ? 0xFF153049 : 0xFF1A222D,0xFFF4F6F8,0xFFADB5C0,0xFF70B3FF,density);
        }
        addLauncherAction(panel, "+", "Save as preset", "Save the current game folder and launch script",
                () -> { dialog.dismiss(); nameCustomPreset(null); },
                0xFF1A222D,0xFFF4F6F8,0xFFADB5C0,0xFF70B3FF,density);
        for (java.util.Iterator<String> ids = presets.keys(); ids.hasNext();) {
            String id = ids.next();
            org.json.JSONObject entry = presets.optJSONObject(id);
            if (entry == null || !available(GamePreset.fromId(entry.optString("game")))) continue;
            boolean selected = id.equals(activeId);
            String detail = entry.optString("batch");
            if (selected) detail = detail.isEmpty() ? "Selected" : "Selected · " + detail;
            View card = addLauncherAction(panel, selected ? "✓" : "MOD", entry.optString("name"), detail,
                    () -> {
                        if (selectCustomPreset(id, entry)) dialog.dismiss();
                        else if (pendingSafPick != null && id.equals(pendingSafPick.getString("target")))
                            pendingSafDialog = dialog;
                    },
                    selected ? 0xFF153049 : 0xFF1A222D,0xFFF4F6F8,0xFFADB5C0,0xFF70B3FF,density);
            card.setOnLongClickListener(view -> { dialog.dismiss(); manageCustomPreset(id, entry); return true; });
        }
        Button close = new Button(this);
        close.setText("Close");
        styleLauncherButton(close,0xFF1A222D,0xFFF4F6F8,density);
        close.setOnClickListener(view -> dialog.dismiss());
        LinearLayout.LayoutParams closeParams=new LinearLayout.LayoutParams(-1,(int)(48*density));
        closeParams.topMargin=(int)(12*density);
        panel.addView(close,closeParams);
        ScrollView scroll=new ScrollView(this);
        scroll.addView(panel);
        dialog.setContentView(scroll);
        Window window=dialog.getWindow();
        if (window!=null) {
            window.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.TRANSPARENT));
            window.addFlags(android.view.WindowManager.LayoutParams.FLAG_DIM_BEHIND);
            window.setDimAmount(.65f);
        }
        dialog.show();
        if (window!=null) {
            int width=Math.min(getResources().getDisplayMetrics().widthPixels-(int)(24*density),(int)(520*density));
            int heightLimit=getResources().getDisplayMetrics().heightPixels-(int)(48*density);
            panel.measure(View.MeasureSpec.makeMeasureSpec(width,View.MeasureSpec.EXACTLY),
                    View.MeasureSpec.makeMeasureSpec(0,View.MeasureSpec.UNSPECIFIED));
            window.setLayout(width,Math.min(panel.getMeasuredHeight(),heightLimit));
            window.setGravity(Gravity.CENTER);
        }
    }

    private static File childIgnoringCase(File directory, String name) {
        if (directory == null) return null;
        File exact = new File(directory, name);
        if (exact.exists()) return exact;
        File[] children = directory.listFiles();
        if (children != null) for (File child : children)
            if (child.getName().equalsIgnoreCase(name)) return child;
        return null;
    }
    private static boolean isBloodCmFolder(File directory) {
        File grp = childIgnoringCase(directory, "BloodCM.grp");
        File code = childIgnoringCase(directory, "blcons");
        File con = childIgnoringCase(code, "bloodcm.con");
        return grp != null && grp.isFile() && grp.length() > 16 && con != null && con.isFile();
    }

    private org.json.JSONObject customPresets() {
        try {
            return new org.json.JSONObject(getSharedPreferences("launcher_settings", MODE_PRIVATE)
                    .getString("custom_presets", "{}"));
        } catch (org.json.JSONException error) {
            return new org.json.JSONObject();
        }
    }

    private void saveCustomPresets(org.json.JSONObject entries) {
        getSharedPreferences("launcher_settings", MODE_PRIVATE).edit()
                .putString("custom_presets", entries.toString()).apply();
        syncPresetBackup();
    }

    private void saveNamedPreset(String existingId, String title, String gameId, boolean scoped,
                                 String uri, File folder, String batch) throws org.json.JSONException {
        android.content.SharedPreferences prefs = getSharedPreferences("launcher_settings", MODE_PRIVATE);
        // Never write back the JSON captured when the dialog opened. Fail closed on a corrupt list.
        org.json.JSONObject entries = new org.json.JSONObject(prefs.getString("custom_presets", "{}"));
        if (existingId != null) {
            entries.getJSONObject(existingId).put("name", title);
        } else {
            if (scoped && (!gameId.equals(prefs.getString("game_preset", "duke3d"))
                    || !uri.equals(safPrefFor(preset)) || !batch.equals(prefs.getString(gameId+"_batch", ""))))
                throw new org.json.JSONException("Game folder or BAT changed");
            org.json.JSONObject entry = new org.json.JSONObject();
            entry.put("game", gameId);
            if (scoped) entry.put("saf_uri", uri);
            else entry.put("folder", folder.getAbsolutePath());
            entry.put("batch", batch);
            entry.put("name", title);
            String id;
            do { id = java.util.UUID.randomUUID().toString(); } while (entries.has(id));
            entries.put(id, entry);
        }
        saveCustomPresets(entries);
    }

    private void nameCustomPreset(String existingId) {
        org.json.JSONObject entries = customPresets();
        org.json.JSONObject existing = existingId == null ? null : entries.optJSONObject(existingId);
        boolean scoped=org.libsdl.app.BuildConfig.SAF_EXPERIMENT;
        File folder = scoped?null:DirectGameStorage.selected(this, preset);
        String uri=scoped?safPref("saf_tree"):"";
        if (existing == null && (scoped?uri.isEmpty():folder==null)) {
            Toast.makeText(this, "Select a game folder first", Toast.LENGTH_LONG).show();
            return;
        }
        String gameId = preset.id;
        String batch = getSharedPreferences("launcher_settings", MODE_PRIVATE).getString(gameId + "_batch", "");
        android.widget.EditText name = new android.widget.EditText(this);
        name.setSingleLine(true);
        name.setText(existing == null ? (scoped?safFolderLabel("saf_tree"):folder.getName()) : existing.optString("name"));
        LinearLayout panel = presetDialogContent(existing == null ? "Save as preset" : "Rename preset");
        name.setTextColor(0xFFF4F6F8);
        name.setBackgroundTintList(ColorStateList.valueOf(0xFF70B3FF));
        panel.addView(name, new LinearLayout.LayoutParams(-1, -2));
        android.app.Dialog prompt = showPresetDialog(panel);
        presetAction(panel, "✓", "Save", "", () -> {
            String title = name.getText().toString().trim();
            if (title.isEmpty()) {
                name.setError("Enter a preset name");
                return;
            }
            try {
                saveNamedPreset(existingId, title, gameId, scoped, uri, folder, batch);
                prompt.dismiss();
                choosePreset();
            } catch (org.json.JSONException error) {
                Toast.makeText(this, "Could not save preset", Toast.LENGTH_LONG).show();
            }
        });
        presetAction(panel, "‹", "Cancel", "", () -> { prompt.dismiss(); choosePreset(); });
    }

    private LinearLayout presetDialogContent(String title) {
        float density = getResources().getDisplayMetrics().density;
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        int inset = (int)(20 * density);
        panel.setPadding(inset, inset, inset, inset);
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(0xFF101216);
        shape.setCornerRadius(24 * density);
        panel.setBackground(shape);
        TextView heading = new TextView(this);
        heading.setText(title);
        heading.setTextColor(0xFFF4F6F8);
        heading.setTextSize(23);
        panel.addView(heading);
        return panel;
    }

    private android.app.Dialog showPresetDialog(LinearLayout panel) {
        android.app.Dialog dialog = new android.app.Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setContentView(panel);
        dialog.show();
        Window window = dialog.getWindow();
        if (window != null) {
            window.setBackgroundDrawableResource(android.R.color.transparent);
            window.setLayout((int)(getResources().getDisplayMetrics().widthPixels * .86f), -2);
        }
        return dialog;
    }

    private View presetAction(LinearLayout panel, String icon, String title, String description, Runnable action) {
        return addLauncherAction(panel, icon, title, description, action,
                0xFF1A222D, 0xFFF4F6F8, 0xFFADB5C0, 0xFF70B3FF,
                getResources().getDisplayMetrics().density);
    }

    private void manageCustomPreset(String id, org.json.JSONObject entry) {
        LinearLayout panel = presetDialogContent(entry.optString("name"));
        android.app.Dialog dialog = showPresetDialog(panel);
        presetAction(panel, "TXT", "Rename", "Change the preset name", () -> {
            dialog.dismiss();
            nameCustomPreset(id);
        });
        presetAction(panel, "×", "Delete", "Remove the preset from the launcher", () -> {
            dialog.dismiss();
            LinearLayout confirm = presetDialogContent("Delete " + entry.optString("name") + "?");
            android.app.Dialog confirmation = showPresetDialog(confirm);
            presetAction(confirm, "×", "Delete", "Game files stay on the phone", () -> {
                org.json.JSONObject entries = customPresets();
                if (id.equals(getSharedPreferences("launcher_settings",MODE_PRIVATE).getString("active_custom_preset",""))
                        && !selectBuiltInPreset(preset)) return;
                entries.remove(id);
                saveCustomPresets(entries);
                confirmation.dismiss();
                showLauncher();
                choosePreset();
            });
            presetAction(confirm, "‹", "Cancel", "", () -> { confirmation.dismiss(); choosePreset(); });
        });
        presetAction(panel, "‹", "Close", "", () -> { dialog.dismiss(); choosePreset(); });
    }

    private String activeCustomPreset(org.json.JSONObject presets) {
        android.content.SharedPreferences settings = getSharedPreferences("launcher_settings", MODE_PRIVATE);
        String savedId = settings.getString("active_custom_preset", null);
        if ("".equals(savedId)) return "";
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
            if(savedId==null)return "";
            org.json.JSONObject entry=presets.optJSONObject(savedId);
            return entry!=null&&preset.id.equals(entry.optString("game"))
                    &&!presetSafUri(entry).isEmpty()&&safPref("saf_tree").equals(presetSafUri(entry))
                    &&settings.getString(preset.id+"_batch","").equals(entry.optString("batch"))?savedId:"";
        }
        File folder = DirectGameStorage.selected(this, preset);
        if (folder == null) return "";
        String batch = settings.getString(preset.id + "_batch", "");
        for (java.util.Iterator<String> ids = presets.keys(); ids.hasNext();) {
            String id = ids.next();
            if (savedId != null && !savedId.equals(id)) continue;
            org.json.JSONObject entry = presets.optJSONObject(id);
            if (entry != null && preset.id.equals(entry.optString("game"))
                    && folder.equals(new File(entry.optString("folder")))
                    && batch.equals(entry.optString("batch"))) return id;
        }
        return "";
    }

    private String legacySafUri(String folder) {
        String doc=LegacySafPath.documentId(folder);
        return doc==null?"":DocumentsContract.buildTreeDocumentUri("com.android.externalstorage.documents",doc).toString();
    }

    private String presetSafUri(org.json.JSONObject entry) {
        String uri=entry.optString("saf_uri");
        return uri.isEmpty()?legacySafUri(entry.optString("folder")):uri;
    }

    private void rememberLegacySafPreset(String id,org.json.JSONObject entry,String uri)throws org.json.JSONException,java.io.IOException{
        if(!entry.optString("saf_uri").isEmpty())return;
        org.json.JSONObject all=customPresets(),live=all.getJSONObject(id);
        if(!live.optString("saf_uri").isEmpty() || !live.optString("folder").equals(entry.optString("folder"))
                || !live.optString("game").equals(entry.optString("game")) || !live.optString("batch").equals(entry.optString("batch")))
            throw new java.io.IOException("Preset changed. Select it again.");
        live.put("saf_uri",uri);
        saveCustomPresets(all);
    }

    private boolean selectCustomPreset(String id, org.json.JSONObject entry) {
        try {
            GamePreset base = GamePreset.fromId(entry.getString("game"));
            if (!base.id.equals(entry.getString("game")) || !available(base))
                throw new java.io.IOException("This game is unavailable");
            if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
                String uri=presetSafUri(entry);
                if(uri.isEmpty())throw new java.io.IOException("The legacy folder must be selected with Storage Access Framework.");
                if(!hasScopedGrant(uri)) {
                    Intent picker=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
                    picker.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_WRITE_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
                    if(android.os.Build.VERSION.SDK_INT>=26)
                        picker.putExtra(DocumentsContract.EXTRA_INITIAL_URI,DocumentsContract.buildDocumentUri(Uri.parse(uri).getAuthority(),DocumentsContract.getTreeDocumentId(Uri.parse(uri))));
                    Toast.makeText(this,"Grant access to "+DocumentsContract.getTreeDocumentId(Uri.parse(uri)),Toast.LENGTH_LONG).show();
                    startSafPick(picker, PICK_SAF_CUSTOM, id, uri);
                    return false;
                }
                String batch=entry.optString("batch");
                if(!batch.isEmpty()){
                    if(!batch.equals(new File(batch).getName()))throw new java.io.IOException("Invalid saved BAT name");
                    readScopedBatch(new SafReadTree(this,Uri.parse(uri)),batch);
                }
                rememberLegacySafPreset(id,entry,uri);
                getSharedPreferences("launcher_settings",MODE_PRIVATE).edit()
                    .putString(base.id+"_saf_tree",uri).putString("game_preset",base.id)
                    .putString(base.id+"_batch",batch).putString("active_custom_preset",id).apply();
                showLauncher();return true;
            }
            File folder = new File(entry.getString("folder"));
            if (!folder.isAbsolute() || !folder.isDirectory())
                throw new java.io.IOException("The saved game folder is missing");
            String batch = entry.optString("batch");
            if (!batch.isEmpty()) {
                if (!batch.equals(new File(batch).getName())) throw new java.io.IOException("Invalid saved BAT name");
                readBatch(folder,batch);
            }
            if (base == GamePreset.SHADOWWARRIOR) DirectGameStorage.checkReadable(folder);
            else DirectGameStorage.checkWritable(folder);
            rememberBuiltInPreset(base);
            DirectGameStorage.bind(this, base, folder);
            getSharedPreferences("launcher_settings", MODE_PRIVATE).edit()
                    .putString("game_preset", base.id).putString(base.id + "_batch", batch)
                    .putString("active_custom_preset", id).apply();
            showLauncher();
            return true;
        } catch (java.io.IOException | org.json.JSONException | IllegalArgumentException error) {
            Toast.makeText(this, error.getMessage(), Toast.LENGTH_LONG).show();
            return false;
        }
    }

    private void rememberBuiltInPreset(GamePreset base) {
        android.content.SharedPreferences settings = getSharedPreferences("launcher_settings", MODE_PRIVATE);
        String key = base.id + "_builtin_folder";
        if (settings.contains(key)) return;
        File current = DirectGameStorage.selected(this, base);
        String batch = settings.getString(base.id + "_batch", "");
        org.json.JSONObject presets = customPresets();
        for (java.util.Iterator<String> ids = presets.keys(); current != null && ids.hasNext();) {
            org.json.JSONObject entry = presets.optJSONObject(ids.next());
            if (entry != null && base.id.equals(entry.optString("game"))
                    && current.equals(new File(entry.optString("folder")))
                    && batch.equals(entry.optString("batch"))) {
                current = null;
                batch = "";
            }
        }
        settings.edit().putString(key, current == null ? "" : current.getAbsolutePath())
                .putString(base.id + "_builtin_batch", current == null ? "" : batch).apply();
    }

    private boolean selectBuiltInPreset(GamePreset base) {
        try {
            if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
                android.content.SharedPreferences settings=getSharedPreferences("launcher_settings",MODE_PRIVATE);
                String uri=settings.getString(base.id+"_builtin_saf_tree",safPrefFor(base));
                settings.edit().putString(base.id+"_saf_tree",uri)
                    .putString(base.id+"_builtin_saf_tree",uri)
                    .putString("game_preset",base.id).putString("active_custom_preset","")
                    .putString(base.id+"_batch",settings.getString(base.id+"_builtin_batch","")).apply();
                return true;
            }
            rememberBuiltInPreset(base);
            android.content.SharedPreferences settings = getSharedPreferences("launcher_settings", MODE_PRIVATE);
            String folder = settings.getString(base.id + "_builtin_folder", "");
            File marker = DirectGameStorage.marker(this, base);
            if (!folder.isEmpty()) DirectGameStorage.bind(this, base, new File(folder));
            else if (marker.exists() && !marker.delete()) throw new java.io.IOException("Cannot clear the mod folder");
            settings.edit().putString("game_preset", base.id).putString("active_custom_preset", "")
                    .putString(base.id + "_batch", settings.getString(base.id + "_builtin_batch", "")).apply();
            return true;
        } catch (java.io.IOException error) {
            Toast.makeText(this, error.getMessage(), Toast.LENGTH_LONG).show();
            return false;
        }
    }

    private boolean editingSafFolder() {
        if (!org.libsdl.app.BuildConfig.SAF_EXPERIMENT) return false;
        String tree = safPrefFor(preset);
        return !tree.equals(getSharedPreferences("launcher_settings", MODE_PRIVATE)
                .getString(preset.id+"_builtin_saf_tree", tree));
    }

    private String argumentKey(){
        String custom=activeCustomPreset(customPresets());
        if (custom.isEmpty() && editingSafFolder())
            custom = "tree:" + java.util.UUID.nameUUIDFromBytes(safPrefFor(preset).getBytes(StandardCharsets.UTF_8));
        return "args:"+preset.id+":"+custom;
    }

    private final java.util.Map<String,String> sessionEdits=new java.util.HashMap<>();
    private String runningAudioKey;
    private Runnable flushOpenDraft;
    private File argumentDraft(){return new File(getFilesDir(),"launch-arguments.draft");}
    private boolean mp3Enabled(){
        return getSharedPreferences("runtime_options", MODE_PRIVATE).getBoolean("mp3",true);
    }
    private String launchText(File root) throws java.io.IOException {
        String temporary=sessionEdits.get(argumentKey());
        if(temporary!=null)return temporary;
        android.content.SharedPreferences prefs=getSharedPreferences("launcher_settings",MODE_PRIVATE);
        String text=prefs.getString(argumentKey(),null);
        if(text!=null)return text;
        String name=prefs.getString(preset.id+"_batch","");
        return name.isEmpty()?"eduke32 ":readBatch(root,name);
    }

    private String readScopedBatch(SafReadTree scoped,String name)throws java.io.IOException {
        ResourceTree resources=scoped.resourceTree();
        return resources.isFile(name)?resources.readText(name,65536):scoped.recoverBatch(name);
    }

    private String readBatch(File root,String name)throws java.io.IOException {
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
            SafReadTree scoped=safTree("saf_tree");
            if(scoped==null)throw new java.io.IOException("Select a game folder");
            return readScopedBatch(scoped,name);
        }
        File file=BatchLaunch.scoped(root,name);
        if(file!=null && !file.exists() && presetBackup!=null){
            File backups=StorageText.batchBackups(root,presetBackup.recoveryDirectory());
            file=BatchLaunch.scoped(backups,name);
        }
        if(file==null || !file.isFile() || file.length()>65536)
            throw new java.io.IOException("Missing or oversized script");
        return StorageText.read(file);
    }

    private File resourceRoot(){
        String folder=readGameDir();
        return folder==null?presetConfigDir():new File(folder);
    }

    private ResourceTree argumentResources(File root){
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return ResourceTree.local(root);
        SafReadTree tree=safTree("saf_tree");
        return tree==null?null:tree.resourceTree();
    }
    private String[] argumentScripts(File root)throws java.io.IOException{
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return BatchLaunch.scripts(root);
        ResourceTree tree=argumentResources(root);
        if(tree==null)throw new java.io.IOException("Select a game folder");
        java.util.List<String> files=new java.util.ArrayList<>();
        for(String name:tree.list(""))if(name.toLowerCase(java.util.Locale.ROOT).endsWith(".bat")&&tree.isFile(name))files.add(name);
        java.util.Collections.sort(files,String.CASE_INSENSITIVE_ORDER);
        return files.toArray(new String[0]);
    }
    private TextView launchChip(String text,boolean resource,int pad){
        TextView chip=new TextView(this);
        chip.setText(text);
        chip.setGravity(Gravity.CENTER);
        chip.setTextSize(13);
        chip.setTypeface(android.graphics.Typeface.MONOSPACE);
        chip.setTextColor(resource?0xffbbdeff:0xffe4eef8);
        chip.setMinHeight(pad*3);
        chip.setPadding(pad,0,pad,0);
        chip.setSingleLine(true);
        chip.setFocusable(true);
        android.graphics.drawable.GradientDrawable shape=new android.graphics.drawable.GradientDrawable();
        shape.setCornerRadius(pad);
        shape.setColor(resource?0xff153652:0xff202b39);
        shape.setStroke(Math.max(1,pad/12),resource?0xff327dbb:0xff35465b);
        chip.setBackground(new android.graphics.drawable.RippleDrawable(
                android.content.res.ColorStateList.valueOf(0x5570b3ff),shape,null));
        return chip;
    }

    private void chooseBatch(){
        clearFinishedAudio();
        final File root=resourceRoot();
        final GamePreset game=preset;
        final String key=argumentKey();
        final float density=getResources().getDisplayMetrics().density;
        int pad=Math.round(12*density);
        android.app.Dialog dialog=new android.app.Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        LinearLayout panel=new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        android.graphics.drawable.GradientDrawable sheet=new android.graphics.drawable.GradientDrawable();
        sheet.setCornerRadius(pad*1.5f);
        sheet.setColor(0xff101820);
        panel.setBackground(sheet);
        panel.setPadding(pad,pad,pad,pad);
        TextView title=new TextView(this);
        title.setText("Launch Arguments");
        title.setTextColor(0xfff4f6f8);
        title.setTextSize(19);
        panel.addView(title);
        final Runnable[] selectionUpdate=new Runnable[1];
        android.widget.EditText input=new android.widget.EditText(this){
            @Override protected void onSelectionChanged(int start,int end){
                super.onSelectionChanged(start,end);
                if(selectionUpdate[0]!=null)selectionUpdate[0].run();
            }
        };
        input.setInputType(android.text.InputType.TYPE_CLASS_TEXT
                | android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE
                | android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                | android.text.InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD);
        input.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI
                | android.view.inputmethod.EditorInfo.IME_FLAG_NO_FULLSCREEN);
        input.setHorizontallyScrolling(false);
        input.setGravity(Gravity.TOP);
        input.setVerticalScrollBarEnabled(false);
        input.setBackgroundColor(0xff1a222d);
        input.setPadding(pad,pad/2,pad,pad/2);
        input.setTextSize(15);
        input.setTypeface(android.graphics.Typeface.MONOSPACE);
        input.setLines(2);
        boolean[] draftDirty={false};
        Runnable flushDraft=()->{
            if(!draftDirty[0])return;
            try {
                StorageText.writeDraft(argumentDraft(),key,input.getText().toString());
                draftDirty[0]=false;
            } catch(java.io.IOException e){input.setError(e.getMessage());}
        };
        Runnable finishSave=()->{
            try {
                if(StorageText.readDraft(argumentDraft(),key)!=null)
                    java.nio.file.Files.deleteIfExists(argumentDraft().toPath());
                draftDirty[0]=false;
            } catch(java.io.IOException e){launchError(e.getMessage());}
            dialog.dismiss();
        };
        LinearLayout.LayoutParams editorSize=new LinearLayout.LayoutParams(-1,input.getLineHeight()*2+pad+4);
        editorSize.setMargins(0,pad/2,0,pad/2);
        panel.addView(input,editorSize);
        LinearLayout body=new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        panel.addView(body,new LinearLayout.LayoutParams(-1,0,1f));
        class ResourceRow extends LinearLayout {
            ResourceRow(String title){
                super(LauncherActivity.this);
                setGravity(Gravity.CENTER_VERTICAL);
                TextView label=new TextView(getContext());
                label.setText(title);
                label.setTextSize(12);
                label.setTextColor(0xffa6b5c7);
                addView(label,Math.round(94*density),-2);
                body.addView(this,new LinearLayout.LayoutParams(-1,Math.round(36*density)));
                setVisibility(GONE);
            }
            void clear(){removeViews(1,getChildCount()-1);setVisibility(GONE);}
            @Override protected void onMeasure(int w,int h){
                int remaining=MeasureSpec.getSize(w)-getChildAt(0).getLayoutParams().width;
                for(int i=1;i<getChildCount();i++){
                    View chip=getChildAt(i);
                    chip.measure(0,0);
                    int need=chip.getMeasuredWidth()+pad/2;
                    chip.setVisibility(need<=remaining?VISIBLE:GONE);
                    if(need<=remaining)remaining-=need;
                }
                super.onMeasure(w,h);
            }
        }
        ResourceRow choices=new ResourceRow("Folder"), archives=new ResourceRow("Game archives");
        TextView heading=new TextView(this);
        heading.setSingleLine(true);
        heading.setText("Arguments");
        heading.setTextSize(14);
        heading.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        heading.setTextColor(0xffcedaea);
        heading.setPadding(0,pad/2,0,pad/2);
        body.addView(heading);
        ArgumentChipGroup flags=new ArgumentChipGroup(this);
        body.addView(flags,new LinearLayout.LayoutParams(-1,0,1f));
        TextView help=new TextView(this);
        help.setTextSize(13);
        help.setMaxLines(2);
        help.setEllipsize(android.text.TextUtils.TruncateAt.END);
        help.setPadding(pad,pad/2,pad,pad/2);
        LinearLayout.LayoutParams helpSize=new LinearLayout.LayoutParams(-1,-2);
        helpSize.setMargins(0,pad/2,0,pad/2);
        body.addView(help,helpSize);
        LinearLayout actions=new LinearLayout(this);
        android.graphics.drawable.GradientDrawable group=new android.graphics.drawable.GradientDrawable();
        group.setColor(0xff1a222d);
        group.setCornerRadius(pad);
        actions.setBackground(group);
        actions.setClipToOutline(true);
        panel.addView(actions);
        android.widget.Button[] buttons=new android.widget.Button[4];
        String[] labels={"Load BAT","Save As","Close","Apply"};
        for(int i=0;i<4;i++){
            android.widget.Button button=buttons[i]=new android.widget.Button(this);
            button.setText(labels[i]);
            button.setTextSize(13);
            button.setAllCaps(false);
            button.setPadding(0,0,0,0);
            button.setTextColor(i==3?0xffffffff:0xff70b3ff);
            button.setBackgroundColor(i==3?0xff0878ff:0xff1a222d);
            actions.addView(button,new LinearLayout.LayoutParams(0,Math.round(46*density),1));
        }
        buttons[2].setOnClickListener(v->dialog.dismiss());
        buttons[3].setOnClickListener(v->{
            String value=input.getText().toString();
            flushDraft.run();
            if(draftDirty[0])return;
            if(BatchLaunch.sessionAudio(value)){
                if(key.equals(runningAudioKey))runningAudioKey=null;
                sessionEdits.put(key,value);
                Toast.makeText(this,"Session arguments applied. Save As to keep a BAT copy.",Toast.LENGTH_SHORT).show();
            }else{
                sessionEdits.remove(key);
                getSharedPreferences("launcher_settings",MODE_PRIVATE).edit().putString(key,value).apply();
            }
            syncPresetBackup();
            dialog.dismiss();
        });
        for(int action=0;action<2;action++){
            final boolean load=action==0;
            buttons[action].setOnClickListener(v->{
                String titleText=load?"Load BAT":"Save As";
                try {
                    String[] names=argumentScripts(root);
                    if(!load){saveBatch(root,names,input.getText().toString(),finishSave);return;}
                    File backups=presetBackup==null?null:StorageText.batchBackups(root,presetBackup.recoveryDirectory());
                    if(backups!=null&&backups.isDirectory()){
                        batchDialog().setTitle(titleText)
                                .setItems(names,(d,i)->loadBatchIntoEditor(root,names[i],input))
                                .setNeutralButton("Restore BAT",(d,w)->restoreBatch(root,backups,input))
                                .setNegativeButton("Close",null).show();
                        return;
                    }
                    if(names.length==0){
                        batchDialog().setTitle(titleText)
                                .setMessage("No .bat files in this preset folder. Use Save As to create one.")
                                .setPositiveButton("Save As",(d,w)->saveBatch(root,names,input.getText().toString(),finishSave))
                                .setNegativeButton("Close",null).show();
                        return;
                    }
                    batchDialog().setTitle(titleText).setItems(names,(d,i)->{
                        try{
                            String source=readBatch(root,names[i]);
                            input.setText(source);
                            input.setSelection(input.length());
                        }catch(Exception e){
                            batchDialog().setTitle(titleText).setMessage("Cannot read the selected BAT file. Check its size and access.")
                                    .setNegativeButton("Close",null).show();
                        }
                    }).setNegativeButton("Close",null).show();
                }catch(Exception e){
                    batchDialog().setTitle(titleText)
                            .setMessage("The preset folder is missing or inaccessible. Check Game folder & mods and storage access.")
                            .setNegativeButton("Close",null).show();
                }
            });
        }
        try {
            String draft=StorageText.readDraft(argumentDraft(),key);
            input.setText(draft==null?launchText(root):draft);
        }
        catch(Exception e){input.setText("");help.setText(e.getMessage());}
        input.setSelection(input.length());
        java.util.concurrent.ExecutorService worker=new java.util.concurrent.ThreadPoolExecutor(
                1,1,0L,java.util.concurrent.TimeUnit.MILLISECONDS,
                new java.util.concurrent.ArrayBlockingQueue<Runnable>(1),
                new java.util.concurrent.ThreadPoolExecutor.DiscardOldestPolicy());
        int[] revision={0};
        Runnable refresh=()->{
            int ticket=revision[0];
            String text=input.getText().toString();
            int end=input.getSelectionStart();
            if(end<0 || worker.isShutdown())return;
            worker.execute(()->{
                ArgumentHints hints=new ArgumentHints(text,end,argumentResources(root),game,org.libsdl.app.BuildConfig.DIAGNOSTICS,mp3Enabled());
                runOnUiThread(()->{
                    if(ticket!=revision[0] || !dialog.isShowing())return;
                    int color=hints.error?0xffff5656:hints.warning?0xffffbd33:0xfff4f6f8;
                    input.setTextColor(color);
                    if(!hints.error&&!hints.warning)color=0xff54d48b;
                    help.setTextColor(color);
                    help.setText(!hints.error&&!hints.warning?"Ready to launch":hints.help);
                    android.graphics.drawable.GradientDrawable border=new android.graphics.drawable.GradientDrawable();
                    border.setCornerRadius(pad);
                    border.setStroke(Math.max(2,Math.round(density)),color);
                    help.setBackground(border);
                    choices.clear(); archives.clear();
                    boolean contextual=!hints.command.context.isEmpty();
                    if(contextual)for(String item:hints.items){
                        String display=item;
                        if(hints.command.context.equals("-map") && item.toLowerCase(java.util.Locale.ROOT).endsWith(".map"))
                            display=item.substring(0,item.length()-4);
                        TextView option=launchChip(display,true,pad);
                        option.setContentDescription(hints.label(item));
                        if(android.os.Build.VERSION.SDK_INT>=26)option.setTooltipText(hints.label(item));
                        option.setOnClickListener(v->{
                            if(ticket!=revision[0])return;
                            String value=hints.insert(item);
                            input.getText().replace(hints.start,hints.end,value);
                            input.setSelection(hints.start+value.length());
                        });
                        LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-2,-2);
                        params.rightMargin=pad/2;
                        (hints.archived.contains(item)?archives:choices).addView(option,params);
                    }
                    heading.setText(contextual?ArgumentHints.optionLabel(hints.command.context):"Arguments");
                    choices.setVisibility(choices.getChildCount()>1?View.VISIBLE:View.GONE);
                    archives.setVisibility(archives.getChildCount()>1?View.VISIBLE:View.GONE);
                });
            });
        };
        Runnable drawFlags=()->{
            int cursor=input.getSelectionStart();
            if(cursor<0 || worker.isShutdown())return;
            CommandCursor command=new CommandCursor(input.getText().toString(),cursor,game);
            flags.removeAllViews();
            for(String flag:command.flags){
                TextView chip=launchChip(flag,false,pad);
                String description=ArgumentHints.optionLabel(flag);
                chip.setContentDescription(description);
                if(android.os.Build.VERSION.SDK_INT>=26)chip.setTooltipText(description);
                chip.setOnClickListener(v->{
                    int at=input.getSelectionStart();
                    if(at<0)return;
                    CommandCursor current=new CommandCursor(input.getText().toString(),at,game);
                    if(!current.flags.contains(flag))return;
                    String insertion=current.flagText(flag);
                    input.getText().replace(current.flagStart,current.flagEnd,insertion);
                    input.setSelection(current.flagStart+insertion.length());
                    input.requestFocus();
                });
                flags.addView(chip,new android.view.ViewGroup.LayoutParams(-2,-2));
            }
        };
        Runnable update=()->{
            revision[0]++;
            choices.clear(); archives.clear();
            input.removeCallbacks(drawFlags);
            input.post(drawFlags);
            input.removeCallbacks(refresh);
            input.postDelayed(refresh,90);
        };
        input.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int a,int b,int c){}
            public void onTextChanged(CharSequence s,int a,int b,int c){}
            public void afterTextChanged(android.text.Editable s){
                draftDirty[0]=true;
                input.removeCallbacks(flushDraft);
                input.postDelayed(flushDraft,250);
                update.run();
            }
        });
        selectionUpdate[0]=update;
        flushOpenDraft=flushDraft;
        dialog.setOnDismissListener(d->{
            input.removeCallbacks(flushDraft);
            flushDraft.run();
            if(flushOpenDraft==flushDraft)flushOpenDraft=null;
            selectionUpdate[0]=null;
            revision[0]++;
            input.removeCallbacks(drawFlags);
            input.removeCallbacks(refresh);
            worker.shutdownNow();
        });
        dialog.setContentView(panel);
        dialog.show();
        Window window=dialog.getWindow();
        window.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.TRANSPARENT));
        window.setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        int width=getWindow().getDecorView().getWidth(),height=getWindow().getDecorView().getHeight();
        int dialogWidth=Math.min((int)(width*.88f),Math.round(480*density));
        int dialogHeight=Math.min((int)(height*.84f),Math.round(390*density));
        window.setLayout(dialogWidth,dialogHeight);
        // Only the visible window changes the height. Suggestions never measure the dialog.
        panel.getViewTreeObserver().addOnGlobalLayoutListener(()->{
            android.graphics.Rect frame=new android.graphics.Rect();
            panel.getWindowVisibleDisplayFrame(frame);
            if(frame.height()<=0)return;
            int available=Math.min(dialogHeight,frame.height()-pad);
            boolean tight=available<210*density;
            int inset=tight?pad/3:pad;
            if(panel.getPaddingTop()!=inset){
                title.setVisibility(tight?View.GONE:View.VISIBLE);
                panel.setPadding(pad,inset,pad,inset);
                heading.setVisibility(tight?View.GONE:View.VISIBLE);
                editorSize.height=input.getLineHeight()*(tight?1:2)+(tight?4:pad+4);
                input.setPadding(pad,tight?0:pad/2,pad,tight?0:pad/2);
                editorSize.setMargins(0,tight?0:pad/2,0,tight?0:pad/2);
                input.setLayoutParams(editorSize);
            }
            if(available>0 && window.getAttributes().height!=available)
                window.setLayout(dialogWidth,available);
        });
        update.run();
    }
    private AlertDialog.Builder batchDialog(){
        return new AlertDialog.Builder(this,android.R.style.Theme_Material_Dialog_Alert){
            @Override public AlertDialog show(){
                AlertDialog dialog=super.show();
                android.graphics.drawable.GradientDrawable surface=new android.graphics.drawable.GradientDrawable();
                surface.setColor(0xff1a222d);
                surface.setCornerRadius(18*getResources().getDisplayMetrics().density);
                dialog.getWindow().setBackgroundDrawable(surface);
                return dialog;
            }
        };
    }
    private void loadBatchIntoEditor(File root,String name,android.widget.EditText input){
        try {
            input.setText(readBatch(root,name));
            input.setSelection(input.length());
        } catch(Exception e){ launchError(e.getMessage()); }
    }

    private void restoreBatch(File root,File backups,android.widget.EditText input){
        try {
            String[] names=BatchLaunch.scripts(backups);
            batchDialog().setTitle("Restore BAT").setItems(names,(d,i)->{
                try {
                    File target=BatchLaunch.scoped(root,names[i]);
                    StorageText.restoreBatch(target,presetBackup.recoveryDirectory());
                    loadBatchIntoEditor(root,names[i],input);
                } catch(Exception e){ launchError(e.getMessage()); }
            }).setNegativeButton("Cancel",null).show();
        } catch(Exception e){ launchError(e.getMessage()); }
    }

    private void saveBatch(File root,String[] names,String source,Runnable finishSave){
        LinearLayout panel=new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        android.widget.EditText name=new android.widget.EditText(this);
        name.setText("launch001.bat");
        panel.addView(name);
        for(int step:new int[]{-1,1}){
            android.widget.Button button=new android.widget.Button(this);
            button.setText(step<0?"−":"+");
            button.setOnClickListener(v->name.setText(BatchLaunch.suffix(name.getText().toString(),step)));
            panel.addView(button);
        }
        android.widget.ListView list=new android.widget.ListView(this);
        list.setAdapter(new android.widget.ArrayAdapter<>(this,android.R.layout.simple_list_item_1,names));
        list.setOnItemClickListener((p,v,i,id)->name.setText(names[i]));
        panel.addView(list);
        AlertDialog dialog=batchDialog().setTitle("Save As").setView(panel)
                .setPositiveButton("Save",null).setNegativeButton("Cancel",null).show();
        dialog.getButton(-1).setOnClickListener(v->{
            String n=name.getText().toString();
            if(!n.matches("(?i)[a-z0-9_ .-]+\\.bat") || source.getBytes(java.nio.charset.StandardCharsets.UTF_8).length>65536){
                name.setError("Use a simple .bat name and at most 64 KiB");return;
            }
            File target=new File(root,n);
            Runnable write=()->{
                try {
                    if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
                        SafReadTree tree=safTree("saf_tree");
                        if(tree==null)throw new java.io.IOException("Select game folder");
                        tree.writeBatch(n,source);
                        selectSavedBatch(n);dialog.dismiss();finishSave.run();return;
                    }
                    if(!BatchLaunch.scoped(root,n).equals(new File(root.getCanonicalFile(),n)))
                        throw new java.io.IOException("Linked file");
                    StorageText.saveBatch(target,source);
                    selectSavedBatch(n);
                    dialog.dismiss();
                    finishSave.run();
                }catch(Exception e){name.setError(e.getMessage());}
            };
            if(target.exists() || (org.libsdl.app.BuildConfig.SAF_EXPERIMENT && java.util.Arrays.asList(names).stream().anyMatch(oldName->oldName.equalsIgnoreCase(n))))batchDialog().setMessage("Overwrite "+n+"?")
                    .setPositiveButton("Overwrite",(d,w)->write.run()).setNegativeButton("Cancel",null).show();
            else write.run();
        });
    }

    private void selectSavedBatch(String name)throws org.json.JSONException {
        org.json.JSONObject presets=customPresets();
        String active=activeCustomPreset(presets);
        String key=argumentKey();
        android.content.SharedPreferences.Editor settings=getSharedPreferences("launcher_settings",MODE_PRIVATE).edit()
                .putString(preset.id+"_batch",name).remove(key);
        if(active.isEmpty()) {
            if (!editingSafFolder()) settings.putString(preset.id+"_builtin_batch",name);
        }
        else {
            presets.getJSONObject(active).put("batch",name);
            settings.putString("custom_presets",presets.toString());
        }
        settings.apply();
        sessionEdits.remove(key);
        if(key.equals(runningAudioKey))runningAudioKey=null;
        syncPresetBackup();
    }
    private RendererMode selectedRenderer() {
        android.content.SharedPreferences settings=getSharedPreferences("launcher_settings",MODE_PRIVATE);
        String key=preset.rendererKey+"_mode";
        RendererMode saved=settings.contains(key)?RendererMode.fromId(settings.getString(key,"classic"))
                :(settings.getBoolean(preset.rendererKey,false)?RendererMode.POLYMER:RendererMode.CLASSIC);
        return preset==GamePreset.SHADOWWARRIOR && saved==RendererMode.POLYMOST_16
                ? RendererMode.CLASSIC : saved;
    }
    private void launchPreset(RendererMode renderer) { launchPreset(renderer,false); }

    private boolean switching;
    private java.util.concurrent.atomic.AtomicBoolean exclusiveAttempt;
    private SessionLeaseClient.Reservation exclusiveReservation;
    private void releaseExclusiveReservation(){
        if(exclusiveReservation!=null){exclusiveReservation.close();exclusiveReservation=null;}
    }
    private boolean resumed;
    private LauncherSnowView launcherSnow;
    private LaunchPlan dispatched;
    @Override protected void onResume() {
        super.onResume();
        resumed=true;
        if (launcherSnow != null) launcherSnow.setRunning(true);
        if (presetBackup != null && !backupAccessPending && pendingDirectPreset == null) checkPresetBackup();
        // A singleInstance task can still be alive during a PID visibility race.
        // Only retry a handoff acknowledged by that task for our exact request.
        if (dispatched != null) {
            releaseExclusiveReservation();
            LaunchPlan plan = dispatched;
            dispatched = null;
            switching = false;
            if (GameSession.consumeRetry(this, plan.request)) {
                switching = true;
                waitForExit(plan, GameSession.pid(this), android.os.SystemClock.elapsedRealtime()+10000);
                return;
            }
        }
        clearFinishedAudio();
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT && pendingSafPick==null
                && GameSession.pid(this)==0 && activateScopedBackup())showLauncher();
    }
    @Override protected void onPause() {
        if(flushOpenDraft!=null)flushOpenDraft.run();
        resumed=false;
        if(exclusiveAttempt!=null)exclusiveAttempt.set(true);
        if (launcherSnow != null) launcherSnow.setRunning(false);
        super.onPause();
    }
    @Override protected void onDestroy(){
        if(exclusiveAttempt!=null)exclusiveAttempt.set(true);
        releaseExclusiveReservation();
        super.onDestroy();
    }
    private void clearFinishedAudio(){
        if(runningAudioKey!=null && GameSession.pid(this)==0){
            sessionEdits.remove(runningAudioKey);
            runningAudioKey=null;
        }
    }
    private void launchError(String message) { Toast.makeText(this,message,Toast.LENGTH_LONG).show(); }

    private String addonKey(){return "addon:"+argumentKey()+":"+(org.libsdl.app.BuildConfig.SAF_EXPERIMENT?safPref("saf_tree"):resourceRoot().getAbsolutePath());}
    private java.util.List<AddonCatalog.Choice> findAddons(){
        return org.libsdl.app.BuildConfig.SAF_EXPERIMENT?AddonCatalog.findTree(preset,argumentResources(resourceRoot())):AddonCatalog.find(preset,resourceRoot());
    }
    private AddonCatalog.Choice selectedAddon(){
        return AddonCatalog.selected(findAddons(),
                getSharedPreferences("launcher_settings",MODE_PRIVATE).getString(addonKey(),"original"));
    }
    private void chooseAddon(){
        java.util.List<AddonCatalog.Choice> choices=findAddons();
        if(choices.size()<2){launchError("No complete add-on found.");return;}
        AddonCatalog.Choice current=AddonCatalog.selected(choices,getSharedPreferences("launcher_settings",MODE_PRIVATE).getString(addonKey(),"original"));
        String[] labels=new String[choices.size()];for(int i=0;i<labels.length;i++)labels[i]=preset==GamePreset.NBLOOD&&choices.get(i).id.equals("original")?"Original game (BLOOD.INI)":choices.get(i).title;
        String key=addonKey();
        showLauncherChoices(preset==GamePreset.NBLOOD?"Campaign (INI)":"Add-on",labels,choices.indexOf(current),which->{
            if(!key.equals(addonKey()))return;
            getSharedPreferences("launcher_settings",MODE_PRIVATE).edit().putString(key,choices.get(which).id).apply();
            showLauncher();
        });
    }
    private final class LaunchPlan {
        final String request = java.util.UUID.randomUUID().toString();
        final String presetKey=argumentKey();
        final GamePreset game = preset;
        final boolean scoped=org.libsdl.app.BuildConfig.SAF_EXPERIMENT;
        final String scopedUri=scoped?safPrefFor(game):"";
        final String folder = scoped?(game==GamePreset.NBLOOD||game==GamePreset.SHADOWWARRIOR?"saf://":null):readGameDir();
        final File profile;
        final AddonCatalog.Choice addon;
        final String[] args;
        final boolean debug;
        final RendererMode renderer;
        final boolean emergency;
        final String signature;
        final BatchLaunch parsed;
        final String source;
        final boolean injected;
        LaunchPlan(RendererMode renderer,boolean emergency,BatchLaunch parsed,String source,boolean injected) throws java.io.IOException {
            this.injected=injected;
            this.parsed=parsed;
            this.source=source;
            this.renderer=renderer;
            this.emergency=emergency;
            addon=(emergency||injected)?AddonCatalog.ORIGINAL:selectedAddon();
            File baseProfile=scoped?scopedProfile(game,scopedUri):game==GamePreset.SHADOWWARRIOR?presetConfigDir():
                    game==GamePreset.NBLOOD&&folder!=null?new File(folder,"nblood-android"):
                    folder!=null?new File(folder):presetConfigDir();
            profile=game==GamePreset.SHADOWWARRIOR&&!addon.id.equals("original")?
                    new File(baseProfile,"addons/"+addon.id):baseProfile;
            android.content.SharedPreferences prefs=getSharedPreferences("launcher_settings",MODE_PRIVATE);
            String custom=prefs.getString("active_custom_preset","");
            if (!available(game) || !game.id.equals(prefs.getString("game_preset","duke3d"))
                    || (!custom.isEmpty() && !custom.equals(activeCustomPreset(customPresets()))))
                throw new java.io.IOException("Preset changed or deleted. Select a game again.");
            if(scoped){
                if(!hasScopedGrant(scopedUri))throw new java.io.IOException("Select a game folder");
                ResourceTree tree=new SafReadTree(LauncherActivity.this,Uri.parse(scopedUri)).resourceTree();
                for(String name:requiredData(game))if(!tree.isFile(name))throw new java.io.IOException("Missing game data: "+name);
            }
            if (!scoped && ((folder != null && !new File(folder).isDirectory()) || missingStandaloneData(game,folder)!=null
                    || (game==GamePreset.BLOODCM && (folder==null || !isBloodCmFolder(new File(folder))))
                    || (game==GamePreset.DUKE3D && folder==null && !gameData.isFile())))
                throw new java.io.IOException("Game data missing. Check the selected folder.");
            if (!scoped && folder != null) {
                if (game == GamePreset.SHADOWWARRIOR) DirectGameStorage.checkReadable(new File(folder));
                else DirectGameStorage.checkWritable(new File(folder));
            }
            if (game==GamePreset.NBLOOD && profile.exists()) DirectGameStorage.checkWritable(profile);
            if(!injected && !emergency && !source.equals(launchText(resourceRoot())))throw new java.io.IOException("Launch arguments changed");
            args=AddonCatalog.args(addon,parsed.args);
            debug=parsed.debug && org.libsdl.app.BuildConfig.DIAGNOSTICS;
            org.json.JSONArray key=new org.json.JSONArray(java.util.Arrays.asList(
                    LaunchIdentity.fields(game.id,scoped?custom+"|"+scopedUri:custom,folder,profile.getAbsolutePath(),emergency,debug,args)));
            // Renderer is mutable within this session. A change must never hit requestStop.
            signature=key.toString();
        }
        void validate() throws java.io.IOException {
            if (renderer!=selectedRenderer() || progressImportRunning || !resumed || isFinishing() || isDestroyed()
                    || !signature.equals(new LaunchPlan(selectedRenderer(),emergency,parsed,source,injected).signature))
                throw new java.io.IOException("Selection changed. Launch again.");
        }
    }

    final void runDemo(String source){
        launchPreset(selectedRenderer(),false,source);
    }
    private void launchPreset(RendererMode renderer, boolean emergency) {
        launchPreset(renderer,emergency,null);
    }
    private void launchPreset(RendererMode renderer, boolean emergency,String demo) {
        if(flushOpenDraft!=null)flushOpenDraft.run();
        clearFinishedAudio();
        if (switching) return;
        final File root=resourceRoot();
        final GamePreset game=preset;
        final String key=argumentKey();
        final String source;
        try { source=demo!=null?demo:emergency?"":launchText(root); }
        catch(Exception e){launchError(e.getMessage());return;}
        switching=true;
        new Thread(()->{
            try{
                BatchLaunch parsed=emergency?new BatchLaunch():BatchLaunch.parseTree(source,argumentResources(root),game,mp3Enabled(),false);
                if(demo!=null && (!parsed.warnings.isEmpty() || parsed.args.isEmpty()))
                    throw new java.io.IOException("Demo unavailable for selected engine");
                runOnUiThread(()->{
                    switching=false;
                    if(!resumed || isDestroyed() || game!=preset || !key.equals(argumentKey()) || !root.equals(resourceRoot()))return;
                    try {dispatchParsed(new LaunchPlan(renderer,emergency,parsed,source,demo!=null));}
                    catch(Exception e){launchError(e.getMessage());}
                });
            }catch(Exception e){runOnUiThread(()->{switching=false;launchError(e.getMessage());});}
        },"LaunchResources").start();
    }

    private void dispatchParsed(LaunchPlan plan) throws java.io.IOException {
        plan.validate();
        if(!plan.parsed.warnings.isEmpty())
            Toast.makeText(this,"Skipped: "+android.text.TextUtils.join(" · ",plan.parsed.warnings),Toast.LENGTH_LONG).show();
        RendererMode renderer=plan.renderer;
        int pid=GameSession.pid(this);
        GameSession.Live live=GameSession.read(this,pid);
        boolean match=live!=null && plan.game.id.equals(live.preset) && plan.signature.equals(live.signature);
        DiagnosticApp.stage("Launch requested: preset="+plan.game.id+" renderer="+renderer.id+" gamePid="+pid+" matchingSession="+match);
        if (pid==0) { startFresh(plan); return; }
        if (live==null) {
            // The process can outlive SDL teardown. Wait for evidence of exit.
            if (pid<0) { launchError("Cannot verify the running session."); return; }
            switching=true;
            awaitRegistration(plan,pid,android.os.SystemClock.elapsedRealtime()+3000);
            return;
        }
        routeLive(plan,live);
    }
    private void routeLive(LaunchPlan plan, GameSession.Live live) {
        switching=false;
        boolean match=plan.game.id.equals(live.preset) && plan.signature.equals(live.signature);
        if (match) {
            if (!live.bringBack(this)) {
                switching=true;
                waitForExit(plan,live.pid,android.os.SystemClock.elapsedRealtime()+3000);
            }
            else if (!plan.emergency && !plan.renderer.id.equals(live.renderer))
                live.requestRenderer(this, plan.renderer);
            return;
        }
        if (!live.current(this)) { launchError("Game session changed. Launch again."); return; }
        switching=true;
        DiagnosticApp.phase(plan.request,"Launcher.routeLive stop_changed_session pid="+live.pid);
        live.requestStop(this);
        waitForExit(plan,live.pid,android.os.SystemClock.elapsedRealtime()+10000);
    }
    private void awaitRegistration(LaunchPlan plan,int oldPid,long deadline) {
        if (!resumed || isFinishing() || isDestroyed()) { switching=false; return; }
        int pid=GameSession.pid(this);
        if (pid==0) { switching=false; startFresh(plan); return; }
        if (pid!=oldPid || android.os.SystemClock.elapsedRealtime()>=deadline) {
            switching=false;
            launchError("Game still starting or unavailable. Check Recents or Share Log.");
            return;
        }
        GameSession.Live live=GameSession.read(this,pid);
        if (live!=null) {
            try { plan.validate(); }
            catch (Exception e) { switching=false; launchError(e.getMessage()); return; }
            routeLive(plan,live);
            return;
        }
        getWindow().getDecorView().postDelayed(()->awaitRegistration(plan,oldPid,deadline),120);
    }
    private void waitForExit(LaunchPlan plan,int oldPid,long deadline) {
        if (!resumed || isFinishing() || isDestroyed()) { switching=false; return; }
        int pid=GameSession.pid(this);
        if (pid==0) { switching=false; startFresh(plan); return; }
        if ((pid>0 && pid!=oldPid) || android.os.SystemClock.elapsedRealtime()>=deadline) {
            switching=false;
            launchError("Game did not exit or session changed. Check Recents before retrying.");
            return;
        }
        getWindow().getDecorView().postDelayed(()->waitForExit(plan,oldPid,deadline),120);
    }
    private void startFresh(LaunchPlan plan) {
        if(exclusiveAttempt!=null)return;
        switching=true;
        java.util.concurrent.atomic.AtomicBoolean attempt=new java.util.concurrent.atomic.AtomicBoolean();
        exclusiveAttempt=attempt;
        getWindow().getDecorView().postDelayed(()->{
            if(exclusiveAttempt==attempt){attempt.set(true);exclusiveAttempt=null;switching=false;
                if(resumed&&!isDestroyed())launchError("Session coordinator timed out; launch cancelled");}
        },25000);
        new Thread(()->{
            try {
                SessionLeaseClient.Reservation reservation=SessionLeaseClient.acquire(getApplicationContext(),plan.request,attempt);
                runOnUiThread(()->{
                    if(exclusiveAttempt!=attempt||attempt.get()||!resumed||isDestroyed()||isFinishing()){
                        reservation.close();if(exclusiveAttempt==attempt){exclusiveAttempt=null;switching=false;}return;
                    }
                    exclusiveAttempt=null;
                    exclusiveReservation=reservation;
                    startFreshLeased(plan);
                });
            }catch(Exception error){runOnUiThread(()->{
                if(exclusiveAttempt!=attempt)return;
                exclusiveAttempt=null;switching=false;
                if(!attempt.get()&&resumed&&!isDestroyed())launchError(error.getMessage());
            });}
        },"ExclusiveGameLease").start();
    }
    private void startFreshLeased(LaunchPlan plan) {
        try {
            plan.validate();
            if (GameSession.pid(this)!=0) throw new java.io.IOException("A game is already starting.");
            File base=baseConfigDir();
            if(!base.isDirectory()&&!base.mkdirs())throw new java.io.IOException("Cannot create config folder");
            File direct=plan.scoped?null:DirectGameStorage.selected(this,plan.game);
            if (!plan.scoped && direct == null && plan.folder != null) {
                direct = new File(plan.folder);
                if (plan.game == GamePreset.SHADOWWARRIOR) DirectGameStorage.checkReadable(direct);
                else DirectGameStorage.checkWritable(direct);
                DirectGameStorage.bind(this, plan.game, direct);
            } else if (direct != null) {
                if (plan.game == GamePreset.SHADOWWARRIOR) DirectGameStorage.checkReadable(direct);
                else DirectGameStorage.checkWritable(direct);
            }
            if (plan.scoped || plan.game == GamePreset.NBLOOD || plan.game == GamePreset.SHADOWWARRIOR) {
                File profile = plan.profile;
                if (!profile.isDirectory() && !profile.mkdirs())
                    throw new java.io.IOException("Could not create the game profile");
                DirectGameStorage.checkWritable(profile);
            }
            if(plan.scoped){
                SaveFolderSync.prepareScoped(this,plan.game,Uri.parse(plan.scopedUri),plan.profile,
                        plan.game==GamePreset.NBLOOD || plan.addon.id.equals("original"));
                try{android.system.Os.symlink(new File(baseConfigDir(),"GeneralUser GS SoftSynth v1.44.sf2").getAbsolutePath(),
                        new File(plan.profile,"generaluser.sf2").getAbsolutePath());}
                catch(android.system.ErrnoException e){if(e.errno!=android.system.OsConstants.EEXIST)throw e;}
            }
            if((!plan.emergency || plan.game == GamePreset.SHADOWWARRIOR) && !writeRendererConfig(plan.emergency ? RendererMode.CLASSIC : plan.renderer, (plan.scoped||plan.game==GamePreset.SHADOWWARRIOR)?plan.profile:presetConfigDir()))
                throw new java.io.IOException("Could not save renderer settings");
            Intent intent=new Intent(this,GameActivity.class);
            if(exclusiveReservation==null)throw new java.io.IOException("Missing exclusive game reservation");
            exclusiveReservation.addTo(intent);
            intent.putExtra("game_preset",plan.game.id);
            intent.putExtra("session_renderer",plan.renderer.id);
            intent.putExtra(GameSession.SIGNATURE,plan.signature);
            intent.putExtra(GameSession.REQUEST,plan.request);
            intent.putExtra("session_folder",plan.folder == null ? "" : plan.folder);
            intent.putExtra("emergency_start",plan.emergency);
            intent.putExtra("game_arguments",plan.args.clone());
            intent.putExtra("session_debug",plan.debug);
            if(plan.scoped){
                intent.putExtra("saf_tree",plan.scopedUri);
                intent.putExtra("saf_profile",plan.profile.getAbsolutePath());
                java.util.List<String> directories=new java.util.ArrayList<>();
                for(int i=0;i<plan.args.length;i++){
                    String option=plan.args[i];
                    if(option.regionMatches(true,0,"-j",0,2)&&option.length()>2)directories.add(option.substring(2));
                    else if((option.equalsIgnoreCase("-game_dir")||option.equalsIgnoreCase("-j"))&&i+1<plan.args.length)directories.add(plan.args[++i]);
                }
                intent.putExtra("saf_search_dirs",directories.toArray(new String[0]));
            }
            if (plan.game==GamePreset.NBLOOD) {
                intent.putExtra("nblood_data_dir",plan.scoped?"saf://":plan.folder);
                intent.putExtra("nblood_profile_dir",plan.profile.getAbsolutePath());
            }
            if (plan.game == GamePreset.SHADOWWARRIOR)
                intent.putExtra("shadowwarrior_profile_dir", plan.profile.getAbsolutePath());
            if (GameSession.pid(this)!=0) throw new java.io.IOException("Game session changed.");
            DiagnosticApp.phase(plan.request,"Launcher.dispatch renderer="+plan.renderer.id+" argc="+plan.args.length);
            GameSession.recordRequest(this,intent);
            DiagnosticApp.phase(plan.request,"Launcher.pending_committed");
            dispatched=plan;
            switching=true;
            startActivity(intent);
            if(!plan.emergency && !plan.injected){
                if(runningAudioKey!=null && !runningAudioKey.equals(plan.presetKey))
                    sessionEdits.remove(runningAudioKey);
                runningAudioKey=sessionEdits.containsKey(plan.presetKey)?plan.presetKey:null;
            }
            DiagnosticApp.phase(plan.request,"Launcher.startActivity_returned");

        } catch(Exception e) { releaseExclusiveReservation();dispatched=null; switching=false; launchError(e.getMessage()); }
    }

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (!org.libsdl.app.BuildConfig.SAF_EXPERIMENT) {
            presetBackup = new PresetBackup(this);
            touchLayoutBackup = new TouchLayoutBackup(this);
        }
        if (state != null) {backupAccessPending = state.getBoolean("backup_access_pending");pendingSafPick=state.getBundle("pending_saf_pick");}
        if(state!=null && state.containsKey("pending_direct_preset"))pendingDirectPreset=GamePreset.fromId(state.getString("pending_direct_preset"));
        File configDir = new File(getFilesDir(), ".config/eduke32");
        gameData = new File(configDir, "DUKE3D.GRP");
        gameDirMarker = new File(configDir, "android-game-dir.txt");
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT)activateScopedBackup();
        showLauncher();
    }
    private boolean activateScopedBackup() {
        if(ScopedLauncherBackup.selected(this)==null||GameSession.pid(this)!=0)return false;
        boolean changed=false;
        try {
            changed=ScopedLauncherBackup.activate(this);
        }catch(Exception e){launchError(e.getMessage());}
        try {
            changed|=new TouchLayoutBackup(this).migrate();
        }catch(Exception e){launchError(e.getMessage());}
        return changed;
    }
    @Override protected void onSaveInstanceState(Bundle state) {
        super.onSaveInstanceState(state);
        state.putBoolean("backup_access_pending", backupAccessPending);
        if (pendingSafPick != null) state.putBundle("pending_saf_pick", pendingSafPick);
        if(pendingDirectPreset!=null)state.putString("pending_direct_preset",pendingDirectPreset.id);
    }

    private void syncPresetBackup() {
        if (presetBackup == null) {
            if (org.libsdl.app.BuildConfig.SAF_EXPERIMENT && ScopedLauncherBackup.enabled(this)) {
                try {
                    try { ScopedLauncherBackup.savePresets(this); }
                    finally { new TouchLayoutBackup(this).migrate(); }
                }
                catch(Exception error){ if(!backupWarningShown){backupWarningShown=true;Toast.makeText(this,"Scoped backup: "+error.getMessage(),Toast.LENGTH_LONG).show();} }
            }
            return;
        }
        try {
            if(!presetBackup.accessible())return;
            try { presetBackup.autoSave(); }
            finally {
                if(touchLayoutBackup.exists() && !touchLayoutBackup.initialized())touchLayoutBackup.restore();
                else touchLayoutBackup.migrate();
            }
        }
        catch (Exception error) {
            if (!backupWarningShown) {
                backupWarningShown = true;
                Toast.makeText(this, "Could not back up presets: " + error.getMessage(), Toast.LENGTH_LONG).show();
            }
        }
    }

    private void checkPresetBackup() {
        if(!presetBackup.accessible()){
            if(!backupAccessPending && !getPreferences(MODE_PRIVATE).getBoolean("storage_prompted",false)){
                getPreferences(MODE_PRIVATE).edit().putBoolean("storage_prompted",true).apply();
                backupAccessPending=true;
                Toast.makeText(this,"Storage access lets EDuke32 read game folders and restore presets in Documents.",Toast.LENGTH_LONG).show();
                DirectGameStorage.requestAccess(this);
            }
            return;
        }
        boolean refresh=!presetBackup.initialized();
        syncPresetBackup();
        if(refresh && presetBackup.initialized())showLauncher();
    }
    private void showLauncher() {
        syncPresetBackup();
        preset = GamePreset.fromId(getSharedPreferences("launcher_settings", MODE_PRIVATE)
                .getString("game_preset", "duke3d"));
        if (!available(preset)) preset = GamePreset.DUKE3D;
        gameDirMarker = new File(baseConfigDir(), preset.directoryMarker);
        String folder = readGameDir();
        final int background = 0xFF101216;
        final int surface = 0xFF1A222D;
        final int accent = 0xFF0878FF;
        final int textPrimary = 0xFFF4F6F8;
        final int textSecondary = 0xFFADB5C0;
        final int blue = 0xFF70B3FF;
        float density = getResources().getDisplayMetrics().density;
        int pad = (int) (20 * density);

        Window window = getWindow();
        window.setStatusBarColor(android.graphics.Color.TRANSPARENT);
        window.setNavigationBarColor(LauncherSnowView.BANK_BOTTOM_COLOR);
        if(android.os.Build.VERSION.SDK_INT>=29)window.setNavigationBarContrastEnforced(false);
        window.getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
                | (android.os.Build.VERSION.SDK_INT>=26?View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR:0));

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(background);

        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(background);
        scroll.addView(page);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1f));

        ImageView banner = new ImageView(this);
        banner.setAdjustViewBounds(true);
        banner.setScaleType(ImageView.ScaleType.FIT_CENTER);
        if (preset == GamePreset.BLOODCM) {
            File group = folder == null ? null : childIgnoringCase(new File(folder), "BloodCM.grp");
            Bitmap artwork = org.libsdl.app.BuildConfig.SAF_EXPERIMENT?BloodCmArtwork.loadTree(argumentResources(resourceRoot())):BloodCmArtwork.load(group, new File(getCacheDir(), "bloodcm-banner"));
            if (artwork != null) banner.setImageBitmap(artwork);
            else banner.setVisibility(View.GONE);
        } else {
        try (InputStream imageInput = getAssets().open("game.bmp")) {
            Bitmap source = BitmapFactory.decodeStream(imageInput);
            if (source != null) {
                Matrix rotation = new Matrix();
                rotation.postRotate(90f);
                Bitmap rotated = Bitmap.createBitmap(source, 0, 0, source.getWidth(), source.getHeight(), rotation, true);
                Bitmap artwork = LauncherSnowView.withFestiveHat(rotated);
                banner.setImageBitmap(artwork);
                if (artwork != rotated) rotated.recycle();
                if (source != rotated) source.recycle();
            }
        } catch (Exception ignored) { }
        }
        page.addView(banner, new LinearLayout.LayoutParams(-1, -2));

        LinearLayout content = new LinearLayout(this);
        content.setOrientation(LinearLayout.VERTICAL);
        content.setPadding(pad, (int) (15 * density), pad, pad);
        page.addView(content, new LinearLayout.LayoutParams(-1, -2));

        LinearLayout header = new LinearLayout(this);
        header.setGravity(Gravity.CENTER_VERTICAL);
        content.addView(header, new LinearLayout.LayoutParams(-1, -2));
        LinearLayout identity = new LinearLayout(this);
        identity.setOrientation(LinearLayout.VERTICAL);
        header.addView(identity, new LinearLayout.LayoutParams(0, -2, 1f));

        TextView title = new TextView(this);
        title.setText(preset == GamePreset.BLOODCM ? "BloodCM" : "EDuke32");
        title.setTextSize(27);
        title.setTextColor(textPrimary);
        title.setTypeface(null, android.graphics.Typeface.BOLD);
        identity.addView(title, new LinearLayout.LayoutParams(-1, -2));

        TextView appVersion = new TextView(this);
        String versionName;
        try {
            versionName = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
        } catch (Exception ignored) {
            versionName = "unknown";
        }
        appVersion.setText("Android port · v" + versionName + (org.libsdl.app.BuildConfig.DEBUG ? " · DEBUG" : " · RELEASE"));
        appVersion.setTextSize(12);
        appVersion.setTextColor(textSecondary);
        identity.addView(appVersion, new LinearLayout.LayoutParams(-1, -2));

        android.widget.ImageButton telegram = new android.widget.ImageButton(this);
        android.util.TypedValue feedback = new android.util.TypedValue();
        if (getTheme().resolveAttribute(android.R.attr.selectableItemBackgroundBorderless, feedback, true))
            telegram.setBackgroundResource(feedback.resourceId);
        telegram.setImageResource(org.libsdl.app.R.drawable.ic_launcher_settings);
        telegram.setScaleType(ImageView.ScaleType.CENTER);
        telegram.setContentDescription("Launcher settings");
        telegram.setOnClickListener(view -> openLauncherSettings());
        int telegramTarget = (int) Math.ceil(48 * density);
        header.addView(telegram, new LinearLayout.LayoutParams(telegramTarget, telegramTarget));


        String missingData = missingStandaloneData(preset, folder);
        boolean gameReady = preset == GamePreset.REDNECK || preset == GamePreset.EXHUMED || preset == GamePreset.NBLOOD
                || preset == GamePreset.SHADOWWARRIOR
                ? folder != null && missingData == null
                : preset == GamePreset.BLOODCM
                ? folder != null && isBloodCmFolder(new File(folder)) : gameData.isFile() || folder != null;
        if (org.libsdl.app.BuildConfig.SAF_EXPERIMENT) gameReady = hasScopedGrant(safPref("saf_tree"));
        TextView status = new TextView(this);
        status.setText(gameReady ? "✓  Game data ready · "
                + preset.title
                : preset == GamePreset.BLOODCM ? "Choose the BloodCM folder in Game folder & mods"
                : folder != null && missingData != null ? "Missing game data: " + missingData
                : "Select game data to get started");
        status.setTextSize(14);
        File directFolder=org.libsdl.app.BuildConfig.SAF_EXPERIMENT ? null : DirectGameStorage.selected(this,preset);
        if(directFolder!=null)status.append((preset == GamePreset.SHADOWWARRIOR ? "\nData folder: " : "\nRead/write folder: ")
                + directFolder.getAbsolutePath());
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT && !safPref("saf_tree").isEmpty())
            status.append((gameReady?"\nGame folder: ":"\nAccess required to saved folder: ")+safFolderLabel("saf_tree"));
        status.setTextColor(gameReady ? 0xFFB7C4D3 : textSecondary);
        status.setPadding(0, (int) (5 * density), 0, (int) (9 * density));
        content.addView(status, new LinearLayout.LayoutParams(-1, -2));
        if (gameReady && preset == GamePreset.DUKE3D && !org.libsdl.app.BuildConfig.SAF_EXPERIMENT) {
            final CharSequence folderLine = directFolder == null ? "" : "\nRead/write folder: " + directFolder.getAbsolutePath();
            grpVersionWorker.execute(() -> {
                String version = detectGrpVersion(folder);
                runOnUiThread(() -> {
                    if (status.isAttachedToWindow())
                        status.setText("✓  Game data ready · " + version + folderLine);
                });
            });
        }

        addLauncherAction(content, "GAME", "Game preset", preset.title, () -> choosePreset(), surface, textPrimary, textSecondary, blue, density);
        addLauncherAction(content, "MOD", preset == GamePreset.SHADOWWARRIOR ? "Game folder" : "Game folder & mods",
                preset == GamePreset.SHADOWWARRIOR ? "Select or import your SW.GRP and optional SW.RTS"
                        : preset == GamePreset.BLOODCM ? "Select the folder containing BloodCM.grp and blcons"
                        : "Manage game files and custom content",
                () -> {
                    if (preset == GamePreset.SHADOWWARRIOR && !org.libsdl.app.BuildConfig.SAF_EXPERIMENT)
                        showLauncherChoices("Shadow Warrior data", new String[]{"Use existing folder", "Import a copy"},
                                -1, which -> { if (which == 0) chooseGameFolder(); else chooseImportedFolder(); });
                    else chooseGameFolder();
                }, surface, textPrimary, textSecondary, blue, density);
        java.util.List<AddonCatalog.Choice> additions=findAddons();
        if(additions.size()>1) {
            AddonCatalog.Choice chosen=AddonCatalog.selected(additions,getSharedPreferences("launcher_settings",MODE_PRIVATE).getString(addonKey(),"original"));
            addLauncherAction(content,"ADD",preset==GamePreset.NBLOOD?"Campaign (INI)":"Add-on",preset==GamePreset.NBLOOD&&chosen.id.equals("original")?"Original game (BLOOD.INI)":chosen.title,this::chooseAddon,surface,textPrimary,textSecondary,blue,density);
        }
        addLauncherAction(content,"BAT","Launch Arguments","Edit, load or save BAT",this::chooseBatch,surface,textPrimary,textSecondary,blue,density);
        addLauncherAction(content, "LOG", "Send log", "Share engine, Android and crash diagnostics", () -> shareLog(), surface, textPrimary, textSecondary, blue, density);

        android.content.SharedPreferences launcherSettings =
                getSharedPreferences("launcher_settings", MODE_PRIVATE);
        LinearLayout rendererCard = new LinearLayout(this);
        rendererCard.setOrientation(LinearLayout.HORIZONTAL);
        rendererCard.setGravity(Gravity.CENTER_VERTICAL);
        int rendererInset = (int) (14 * density);
        rendererCard.setPadding(rendererInset, (int) (11 * density), rendererInset, (int) (11 * density));
        GradientDrawable rendererShape = new GradientDrawable();
        rendererShape.setColor(surface);
        rendererShape.setCornerRadius(16 * density);
        rendererCard.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22FFFFFF), rendererShape, null));
        rendererCard.setClickable(true);
        rendererCard.setFocusable(true);

        LinearLayout rendererCopy = new LinearLayout(this);
        rendererCopy.setOrientation(LinearLayout.VERTICAL);
        TextView rendererTitle = new TextView(this);
        rendererTitle.setText("Renderer");
        rendererTitle.setTextSize(15);
        rendererTitle.setTypeface(android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL));
        rendererTitle.setTextColor(textPrimary);
        rendererCopy.addView(rendererTitle, new LinearLayout.LayoutParams(-1, -2));
        TextView rendererSubtitle = new TextView(this);
        rendererSubtitle.setTextSize(12);
        rendererSubtitle.setTextColor(textSecondary);
        rendererCopy.addView(rendererSubtitle, new LinearLayout.LayoutParams(-1, -2));
        rendererCard.addView(rendererCopy, new LinearLayout.LayoutParams(0, -2, 1f));

        RendererMode currentRenderer=selectedRenderer();
        rendererSubtitle.setText(currentRenderer.title+" - "+currentRenderer.description);
        TextView rendererArrow=new TextView(this);
        rendererArrow.setText("Select");rendererArrow.setTextColor(blue);rendererArrow.setTextSize(14);
        rendererCard.addView(rendererArrow,new LinearLayout.LayoutParams(-2,-2));
        rendererCard.setContentDescription("Select renderer");
        rendererCard.setOnClickListener(view->{
            RendererMode[] modes=preset == GamePreset.SHADOWWARRIOR
                    ? new RendererMode[] {RendererMode.CLASSIC, RendererMode.POLYMOST, RendererMode.POLYMER} : RendererMode.values();
            String[] labels=new String[modes.length];
            for(int i=0;i<modes.length;i++)labels[i]=modes[i].title;
            showLauncherChoices("Renderer", labels, java.util.Arrays.asList(modes).indexOf(selectedRenderer()), which -> {
                        RendererMode chosen=modes[which];
                        launcherSettings.edit().putString(preset.rendererKey+"_mode",chosen.id).apply();
                        syncPresetBackup();
                        rendererSubtitle.setText(chosen.title+" - "+chosen.description);
                    });
        });
        LinearLayout.LayoutParams rendererParams = new LinearLayout.LayoutParams(-1, -2);
        rendererParams.topMargin = (int) (10 * density);
        content.addView(rendererCard, rendererParams);
        LinearLayout fireCard=new LinearLayout(this);
        fireCard.setGravity(Gravity.CENTER_VERTICAL);
        fireCard.setPadding(rendererInset,(int)(12*density),rendererInset,(int)(12*density));
        GradientDrawable fireShape=new GradientDrawable();
        fireShape.setColor(surface); fireShape.setCornerRadius(16*density);
        fireCard.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22FFFFFF),fireShape,null));
        LinearLayout fireCopy=new LinearLayout(this); fireCopy.setOrientation(LinearLayout.VERTICAL);
        TextView fireTitle=new TextView(this); fireTitle.setText("Volume + to fire");
        fireTitle.setTextColor(textPrimary); fireTitle.setTextSize(15);
        fireTitle.setTypeface(android.graphics.Typeface.create("sans-serif-medium",0));
        fireCopy.addView(fireTitle);
        TextView fireHint=new TextView(this); fireHint.setText("Hold to shoot · gameplay only");
        fireHint.setTextColor(textSecondary); fireHint.setTextSize(12); fireCopy.addView(fireHint);
        fireCard.addView(fireCopy,new LinearLayout.LayoutParams(0,-2,1));
        ToggleSwitch fireToggle=new ToggleSwitch(this);
        fireToggle.setContentDescription("Volume up button fires in gameplay");
        fireToggle.setChecked(launcherSettings.getBoolean("volume_up_fire",false));
        fireToggle.setOnCheckedChangeListener((button,checked)->launcherSettings.edit().putBoolean("volume_up_fire",checked).apply());
        fireCard.addView(fireToggle);
        fireCard.setOnClickListener(view->fireToggle.setChecked(!fireToggle.isChecked()));
        LinearLayout.LayoutParams fireParams=new LinearLayout.LayoutParams(-1,-2);
        fireParams.topMargin=(int)(10*density); content.addView(fireCard,fireParams);


        LinearLayout footer = new LinearLayout(this);
        footer.setOrientation(LinearLayout.VERTICAL);
        footer.setPadding(pad, (int) (10 * density), pad, (int) (12 * density));
        footer.setBackgroundColor(background);
        Button launch = new Button(this);
        launch.setText("▶   Launch " + preset.title);
        launch.setEnabled(gameReady);
        launch.setOnClickListener(view -> launchPreset(selectedRenderer()));
        styleLauncherButton(launch, accent, textPrimary, density);
        footer.addView(launch, new LinearLayout.LayoutParams(-1, (int) (58 * density)));
        FrameLayout footerStack = new FrameLayout(this);
        footerStack.addView(footer, new FrameLayout.LayoutParams(-1, -2));
        int snowbankHeight = Math.round(16f * density);
        footerStack.addView(LauncherSnowView.snowbank(this),
                new FrameLayout.LayoutParams(-1, snowbankHeight, Gravity.BOTTOM));
        root.addView(footerStack, new LinearLayout.LayoutParams(-1, -2));
        if (launcherSnow != null) launcherSnow.setRunning(false);
        FrameLayout stack = new FrameLayout(this);
        stack.addView(root, new FrameLayout.LayoutParams(-1, -1));
        launcherSnow = new LauncherSnowView(this);
        stack.addView(launcherSnow, new FrameLayout.LayoutParams(-1, -1));
        launcherSnow.setRunning(resumed);
        // Actual Dialog windows render above this activity, not inside it.
        setContentView(stack);
    }

    private void openLauncherSettings() {
        LinearLayout panel=presetDialogContent("Launcher settings");
        android.app.Dialog dialog=showPresetDialog(panel);
        LinearLayout tg=(LinearLayout)presetAction(panel,"TG","Telegram","@duke3dandroid",()->{dialog.dismiss();openTelegram();});
        View old=tg.getChildAt(0);
        android.widget.ImageView logo=new android.widget.ImageView(this);
        logo.setImageResource(org.libsdl.app.R.drawable.ic_telegram_plane);
        logo.setScaleType(ImageView.ScaleType.CENTER_INSIDE);
        logo.setContentDescription("Telegram");
        android.view.ViewGroup.LayoutParams logoParams=old.getLayoutParams();
        tg.removeViewAt(0);tg.addView(logo,0,logoParams);
        presetAction(panel,"i","About","EDuke32 Android",()->{
            dialog.dismiss();
            try {
                android.content.pm.PackageInfo p=getPackageManager().getPackageInfo(getPackageName(),0);
                batchDialog().setTitle("About EDuke32 Android").setMessage("Version "+p.versionName+" (build "+p.versionCode+")\n"+
                    (org.libsdl.app.BuildConfig.SAF_EXPERIMENT?"Experimental SAF Debug":org.libsdl.app.BuildConfig.DEBUG?"Debug":"Release")+
                    "\nBuild Engine game port. Original game data is not included.")
                    .setPositiveButton("OK",null).show();
            }catch(Exception e){launchError(e.getMessage());}
        });
        presetAction(panel,"UP","Updates","Official stable releases",()->{
            dialog.dismiss();
            batchDialog().setTitle("Updates").setMessage(
                "Open official GitHub Releases to check the latest stable build. "+
                (org.libsdl.app.BuildConfig.SAF_EXPERIMENT?"This experimental package is separate from Release. ":"")+
                "No automatic download or installation.")
                .setNegativeButton("Cancel",null).setPositiveButton("Open releases",(d,w)->{
                    try{startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse("https://github.com/ivanitos-x/eduke32-android/releases/latest")));}
                    catch(Exception e){launchError(e.getMessage());}
                }).show();
        });
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
            presetAction(panel,"BAK","Select backup folder",
                ScopedLauncherBackup.selected(this)==null?"Not granted":"Documents/EDuke32",
                ()->{dialog.dismiss();openScopedBackupSettings();});
            if(ScopedLauncherBackup.enabled(this))
                presetAction(panel,"SYNC","Use shared presets and layout","One-time migration",
                    ()->{dialog.dismiss();offerSharedMigration();});
        }
    }
    private void offerSharedMigration(){
        try{
            if(ScopedLauncherBackup.pendingMerge(this)){
                batchDialog().setTitle("Recover interrupted preset merge?")
                    .setMessage("Finish the previous verified shared document transaction. Local and existing shared presets are retained.")
                    .setNegativeButton("Keep current",null)
                    .setPositiveButton("Recover merge",(d,w)->{
                        try{ScopedLauncherBackup.recoverMigrationMerge(this);offerSharedMigration();}
                        catch(Exception error){launchError(error.getMessage());}
                    }).show();return;
            }
            final TouchLayoutBackup layout=new TouchLayoutBackup(this);
            final ScopedLauncherBackup.MigrationSelection choice=
                    ScopedLauncherBackup.previewMigration(this,layout.migrationSnapshot());
            final boolean merge=choice.added>0;
            batchDialog().setTitle(merge?"Merge missing presets?":"Use shared data?")
                .setMessage((merge?"Add "+choice.added+" local preset(s) to the shared set ("+choice.presetsCount+" total). "+
                        (choice.conflicts>0?choice.conflicts+" conflicting variant(s) will keep both versions, with local versions labelled (local copy). ":"")+
                        "Shared settings and touch layout stay unchanged. ":"Shared data contains "+choice.presetsCount+" custom presets and a touch layout. ")+
                        "A verified private migration safety copy preserves this package's previous data. "+
                        "Old backup documents, game saves and CFG files are not changed."+
                        (choice.interrupted?" A previously interrupted migration can be finished here.":""))
                .setNegativeButton("Keep current",null)
                .setPositiveButton("Use shared data",(d,w)->{
                    try{
                        ScopedLauncherBackup.adoptMigration(this,layout.migrationSnapshot(),choice);
                        Toast.makeText(this,"Shared presets and layout adopted. Previous local data retained.",Toast.LENGTH_LONG).show();
                        showLauncher();
                    }catch(Exception error){launchError(error.getMessage());}
                }).show();
        }catch(Exception error){launchError(error.getMessage());}
    }
    private void openScopedBackupSettings() {
        Intent picker=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        picker.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_WRITE_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        if(android.os.Build.VERSION.SDK_INT>=26) {
            Uri initial=ScopedLauncherBackup.selected(this);
            picker.putExtra(DocumentsContract.EXTRA_INITIAL_URI,initial==null
                ?DocumentsContract.buildDocumentUri("com.android.externalstorage.documents","primary:Documents"):initial);
        }
        startActivityForResult(picker,PICK_SAF_BACKUP);
    }
    private void openTelegram() {
        android.net.Uri link = android.net.Uri.parse("tg://resolve?domain=duke3dandroid");
        Intent view = new Intent(Intent.ACTION_VIEW, link);
        try {
            startActivity(view);
        } catch (android.content.ActivityNotFoundException unavailable) {
            Intent browser = new Intent(Intent.ACTION_VIEW, Uri.parse("https://telegram.me/duke3dandroid"));
            try {
                startActivity(browser);
            } catch (android.content.ActivityNotFoundException noBrowser) {
                Toast.makeText(this, "No app can open the Telegram link", Toast.LENGTH_SHORT).show();
            }
        }
    }

    private boolean writeRendererConfig(RendererMode renderer,File configDir) {
        if (!configDir.isDirectory() && !configDir.mkdirs()) return false;
        File configFile = new File(configDir, preset.configName);
        String config = "";
        try (FileInputStream input = new FileInputStream(configFile)) {
            if(configFile.length()>8*1024*1024)return false;
            byte[] data = new byte[(int) configFile.length()];
            new java.io.DataInputStream(input).readFully(data);
            config = new String(data, StandardCharsets.UTF_8);
        } catch (java.io.FileNotFoundException ignored) {
        } catch (Exception error) {
            return false;
        }
        if (preset == GamePreset.BLOODCM) {
            config = RendererConfig.setConfigValue(config, "Setup", "ForceSetup", "0");
            if(DirectGameStorage.selected(this,preset)==null)config = RendererConfig.setConfigValue(config, "Setup", "NoAutoLoad", "1");
            File bindings = new File(configDir, "bloodcm-android_settings.cfg");
            if (bindings.isFile() && bindings.length() < 1024*1024) {
                try {
                    byte[] bytes=new byte[(int)bindings.length()];
                    try (java.io.DataInputStream input=new java.io.DataInputStream(new FileInputStream(bindings))) { input.readFully(bytes); }
                    String saved=new String(bytes,StandardCharsets.UTF_8);
                    String oldBank=new File(baseConfigDir(), "GeneralUser GS SoftSynth v1.44.sf2").getAbsolutePath();
                    String updated=saved.replace("mus_sf2_bank \""+oldBank+"\"", "mus_sf2_bank \"generaluser.sf2\"");
                    if (!saved.equals(updated)) try (FileOutputStream output=new FileOutputStream(bindings)) { output.write(updated.getBytes(StandardCharsets.UTF_8)); }
                } catch (Exception error) { return false; }
            }
            if (!bindings.exists()) {
                try (FileOutputStream output = new FileOutputStream(bindings)) {
                    String bank = "generaluser.sf2";
                    output.write(("mus_device 4\nmus_sf2_bank \"" + bank + "\"\n").getBytes(StandardCharsets.UTF_8));
                } catch (Exception error) { return false; }
            }
        }

        config = RendererConfig.setConfigValue(config, "Screen Setup", "Polymer", renderer.polymer ? "1" : "0");
        config = RendererConfig.setConfigValue(config, "Screen Setup", "ScreenBPP", Integer.toString(renderer.colorDepth));

        File stagedConfig=new File(configDir,preset.configName+".tmp");
        try (FileOutputStream output = new FileOutputStream(stagedConfig)) {
            output.write(config.getBytes(StandardCharsets.UTF_8));
            output.getFD().sync();
        } catch (Exception error) {
            return false;
        }
        return stagedConfig.renameTo(configFile);
    }

    private static String[] requiredData(GamePreset preset) {
        String[] required;
        if (preset == GamePreset.REDNECK) required = new String[] {"REDNECK.GRP"};
        else if (preset == GamePreset.EXHUMED) required = new String[] {"STUFF.DAT", "DEMO.VCR", "BOOK.MOV"};
        else if (preset == GamePreset.SHADOWWARRIOR) required = new String[] {"SW.GRP"};
        else if (preset == GamePreset.NBLOOD) {
            required = new String[24];
            String[] core = {"BLOOD.INI", "BLOOD.RFF", "GUI.RFF", "SOUNDS.RFF", "SURFACE.DAT", "VOXEL.DAT"};
            System.arraycopy(core, 0, required, 0, core.length);
            for (int i = 0; i < 18; i++) required[core.length + i] = String.format(Locale.ROOT, "TILES%03d.ART", i);
        }
        else if(preset==GamePreset.BLOODCM)required=new String[]{"BloodCM.grp","blcons/bloodcm.con"};
        else required=new String[]{"DUKE3D.GRP"};
        return required;
    }
    private static String missingStandaloneData(GamePreset preset,String folder){
        if(preset==GamePreset.DUKE3D||preset==GamePreset.BLOODCM)return null;
        String[] required=requiredData(preset);
        File[] files = folder == null ? null : new File(folder).listFiles();
        java.util.Set<String> available = new java.util.HashSet<>();
        if (files != null) for (File file : files) {
            if (file.isFile() && file.canRead() && file.length() > 0)
                available.add(file.getName().toUpperCase(Locale.ROOT));
        }
        java.util.List<String> missing = new java.util.ArrayList<>();
        for (String name : required) if (!available.contains(name)) missing.add(name);
        return missing.isEmpty() ? null : android.text.TextUtils.join(", ", missing);
    }

    private static final java.util.concurrent.ExecutorService grpVersionWorker =
            java.util.concurrent.Executors.newSingleThreadExecutor();
    private static File cachedGrp;
    private static android.system.StructStat cachedGrpStat;
    private static long cachedGrpModified, cachedGrpCrc;

    private static boolean sameGrp(android.system.StructStat first, android.system.StructStat second) {
        return first != null && second != null && first.st_dev == second.st_dev
                && first.st_ino == second.st_ino && first.st_size == second.st_size
                && first.st_mtime == second.st_mtime && first.st_ctime == second.st_ctime;
    }

    private String detectGrpVersion(String selectedFolder) {
        File grp = null;
        if (selectedFolder != null) {
            File directory = new File(selectedFolder);
            File[] groups = directory.listFiles((parent, name) -> name.toLowerCase(Locale.ROOT).endsWith(".grp"));
            if (groups != null) {
                for (File candidate : groups) {
                    if (candidate.getName().equalsIgnoreCase("DUKE3D.GRP") && candidate.length() > 1024) {
                        grp = candidate;
                        break;
                    }
                }
                if (grp == null) {
                    for (File candidate : groups) {
                        if (candidate.getName().equalsIgnoreCase("REDNECK.GRP")
                                && candidate.length() == 191798609L) {
                            grp = candidate;
                            break;
                        }
                    }
                }
            }
        }
        if (grp == null && gameData.isFile()) grp = gameData;
        if (grp == null || !grp.isFile()) return "Loose game files";

        long size;
        long checksum;
        try {
            android.system.StructStat before = android.system.Os.stat(grp.getPath());
            long modified = grp.lastModified();
            size = before.st_size;
            if (grp.equals(cachedGrp) && modified == cachedGrpModified && sameGrp(before, cachedGrpStat)) {
                checksum = cachedGrpCrc;
            } else {
                CRC32 crc = new CRC32();
                try (InputStream input = new FileInputStream(grp)) {
                    byte[] buffer = new byte[64 * 1024];
                    int count;
                    while ((count = input.read(buffer)) != -1) crc.update(buffer, 0, count);
                }
                if (modified != grp.lastModified() || !sameGrp(before, android.system.Os.stat(grp.getPath())))
                    return "GRP version unknown";
                checksum = crc.getValue();
                cachedGrp = grp;
                cachedGrpStat = before;
                cachedGrpModified = modified;
                cachedGrpCrc = checksum;
            }
        } catch (java.io.IOException | android.system.ErrnoException ignored) {
            return "GRP version unknown";
        }
        // Archive signature from Rednukem's group scanner.
        if (isGrpVersion(checksum, size, 0x958018C6L, 191798609L))
            return "Redneck Rampage: Rides Again (engine support pending)";
        if (isGrpVersion(checksum, size, 0x02F18900L, 9690241L)
                || isGrpVersion(checksum, size, 0xA28AA589L, 10429258L)
                || isGrpVersion(checksum, size, 0x912E1E8DL, 10442980L)
                || isGrpVersion(checksum, size, 0x983AD923L, 11035779L)
                || isGrpVersion(checksum, size, 0xC5F71561L, 10444391L)
                || isGrpVersion(checksum, size, 0x73A15EE7L, 10628573L))
            return "Shareware";
        if (isGrpVersion(checksum, size, 0xBBC9CE44L, 26524524L)) return "v1.3D";
        if (isGrpVersion(checksum, size, 0xAA4F6A40L, 26385383L)) return "v1.3D (Korean)";
        if (isGrpVersion(checksum, size, 0xFD3DCFF1L, 44356548L)) return "Atomic Edition";
        if (isGrpVersion(checksum, size, 0x982AFE4AL, 44356548L)) return "Atomic Edition (WT)";
        if (isGrpVersion(checksum, size, 0xF514A6ACL, 44348015L)) return "Plutonium Pak";
        return "GRP version unknown";
    }

    private boolean isGrpVersion(long actualCrc, long actualSize, long expectedCrc, long expectedSize) {
        return actualCrc == expectedCrc && actualSize == expectedSize;
    }

    private void showLauncherChoices(String title, String[] choices, int selected,
                                     java.util.function.IntConsumer onSelect) {
        android.app.Dialog dialog = new android.app.Dialog(this);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        float density = getResources().getDisplayMetrics().density;
        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        int padding = Math.round(18 * density);
        panel.setPadding(padding, padding, padding, padding);
        GradientDrawable background = new GradientDrawable();
        background.setColor(0xFF121923);
        background.setCornerRadius(20 * density);
        panel.setBackground(background);
        TextView heading = new TextView(this);
        heading.setText(title);
        heading.setTextColor(0xFFF0F6FF);
        heading.setTextSize(22);
        panel.addView(heading);
        for (int i = 0; i < choices.length; i++) {
            final int index = i;
            addLauncherAction(panel, i == selected ? "*" : ">", choices[i],
                    i == selected ? "Selected" : "", () -> {
                        dialog.dismiss();
                        onSelect.accept(index);
                    }, 0xFF212B3C, 0xFFF0F6FF, 0xFFB2BDCD, 0xFF74AFFF, density);
        }
        ScrollView scroll = new ScrollView(this);
        scroll.addView(panel);
        dialog.setContentView(scroll);
        dialog.show();
        Window window = dialog.getWindow();
        if (window != null) {
            window.setBackgroundDrawableResource(android.R.color.transparent);
            window.setLayout(Math.min(getResources().getDisplayMetrics().widthPixels - padding * 2,
                    Math.round(520 * density)), android.view.ViewGroup.LayoutParams.WRAP_CONTENT);
        }
    }

    private View addLauncherAction(LinearLayout parent, String icon, String titleText, String subtitleText,
                                  Runnable action, int surface, int textPrimary, int textSecondary, int blue, float density) {
        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.HORIZONTAL);
        card.setGravity(Gravity.CENTER_VERTICAL);
        int horizontal = (int) (13 * density);
        card.setPadding(horizontal, (int) (10 * density), horizontal, (int) (10 * density));
        GradientDrawable cardShape = new GradientDrawable();
        cardShape.setColor(surface);
        cardShape.setCornerRadius(15 * density);
        card.setBackground(new RippleDrawable(ColorStateList.valueOf(0x22FFFFFF), cardShape, null));
        card.setClickable(true);
        card.setFocusable(true);
        card.setOnClickListener(view -> action.run());

        TextView iconView = new TextView(this);
        iconView.setText(icon);
        iconView.setTextColor(blue);
        iconView.setTextSize(13);
        iconView.setTypeface(android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL));
        iconView.setGravity(Gravity.CENTER);
        GradientDrawable iconShape = new GradientDrawable();
        iconShape.setColor(0xFF102A48);
        iconShape.setShape(GradientDrawable.OVAL);
        iconView.setBackground(iconShape);
        card.addView(iconView, new LinearLayout.LayoutParams((int) (48 * density), (int) (48 * density)));

        LinearLayout labels = new LinearLayout(this);
        labels.setOrientation(LinearLayout.VERTICAL);
        labels.setPadding((int) (14 * density), 0, (int) (7 * density), 0);
        TextView title = new TextView(this);
        title.setText(titleText);
        title.setTextColor(textPrimary);
        title.setTextSize(15);
        title.setTypeface(android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL));
        labels.addView(title, new LinearLayout.LayoutParams(-1, -2));
        TextView subtitle = new TextView(this);
        subtitle.setText(subtitleText);
        subtitle.setTextColor(textSecondary);
        subtitle.setTextSize(12);
        LinearLayout.LayoutParams subtitleParams = new LinearLayout.LayoutParams(-1, -2);
        subtitleParams.topMargin = (int) (3 * density);
        labels.addView(subtitle, subtitleParams);
        card.addView(labels, new LinearLayout.LayoutParams(0, -2, 1f));

        TextView arrow = new TextView(this);
        arrow.setText("›");
        arrow.setTextColor(textSecondary);
        arrow.setTextSize(28);
        arrow.setGravity(Gravity.CENTER);
        card.addView(arrow, new LinearLayout.LayoutParams((int) (24 * density), -2));

        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(-1, -2);
        params.topMargin = (int) (5 * density);
        params.bottomMargin = (int) (5 * density);
        parent.addView(card, params);
        return card;
    }

    private void styleLauncherButton(Button button, int color, int textColor, float density) {
        button.setAllCaps(false);
        button.setTextSize(16);
        button.setTypeface(android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL));
        button.setTextColor(textColor);
        button.setPadding((int) (18 * density), 0, (int) (18 * density), 0);
        button.setElevation(0f);
        button.setStateListAnimator(null);
        button.setAlpha(button.isEnabled() ? 1f : 0.45f);
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(color);
        shape.setCornerRadius(15 * density);
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(0x33FFFFFF), shape, null));
    }
    private void confirmResetConfig() {
        boolean resetSharedSW = org.libsdl.app.BuildConfig.SAF_EXPERIMENT && preset == GamePreset.SHADOWWARRIOR;
        batchDialog()
                .setTitle("Reset game config?")
                .setMessage(resetSharedSW ? "This resets the shared settings and key bindings for all Shadow Warrior campaigns."
                        : "This removes settings and key bindings for the selected game preset. Your game files and touch-control layout stay intact.")
                .setNegativeButton("Cancel", null)
                .setPositiveButton("Reset", (dialog, which) -> {

                    File configDir = presetConfigDir();
                    boolean removed = false;
                    if (resetSharedSW) {
                        if (GameSession.pid(this) != 0) {
                            Toast.makeText(this, "Exit the game before resetting settings", Toast.LENGTH_LONG).show();
                            return;
                        }
                        android.util.AtomicFile shared = new android.util.AtomicFile(new File(baseConfigDir(), "voidsw-user.cfg"));
                        FileOutputStream out = null;
                        try {
                            out = shared.startWrite();
                            out.write("[Android]\nResetUserPreferences = 1\n".getBytes(StandardCharsets.UTF_8));
                            out.getFD().sync();
                            shared.finishWrite(out);
                            removed = true;
                        } catch (java.io.IOException failure) {
                            if (out != null) shared.failWrite(out);
                            launchError("Could not reset shared Shadow Warrior settings");
                            return;
                        }
                    }
                    for (String name : preset.resetFiles())
                        removed |= new File(configDir, name).delete();
                    Toast.makeText(this, removed ? "Game config reset" : "No saved game config found",
                            Toast.LENGTH_LONG).show();
                })
                .show();
    }

    private boolean exportingLog;
    private void shareLog() {
        if (exportingLog) return;
        exportingLog = true;
        new Thread(() -> {
            try {
                DiagnosticApp.export(getApplicationContext());
                runOnUiThread(() -> {
                    exportingLog = false;
                    if (!isFinishing() && !isDestroyed()) shareExportedLog();
                });
            } catch (Exception error) {
                runOnUiThread(() -> {
                    exportingLog = false;
                    if (!isFinishing() && !isDestroyed())
                        Toast.makeText(this, "Could not read log: " + error.getMessage(), Toast.LENGTH_LONG).show();
                });
            }
        }, "share-game-log").start();
    }

    private void shareExportedLog() {
        try {
            Uri attachment = Uri.parse("content://" + getPackageName() + ".logprovider/eduke32-runtime.txt");

            Intent send = new Intent(Intent.ACTION_SEND);
            send.setType("text/plain");
            send.putExtra(Intent.EXTRA_SUBJECT, "EDuke32 Android log");
            send.putExtra(Intent.EXTRA_TEXT, "EDuke32 Android runtime log attached as eduke32-runtime.txt");
            send.putExtra(Intent.EXTRA_STREAM, attachment);
            send.setClipData(ClipData.newUri(getContentResolver(), "EDuke32 runtime log", attachment));
            send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
            startActivity(Intent.createChooser(send, "Send EDuke32 log"));
        } catch (Exception error) {
            Toast.makeText(this, "Could not read log: " + error.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    private static final int PICK_SAF_FOLDER = 1099, PICK_SAF_MOD=1098, PICK_SAF_BACKUP=1097, PICK_SAF_CUSTOM=1096;
    // Keep picker ownership across recreation. Same-game custom presets share the
    // live tree and BAT preferences, so a GamePreset alone cannot identify the caller.
    private Bundle pendingSafPick;
    private android.app.Dialog pendingSafDialog;

    private void startSafPick(Intent picker, int code, String target, String expectedUri) {
        android.content.SharedPreferences prefs = getSharedPreferences("launcher_settings", MODE_PRIVATE);
        Bundle owner = new Bundle();
        owner.putInt("code", code);
        owner.putString("game", preset.id);
        owner.putString("active", prefs.getString("active_custom_preset", ""));
        owner.putString("tree", safPrefFor(preset));
        owner.putString("batch", prefs.getString(preset.id+"_batch", ""));
        owner.putString("target", target);
        owner.putString("expected", expectedUri);
        pendingSafPick = owner;
        startActivityForResult(picker, code);
    }

    private boolean currentSafOwner(Bundle owner) {
        android.content.SharedPreferences prefs = getSharedPreferences("launcher_settings", MODE_PRIVATE);
        return preset.id.equals(owner.getString("game"))
                && preset.id.equals(prefs.getString("game_preset", "duke3d"))
                && prefs.getString("active_custom_preset", "").equals(owner.getString("active"))
                && safPrefFor(preset).equals(owner.getString("tree"))
                && prefs.getString(preset.id+"_batch", "").equals(owner.getString("batch"));
    }

    private String safPrefFor(GamePreset game){
        android.content.SharedPreferences settings=getSharedPreferences("launcher_settings",MODE_PRIVATE);
        String key=game.id+"_saf_tree";
        String uri=settings.getString(key,null);
        if(uri==null&&game==GamePreset.DUKE3D){
            uri=getPreferences(MODE_PRIVATE).getString("saf_tree","");
            if(!uri.isEmpty())settings.edit().putString(key,uri).putString(game.id+"_builtin_saf_tree",uri).apply();
        }
        return uri==null?"":uri;
    }
    private String safPref(String key){return key.equals("saf_tree")?safPrefFor(preset):getPreferences(MODE_PRIVATE).getString(key,"");}
    private boolean hasScopedGrant(String value){
        if(value==null||value.isEmpty())return false;
        return SafReadTree.grantFor(this,Uri.parse(value))!=null;
    }
    private String safFolderLabel(String key){
        String value=safPref(key);
        return value.isEmpty()?"Not selected":android.provider.DocumentsContract.getTreeDocumentId(Uri.parse(value));
    }
    private void pickSafFolder(int request){
        Intent picker=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        picker.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_WRITE_URI_PERMISSION|Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        String legacyHint="";
        if(request==PICK_SAF_FOLDER&&safPref("saf_tree").isEmpty()){
            File prior=DirectGameStorage.selected(this,preset);
            if(prior!=null)legacyHint=legacySafUri(prior.getPath());
        }
        if(request==PICK_SAF_FOLDER&&android.os.Build.VERSION.SDK_INT>=26) {
            String existing=safPref("saf_tree");
            if(existing.isEmpty())existing=legacyHint;
            if(!existing.isEmpty())try{
                Uri u=Uri.parse(existing);
                picker.putExtra(DocumentsContract.EXTRA_INITIAL_URI,DocumentsContract.buildDocumentUri(u.getAuthority(),DocumentsContract.getTreeDocumentId(u)));
            }catch(Exception ignored){}
        }
        startSafPick(picker, request, null, legacyHint);
    }
    private void finishSafPick(int code, int result, Intent data) {
        Bundle owner = pendingSafPick;
        if (owner == null || owner.getInt("code") != code) return;
        android.app.Dialog chooser = pendingSafDialog;
        pendingSafPick = null;
        pendingSafDialog = null;
        if (result != RESULT_OK || data == null || data.getData() == null) return;
        try {
            if (!currentSafOwner(owner)) throw new java.io.IOException("Preset changed. Select a game again.");
            Uri actual = data.getData();
            String id = owner.getString("target");
            org.json.JSONObject entry = null;
            if (code == PICK_SAF_CUSTOM) {
                entry = customPresets().getJSONObject(id);
                String expected = presetSafUri(entry);
                if (!expected.equals(owner.getString("expected")) || !SafReadTree.covers(actual, Uri.parse(expected)))
                    throw new java.io.IOException("Select the saved preset folder");
            }
            int flags = data.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION);
            getContentResolver().takePersistableUriPermission(actual, flags);
            if (!hasScopedGrant(actual.toString())) throw new java.io.IOException("Cannot retain folder access");
            if (code == PICK_SAF_CUSTOM) {
                // The original chooser still shows the checkmark from before the permission prompt.
                if (selectCustomPreset(id, entry) && chooser != null) chooser.dismiss();
                return;
            }
            if (code != PICK_SAF_FOLDER) return;
            String previous = owner.getString("tree");
            String legacy=owner.getString("expected","");
            if(previous.isEmpty()&&!legacy.isEmpty()&&SafReadTree.covers(actual,Uri.parse(legacy))
                    &&SafReadTree.covers(Uri.parse(legacy),actual)){
                // The user explicitly granted the exact old folder, not an inferred permission.
                String active=owner.getString("active","");
                org.json.JSONObject legacyEntry=customPresets().optJSONObject(active);
                if(legacyEntry!=null && preset.id.equals(legacyEntry.optString("game")) &&
                        legacy.equals(presetSafUri(legacyEntry)) && owner.getString("batch","").equals(legacyEntry.optString("batch"))){
                    if(selectCustomPreset(active,legacyEntry)&&chooser!=null)chooser.dismiss();
                    return;
                }
                android.content.SharedPreferences prefs=getSharedPreferences("launcher_settings",MODE_PRIVATE);
                android.content.SharedPreferences.Editor edit=prefs.edit().putString(preset.id+"_saf_tree",legacy)
                        .putString("active_custom_preset","");
                if(active.isEmpty()||legacy.equals(legacySafUri(prefs.getString(preset.id+"_builtin_folder",""))))
                    edit.putString(preset.id+"_builtin_saf_tree",legacy)
                        .putString(preset.id+"_builtin_batch",owner.getString("batch",""));
                edit.apply();showLauncher();return;
            }
            if (previous.isEmpty() || !SafReadTree.covers(actual, Uri.parse(previous))) {
                // Editing a custom selection must not change the built-in folder or its BAT.
                android.content.SharedPreferences prefs = getSharedPreferences("launcher_settings", MODE_PRIVATE);
                boolean builtin = owner.getString("active").isEmpty()
                        && previous.equals(prefs.getString(preset.id+"_builtin_saf_tree", previous));
                android.content.SharedPreferences.Editor edit = prefs.edit()
                        .putString(preset.id+"_saf_tree", actual.toString())
                        .putString("active_custom_preset", "").remove(preset.id+"_batch");
                if (builtin) edit.putString(preset.id+"_builtin_saf_tree", actual.toString())
                        .putString(preset.id+"_builtin_batch", "");
                edit.apply();
            }
            showLauncher();
        } catch (Exception error) { launchError(error.getMessage()); }
    }

    private SafReadTree safTree(String key){
        String value=safPref(key);
        return !hasScopedGrant(value)?null:new SafReadTree(this,Uri.parse(value));
    }
    private File scopedProfile(GamePreset game,String uri){
        // Each selected tree has its own writable settings, saves and cache.
        return new File(baseConfigDir(),"saf-profiles/"+game.id+"/"+java.util.UUID.nameUUIDFromBytes(uri.getBytes(StandardCharsets.UTF_8)));
    }
    private void chooseImportedFolder() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);
        if (preset == GamePreset.SHADOWWARRIOR)
            intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, PICK_GAME_FOLDER);
    }

    private void chooseGameFolder() {
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){pickSafFolder(PICK_SAF_FOLDER);return;}
        pendingDirectPreset = preset;
        if (DirectGameStorage.hasAccess(this)) chooseDirectFolder();
        else DirectGameStorage.requestAccess(this);
    }
    private void chooseDirectFolder() {
        final GamePreset selected=pendingDirectPreset==null?preset:pendingDirectPreset;
        pendingDirectPreset=null;
        DirectGameStorage.choose(this,selected,root->{
            if(selected==GamePreset.BLOODCM && !isBloodCmFolder(root))
                throw new java.io.IOException("Select the folder containing BloodCM.grp and blcons/bloodcm.con");
            if (selected == GamePreset.NBLOOD) {
                String missing = missingStandaloneData(selected, root.getPath());
                if (missing != null) throw new java.io.IOException("Missing Blood 1.21 data: " + missing);
            }
            if (selected == GamePreset.SHADOWWARRIOR && missingStandaloneData(selected, root.getPath()) != null)
                throw new java.io.IOException("Select a folder containing a readable SW.GRP");
            DirectGameStorage.bind(this,selected,root);
            getSharedPreferences("launcher_settings", MODE_PRIVATE).edit()
                    .putString("active_custom_preset", "")
                    .putString(selected.id + "_builtin_folder", root.getCanonicalPath())
                    .putString(selected.id + "_builtin_batch", "")
                    .remove(selected.id + "_batch").apply();
            showLauncher();
        });
    }
    private void importPreviousProgress() {
        if(progressImportRunning)return;
        final GamePreset selected=preset;
        final File target=DirectGameStorage.selected(this,selected);
        if(target==null)return;
        android.app.ActivityManager manager=(android.app.ActivityManager)getSystemService(ACTIVITY_SERVICE);
        java.util.List<android.app.ActivityManager.RunningAppProcessInfo> processes=manager.getRunningAppProcesses();
        if(processes!=null)for(android.app.ActivityManager.RunningAppProcessInfo process:processes)
            if((getPackageName()+":game").equals(process.processName)) {
                Toast.makeText(this,"Exit the game before importing progress",Toast.LENGTH_LONG).show();return;
            }
        try {
            final java.util.List<File> files=SaveFolderSync.previousFiles(this,selected);
            final File source=SaveFolderSync.previousRoot(this,selected);
            if(files.isEmpty()) {Toast.makeText(this,"No previous Android saves or settings found",Toast.LENGTH_LONG).show();return;}
            batchDialog().setTitle("Import Android progress?")
                .setMessage("Copy "+files.size()+" files from "+source+" to "+target+". Existing destination files are backed up in android-before-import-… inside the game folder before replacement. Original Android files are retained.")
                .setNegativeButton("Cancel",null).setPositiveButton("Import",(d,w)->{
                    progressImportRunning=true;
                    new Thread(()->{
                        try {
                            String backup=ProgressTransfer.copy(source,target,files);
                            runOnUiThread(()->{progressImportRunning=false;Toast.makeText(this,"Progress imported. Backup: "+backup,Toast.LENGTH_LONG).show();});
                        } catch(Exception error) {runOnUiThread(()->{progressImportRunning=false;Toast.makeText(this,"Import failed: "+error.getMessage(),Toast.LENGTH_LONG).show();});}
                    },"progress-import").start();
                }).show();
        } catch(Exception error) {Toast.makeText(this,error.getMessage(),Toast.LENGTH_LONG).show();}
    }
    @Override public void onRequestPermissionsResult(int request,String[] permissions,int[] grants) {
        super.onRequestPermissionsResult(request,permissions,grants);
        if(request==DirectGameStorage.ACCESS) {
            if (backupAccessPending) {
                backupAccessPending = false;
                if (DirectGameStorage.hasAccess(this)) checkPresetBackup();
                else Toast.makeText(this, "Storage access denied; presets were not changed", Toast.LENGTH_LONG).show();
            } else if(DirectGameStorage.hasAccess(this)) {
                if ((presetBackup.exists() && !presetBackup.initialized()) ||
                        (touchLayoutBackup.exists() && !touchLayoutBackup.initialized())) {
                    pendingDirectPreset = null;
                    checkPresetBackup();
                } else chooseDirectFolder();
            }
            else Toast.makeText(this,"Folder access denied; game files were not changed",Toast.LENGTH_LONG).show();
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (org.libsdl.app.BuildConfig.SAF_EXPERIMENT) {
            if(requestCode==PICK_SAF_BACKUP) {
                if(resultCode==RESULT_OK && data!=null && data.getData()!=null) {
                    try {
                        ScopedLauncherBackup.bind(this,data.getData(),data.getFlags());
                        activateScopedBackup();
                        showLauncher();

                    } catch(Exception error){launchError(error.getMessage());}
                }
                return;
            }
            if (requestCode==PICK_SAF_CUSTOM || requestCode==PICK_SAF_FOLDER || requestCode==PICK_SAF_MOD)
                finishSafPick(requestCode, resultCode, data);
            return;
        }
        if(requestCode==DirectGameStorage.ACCESS) {
            if (backupAccessPending) {
                backupAccessPending = false;
                if (DirectGameStorage.hasAccess(this)) checkPresetBackup();
                else Toast.makeText(this, "Storage access denied; presets were not changed", Toast.LENGTH_LONG).show();
            } else if(DirectGameStorage.hasAccess(this)) {
                if ((presetBackup.exists() && !presetBackup.initialized()) ||
                        (touchLayoutBackup.exists() && !touchLayoutBackup.initialized())) {
                    pendingDirectPreset = null;
                    checkPresetBackup();
                } else chooseDirectFolder();
            }
            else Toast.makeText(this,"Folder access denied; game files were not changed",Toast.LENGTH_LONG).show();
            return;
        }
        if (resultCode != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        if (requestCode == PICK_GAME_FOLDER) {
            int flags = preset == GamePreset.SHADOWWARRIOR
                    ? Intent.FLAG_GRANT_READ_URI_PERMISSION
                    : Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION;
            try {getContentResolver().takePersistableUriPermission(uri,data.getFlags() & flags);}
            catch(Exception error) {Toast.makeText(this,"Cannot retain folder access: "+error.getMessage(),Toast.LENGTH_LONG).show();return;}
            importGameFolder(uri);
        }
    }

    private void importGameFolder(Uri treeUri) {
        File importRoot = new File(getFilesDir(), "game-folders/game-" + System.currentTimeMillis());
        try {
            if (!importRoot.mkdirs()) throw new IllegalStateException("Could not create local game folder");
            String rootId = DocumentsContract.getTreeDocumentId(treeUri);
            copyTree(treeUri, rootId, importRoot, "");
            File gameRoot = findGameRoot(importRoot);
            if (gameRoot == null && preset == GamePreset.DUKE3D) gameRoot = importRoot;
            if (gameRoot == null) {
                deleteTree(importRoot);
                Toast.makeText(this, preset == GamePreset.BLOODCM ? "BloodCM.grp and blcons/bloodcm.con were not found in the selected folder" : "Could not locate the game content folder", Toast.LENGTH_LONG).show();
                return;
            }
            File markerParent = gameDirMarker.getParentFile();
            if (!markerParent.isDirectory() && !markerParent.mkdirs())
                throw new IllegalStateException("Could not save game folder setting");
            try (FileOutputStream output = new FileOutputStream(gameDirMarker)) {
                output.write(gameRoot.getAbsolutePath().getBytes("UTF-8"));
            }
            DirectGameStorage.marker(this,preset).delete();
            showLauncher();
            Toast.makeText(this, "Game files copied. Using folder: " + gameRoot.getName(), Toast.LENGTH_LONG).show();
        } catch (Exception error) {
            deleteTree(importRoot);
            Toast.makeText(this, "Could not copy game folder: " + error.getMessage(), Toast.LENGTH_LONG).show();
        }
    }

    private String copyTree(Uri treeUri, String documentId, File destination, String relative) throws Exception {
        Uri childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, documentId);
        String[] columns = { DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME, DocumentsContract.Document.COLUMN_MIME_TYPE };
        String mainGrp = null;
        String anyGrp = null;
        try (Cursor cursor = getContentResolver().query(childrenUri, columns, null, null, null)) {
            if (cursor == null) throw new IllegalStateException("Cannot read selected folder");
            while (cursor.moveToNext()) {
                String childId = cursor.getString(0);
                String name = cursor.getString(1);
                String mime = cursor.getString(2);
                if (name == null || name.equals(".") || name.equals("..") || name.contains("/") || name.contains("\\")) continue;
                File child = new File(destination, name);
                if (DocumentsContract.Document.MIME_TYPE_DIR.equals(mime)) {
                    if(name.startsWith("eduke32-android-"))continue;
                    if (!child.isDirectory() && !child.mkdir()) throw new IllegalStateException("Cannot create " + name);
                    String nestedGrp = copyTree(treeUri, childId, child, relative + name + "/");
                    if (nestedGrp != null && anyGrp == null) anyGrp = nestedGrp;
                } else {
                    if (preset == GamePreset.SHADOWWARRIOR && !name.equalsIgnoreCase("SW.GRP")
                            && !name.equalsIgnoreCase("SW.RTS")
                            && !name.toLowerCase(Locale.ROOT).matches(".+[.](map|dmo|flac|ogg)")) continue;
                    Uri fileUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, childId);
                    try (InputStream input = getContentResolver().openInputStream(fileUri);
                         FileOutputStream output = new FileOutputStream(child)) {
                        if (input == null) throw new IllegalStateException("Cannot read " + name);
                        copy(input, output);
                    }
                    if (name.toLowerCase(Locale.ROOT).endsWith(".grp")) {
                        if (anyGrp == null) anyGrp = relative + name;
                        if (name.equalsIgnoreCase("DUKE3D.GRP")) mainGrp = relative + name;
                    }
                }
            }
        }
        return mainGrp != null ? mainGrp : anyGrp;
    }

    private File findGameRoot(File root) {
        File[] children = root.listFiles();
        if (children == null) return null;

        if (preset == GamePreset.SHADOWWARRIOR) {
            if (missingStandaloneData(preset, root.getPath()) == null) return root;
            for (File child : children) if (child.isDirectory()) {
                File nested = findGameRoot(child);
                if (nested != null) return nested;
            }
            return null;
        }

        if (preset == GamePreset.BLOODCM) {
            if (isBloodCmFolder(root)) return root;
            for (File child : children) if (child.isDirectory()) {
                File nested = findGameRoot(child);
                if (nested != null) return nested;
            }
            return null;
        }
        boolean hasGameCon = false;
        boolean hasGroup = false;
        for (File child : children) {
            if (!child.isFile()) continue;
            String name = child.getName();
            if (name.equalsIgnoreCase("GAME.CON")) hasGameCon = true;
            if (name.toLowerCase(Locale.ROOT).endsWith(".grp")) hasGroup = true;
        }
        if (hasGameCon) return root;

        // Prefer a nested mod's own content root (GAME.CON) over
        // a parent folder that only contains the base game's GRP.
        for (File child : children) {
            if (!child.isDirectory()) continue;
            File nested = findGameRoot(child);
            if (nested != null && containsGameCon(nested)) return nested;
        }

        if (hasGroup) return root;

        for (File child : children) {
            if (!child.isDirectory()) continue;
            File nested = findGameRoot(child);
            if (nested != null) return nested;
        }
        return null;
    }

    private boolean containsGameCon(File directory) {
        File[] children = directory.listFiles();
        if (children == null) return false;
        boolean hasGameCon = false;
        for (File child : children) {
            if (!child.isFile()) continue;
            String name = child.getName();
            if (name.equalsIgnoreCase("GAME.CON")) hasGameCon = true;
        }
        return hasGameCon;
    }

    private void copy(InputStream input, FileOutputStream output) throws Exception {
        byte[] buffer = new byte[64 * 1024];
        int count;
        while ((count = input.read(buffer)) != -1) output.write(buffer, 0, count);
    }

    private void deleteTree(File file) {
        if (file == null || !file.exists()) return;
        File[] children = file.listFiles();
        if (children != null) for (File child : children) deleteTree(child);
        file.delete();
    }

    private String readGameDir() {
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return null;
        File direct=DirectGameStorage.selected(this,preset);
        if(direct!=null)return direct.getAbsolutePath();
        if ("".equals(getSharedPreferences("launcher_settings", MODE_PRIVATE)
                .getString(preset.id + "_builtin_folder", null))) return null;
        if (!gameDirMarker.isFile()) return null;
        try {
            byte[] bytes = new byte[(int) gameDirMarker.length()];
            try (InputStream input = new java.io.FileInputStream(gameDirMarker)) {
                int offset = 0;
                while (offset < bytes.length) {
                    int count = input.read(bytes, offset, bytes.length - offset);
                    if (count < 0) break;
                    offset += count;
                }
            }
            String path = new String(bytes, "UTF-8");
            return new File(path).isDirectory() ? path : null;
        } catch (Exception ignored) { return null; }
    }

    private String getDisplayName(Uri uri) {
        try (Cursor cursor = getContentResolver().query(uri,
                new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) return cursor.getString(0);
        } catch (Exception ignored) { }
        return null;
    }
}

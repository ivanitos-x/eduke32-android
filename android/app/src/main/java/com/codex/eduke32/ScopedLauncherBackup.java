package com.codex.eduke32;

import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.UriPermission;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import org.json.JSONObject;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;

/** Separate, explicitly granted SAF backup directory. Immutable verified snapshots. */
final class ScopedLauncherBackup {
    private static final String STORE = "saf_launcher_backup";
    private static final String FOLDER = "Presets-SAF";
    private static final int FLAGS = Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION;
    private static final int LIMIT = 2 * 1024 * 1024;
    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences(STORE, Context.MODE_MULTI_PROCESS);
    }
    static boolean validFolder(Uri u) {
        try {
            return u != null && ScopedBackupPolicy.allowedRoot(u.getAuthority(),DocumentsContract.getTreeDocumentId(u));
        } catch (Exception e) { return false; }
    }
    static Uri selected(Context c) {
        String value = prefs(c).getString("tree", "");
        if(value.isEmpty()) return null;
        Uri u = Uri.parse(value);
        if(!validFolder(u)) return null;
        for(UriPermission p : c.getContentResolver().getPersistedUriPermissions())
            if(u.equals(p.getUri()) && p.isReadPermission() && p.isWritePermission()) return u;
        return null;
    }
    static boolean enabled(Context c) { return selected(c) != null && prefs(c).getBoolean("enabled",false); }
    static void bind(Context c, Uri u, int flags) throws Exception {
        if(!validFolder(u)) throw new IOException("Select Internal storage / Documents / EDuke32");
        if((flags & FLAGS) != FLAGS) throw new IOException("Read and write access required");
        c.getContentResolver().takePersistableUriPermission(u, FLAGS);
        if(!prefs(c).edit().putString("tree",u.toString()).commit())
            throw new IOException("Could not retain backup setting");
        directory(c,true);
    }
    static void enable(Context c) throws IOException {
        if(selected(c)==null || !prefs(c).edit().putBoolean("enabled",true).commit())
            throw new IOException("Backup folder is not available");
    }
    private static Map<String,Uri> children(Context c,Uri tree,String parent) throws IOException {
        Map<String,Uri> files = new TreeMap<>();
        Uri list = DocumentsContract.buildChildDocumentsUriUsingTree(tree,parent);
        try(Cursor cur=c.getContentResolver().query(list,new String[]{
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME},null,null,null)) {
            if(cur==null) throw new IOException("Cannot list backup folder");
            while(cur.moveToNext()) {
                String name=cur.getString(1);
                if(name==null || files.put(name,DocumentsContract.buildDocumentUriUsingTree(tree,cur.getString(0)))!=null)
                    throw new IOException("Ambiguous backup folder entries");
            }
        }
        return files;
    }
    private static Uri directory(Context c, boolean create) throws IOException {
        Uri tree=selected(c);
        if(tree==null) throw new IOException("Select backup folder first");
        String root=DocumentsContract.getTreeDocumentId(tree);
        Uri dir=children(c,tree,root).get(FOLDER);
        if(dir==null && create) {
            dir=DocumentsContract.createDocument(c.getContentResolver(),
                DocumentsContract.buildDocumentUriUsingTree(tree,root),DocumentsContract.Document.MIME_TYPE_DIR,FOLDER);
            if(dir==null || !dir.equals(children(c,tree,root).get(FOLDER)))
                throw new IOException("Could not create exact backup directory");
        }
        return dir;
    }
    private static byte[] read(Context c,Uri u) throws IOException {
        try(InputStream in=c.getContentResolver().openInputStream(u); ByteArrayOutputStream out=new ByteArrayOutputStream()) {
            if(in==null) throw new IOException("Cannot read backup");
            byte[] buf=new byte[8192]; int n;
            while((n=in.read(buf))!=-1) {
                if(out.size()+n>LIMIT) throw new IOException("Backup too large");
                out.write(buf,0,n);
            }
            return out.toByteArray();
        }
    }
    static synchronized byte[] latest(Context c,String kind) throws Exception {
        ScopedBackupPolicy.prefix(kind); Uri dir=directory(c,false);
        if(dir==null) return null;
        Uri tree=selected(c);
        TreeMap<String,Uri> files=new TreeMap<>(children(c,tree,DocumentsContract.getDocumentId(dir)));
        boolean found=false;
        for(Map.Entry<String,Uri> e:files.descendingMap().entrySet()) {
            String n=e.getKey();
            if(!ScopedBackupPolicy.matches(kind,n)) continue;
            found=true;
            try {
                byte[] bytes=read(c,e.getValue());
                if(ScopedBackupPolicy.intact(kind,n,bytes)) return bytes;
            } catch(Exception ignored) { }
        }
        if(found) throw new IOException("No intact "+kind+" backup; existing files retained");
        return null;
    }
    static synchronized void store(Context c,String kind,byte[] bytes) throws Exception {
        if(!enabled(c)) return;
        if(bytes.length>LIMIT) throw new IOException("Backup too large");
        if(Arrays.equals(latest(c,kind),bytes)) return;
        String name=ScopedBackupPolicy.name(kind,System.currentTimeMillis(),bytes);
        Uri dir=directory(c,true), tree=selected(c);
        Map<String,Uri> previous=children(c,tree,DocumentsContract.getDocumentId(dir));
        if(previous.containsKey(name)) throw new IOException("Backup name already exists");
        Uri target=DocumentsContract.createDocument(c.getContentResolver(),dir,"application/octet-stream",name);
        if(target==null) throw new IOException("Could not create backup");
        try {
            if(previous.containsValue(target) || !target.equals(children(c,tree,DocumentsContract.getDocumentId(dir)).get(name)))
                throw new IOException("Provider changed backup filename");
            try(OutputStream out=c.getContentResolver().openOutputStream(target,"wt")){
                if(out==null) throw new IOException("Could not write backup");
                out.write(bytes);
            }
            if(!Arrays.equals(bytes,read(c,target))) throw new IOException("Backup verification failed");
        }catch(Exception e){
            // Never delete or overwrite an existing snapshot; only our newly created document.
            if(!previous.containsValue(target)) try{DocumentsContract.deleteDocument(c.getContentResolver(),target);}catch(Exception ignored){}
            throw e;
        }
    }
    private static byte[] legacy(Context c,String folder) throws Exception { return legacyFile(c,folder,"presets.json"); }
    static byte[] legacyLayout(Context c) throws Exception {
        byte[] data=legacyFile(c,"Presets","touch-layout.json");
        return data!=null?data:legacyFile(c,"Presets-debug","touch-layout.json");
    }
    private static byte[] legacyFile(Context c,String folder,String filename) throws Exception {
        Uri tree=selected(c);
        Uri dir=children(c,tree,DocumentsContract.getTreeDocumentId(tree)).get(folder);
        if(dir==null)return null;
        Map<String,Uri> files=children(c,tree,DocumentsContract.getDocumentId(dir));
        Uri source=files.get(filename+".bak");
        if(source==null)source=files.get(filename);
        if(source==null) {
            if(files.containsKey(filename+".new"))throw new IOException("Incomplete legacy backup");
            return null;
        }
        return read(c,source);
    }
    // A tree URI is only a folder reference; launcher grant checks still gate its use.
    private static String legacyTree(Context c,String path) {
        String id=ScopedBackupPolicy.legacyDocumentId(path);
        if(id==null)return "";
        String authority="com.android.externalstorage.documents";
        for(UriPermission grant:c.getContentResolver().getPersistedUriPermissions()) {
            Uri u=grant.getUri();
            try {
                if(grant.isReadPermission()&&authority.equals(u.getAuthority())
                    &&id.equals(DocumentsContract.getTreeDocumentId(u)))return u.toString();
            } catch(Exception ignored) { }
        }
        return DocumentsContract.buildTreeDocumentUri(authority,id).toString();
    }
    private static JSONObject convertLegacy(Context c,byte[] bytes)throws Exception {
        JSONObject root=new JSONObject(new String(bytes,StandardCharsets.UTF_8));
        if(root.getInt("schema")!=1)throw new IOException("Unsupported legacy preset backup");
        JSONObject values=new JSONObject(), converted=new JSONObject();
        JSONObject custom=root.getJSONObject("custom");
        for(Iterator<String> ids=custom.keys();ids.hasNext();) {
            String id=ids.next();JSONObject old=custom.getJSONObject(id);
            String tree=legacyTree(c,old.getString("folder"));
            String game=old.getString("game"), name=old.getString("name"), batch=old.optString("batch");
            if(id.isEmpty()||!GamePreset.fromId(game).id.equals(game)||name.trim().isEmpty()
                ||!validBatch(batch))throw new IOException("Invalid legacy preset");
            // Non-primary paths cannot be safely translated; retain original backup untouched.
            if(tree.isEmpty())continue;
            converted.put(id,new JSONObject().put("game",game).put("name",name).put("batch",batch).put("saf_uri",tree));
        }
        values.put("custom_presets",converted.toString());
        String selected=root.getString("selected");
        if(!GamePreset.fromId(selected).id.equals(selected))throw new IOException("Invalid legacy game");
        values.put("game_preset",selected);
        String active=root.optString("active");
        if(active.isEmpty()||converted.has(active))values.put("active_custom_preset",active);
        JSONObject games=root.getJSONObject("games");
        for(GamePreset game:GamePreset.values()) {
            JSONObject old=games.optJSONObject(game.id);
            if(old==null)continue;
            String folder=legacyTree(c,old.optString("folder"));
            String builtin=legacyTree(c,old.optString("builtinFolder"));
            if(!folder.isEmpty()) {
                values.put(game.id+"_saf_tree",folder);
                values.put(game.id+"_batch",old.optString("batch"));
            }
            if(!builtin.isEmpty()) {
                values.put(game.id+"_builtin_saf_tree",builtin);
                values.put(game.id+"_builtin_batch",old.optString("builtinBatch"));
            }
            values.put(game.rendererKey+"_mode",old.getString("renderer"));
        }
        JSONObject args=root.getJSONObject("arguments");
        for(Iterator<String> keys=args.keys();keys.hasNext();) {
            String k=keys.next();
            if(k.startsWith("args:")&&key(k))values.put(k,args.getString(k));
        }
        return values;
    }
    /** Repair only empty tree references left by pre-import defaults in 0.16.23. */
    private static boolean repairBlankTrees(Context c)throws Exception {
        if(!prefs(c).getBoolean("imported_presets",false)||prefs(c).getBoolean("repaired_blank_trees_v215",false))return false;
        byte[] legacy=legacy(c,"Presets");
        if(legacy==null)legacy=legacy(c,"Presets-debug");
        SharedPreferences settings=c.getSharedPreferences("launcher_settings",Context.MODE_PRIVATE);
        SharedPreferences.Editor edit=settings.edit();
        boolean changed=false;
        if(legacy!=null) {
            JSONObject incoming=convertLegacy(c,legacy);
            validateValues(incoming);
            for(Iterator<String> keys=incoming.keys();keys.hasNext();) {
                String k=keys.next();
                if(k.endsWith("_saf_tree")&&settings.getString(k,"").isEmpty()&&!incoming.optString(k).isEmpty()){
                    edit.putString(k,incoming.getString(k));changed=true;
                }
            }
        }
        if(changed&&!edit.commit())throw new IOException("Could not repair saved folder references");
        if(!prefs(c).edit().putBoolean("repaired_blank_trees_v215",true).commit())throw new IOException("Could not retain repair state");
        return changed;
    }
    /** One-time import, with local SAF settings taking precedence. Legacy files are read only. */
    static synchronized boolean activate(Context c)throws Exception {
        if(selected(c)==null)return false;
        boolean repaired=repairBlankTrees(c);
        if(enabled(c)&&prefs(c).getBoolean("imported_presets",false)){
            if(repaired)savePresets(c);
            return repaired;
        }
        if(!prefs(c).getBoolean("imported_presets",false)) {
            SharedPreferences settings=c.getSharedPreferences("launcher_settings",Context.MODE_PRIVATE);
            byte[] existing=latest(c,"presets");
            JSONObject incoming;
            if(existing!=null) {
                JSONObject root=new JSONObject(new String(existing,StandardCharsets.UTF_8));
                if(root.getInt("schema")!=1)throw new IOException("Unsupported preset backup");
                incoming=root.getJSONObject("values");
            } else {
                byte[] legacy=legacy(c,"Presets");
                if(legacy==null)legacy=legacy(c,"Presets-debug");
                incoming=legacy==null?new JSONObject():convertLegacy(c,legacy);
            }
            validateValues(incoming);
            SharedPreferences.Editor edit=settings.edit();
            JSONObject custom=new JSONObject(settings.getString("custom_presets","{}"));
            JSONObject oldCustom=new JSONObject(incoming.optString("custom_presets","{}"));
            for(Iterator<String> ids=oldCustom.keys();ids.hasNext();) {
                String id=ids.next();if(!custom.has(id))custom.put(id,oldCustom.getJSONObject(id));
            }
            if(custom.length()>0)edit.putString("custom_presets",custom.toString());
            for(Iterator<String> keys=incoming.keys();keys.hasNext();) {
                String k=keys.next();
                if(k.equals("custom_presets")||(settings.contains(k)&&!(k.endsWith("_saf_tree")&&settings.getString(k,"").isEmpty())))continue;
                Object v=incoming.get(k);
                if(k.endsWith("_batch")) {
                    String treeKey=k.substring(0,k.length()-6)+"_saf_tree";
                    if(!settings.getString(treeKey,"").isEmpty()&&!settings.getString(treeKey,"").equals(incoming.optString(treeKey)))continue;
                }
                if(k.equals("active_custom_preset")&&settings.contains("game_preset"))continue;
                if(k.endsWith("_mode")&&settings.contains(k.substring(0,k.length()-5)))continue;
                if(v instanceof Boolean)edit.putBoolean(k,(Boolean)v);else edit.putString(k,(String)v);
            }
            if(!edit.commit())throw new IOException("Could not import saved presets");
            if(!prefs(c).edit().putBoolean("imported_presets",true).commit())throw new IOException("Could not retain import state");
        }
        enable(c);
        savePresets(c);
        return true;
    }
    private static boolean key(String k) {
        if(k.equals("game_preset") || k.equals("active_custom_preset") || k.equals("custom_presets"))return true;
        for(GamePreset g:GamePreset.values()) {
            if(k.equals(g.id+"_saf_tree")||k.equals(g.id+"_builtin_saf_tree")||k.equals(g.id+"_batch")
                ||k.equals(g.id+"_builtin_batch")||k.equals(g.rendererKey+"_mode")||k.equals(g.rendererKey)
                ||k.startsWith("args:"+g.id+":")||k.startsWith("addon:args:"+g.id+":")) return true;
        }
        return false;
    }
    static void savePresets(Context c) throws Exception {
        if(!enabled(c))return;
        JSONObject values=new JSONObject();
        Map<String,?> data=c.getSharedPreferences("launcher_settings",Context.MODE_PRIVATE).getAll();
        for(String k:new TreeSet<>(data.keySet())) if(key(k)) {
            Object v=data.get(k);
            if(v instanceof String || v instanceof Boolean) values.put(k,v);
        }
        store(c,"presets",new JSONObject().put("schema",1).put("values",values).toString().getBytes(StandardCharsets.UTF_8));
    }
    static void saveExistingBatRecovery(Context c) throws Exception {
        if(!enabled(c))return;
        File dir=new File(c.getFilesDir(),"saf-bat-recovery");
        File[] files=dir.listFiles();
        if(files==null)return;
        for(File f:files) if(f.isFile() && f.getName().matches("[0-9a-f]{64}\\.bat")){
            byte[] bytes=new android.util.AtomicFile(f).readFully();
            if(bytes.length>65536)throw new IOException("BAT recovery too large");
            store(c,"bat-"+f.getName().substring(0,64),bytes);
        }
    }
    static void restorePresets(Context c) throws Exception {
        byte[] bytes=latest(c,"presets");
        if(bytes==null)throw new IOException("No saved presets");
        JSONObject root=new JSONObject(new String(bytes,StandardCharsets.UTF_8));
        if(root.getInt("schema")!=1)throw new IOException("Unsupported preset backup");
        JSONObject values=root.getJSONObject("values");
        validateValues(values);
        SharedPreferences settings=c.getSharedPreferences("launcher_settings",Context.MODE_PRIVATE);
        SharedPreferences.Editor editor=settings.edit();
        for(String k:settings.getAll().keySet())if(key(k))editor.remove(k);
        Iterator<String> iter=values.keys();
        while(iter.hasNext()) {
            String k=iter.next();Object v=values.get(k);
            if(v instanceof Boolean)editor.putBoolean(k,(Boolean)v);else editor.putString(k,(String)v);
        }
        if(!editor.commit())throw new IOException("Could not restore presets");
    }
    private static void validateValues(JSONObject values)throws Exception {
        Iterator<String> iter=values.keys();
        while(iter.hasNext()) {
            String k=iter.next(); Object v=values.get(k);
            if(!key(k)||(!(v instanceof String)&&!(v instanceof Boolean)))throw new IOException("Invalid preset backup entry");
            boolean rendererBoolean=false;
            for(GamePreset g:GamePreset.values())if(k.equals(g.rendererKey))rendererBoolean=true;
            if(rendererBoolean?!(v instanceof Boolean):!(v instanceof String))throw new IOException("Invalid setting type");
            if(k.equals("game_preset")&&!GamePreset.fromId((String)v).id.equals(v))throw new IOException("Invalid game preset");
            if(k.endsWith("_batch") && !validBatch((String)v))throw new IOException("Invalid saved BAT name");
            if(k.endsWith("_mode") && !RendererMode.fromId((String)v).id.equals(v))throw new IOException("Invalid renderer");
            if(v instanceof String && ((String)v).length()>LIMIT)throw new IOException("Oversize setting");
            if(k.endsWith("_saf_tree") && (!(v instanceof String)||!validTree((String)v)))throw new IOException("Invalid saved folder");
            if(k.equals("custom_presets")) {
                JSONObject custom=new JSONObject((String)v);
                for(Iterator<String> ids=custom.keys();ids.hasNext();) {
                    JSONObject entry=custom.getJSONObject(ids.next());
                    String id=entry.getString("game");
                    if(!GamePreset.fromId(id).id.equals(id)||entry.getString("saf_uri").isEmpty()||!validTree(entry.getString("saf_uri"))||entry.optString("name").trim().isEmpty()||!validBatch(entry.optString("batch")))
                        throw new IOException("Invalid saved preset");
                }
            }
        }
    }
    private static boolean validBatch(String value){
        return value.isEmpty()||value.matches("(?i)[a-z0-9_ .-]+\\.bat");
    }
    private static boolean validTree(String value) {
        if(value.isEmpty())return true;
        try{Uri u=Uri.parse(value);return "content".equals(u.getScheme())&&!DocumentsContract.getTreeDocumentId(u).isEmpty();}
        catch(Exception e){return false;}
    }
}

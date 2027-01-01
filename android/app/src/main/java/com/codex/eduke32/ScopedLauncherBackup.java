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
import android.util.AtomicFile;
import java.nio.channels.FileLock;
import java.util.*;

/** Current launcher metadata in the explicitly granted SAF folder. */
final class ScopedLauncherBackup {
    private static final String STORE = "saf_launcher_backup";
    private static final String LEGACY_SNAPSHOTS = "Presets-SAF";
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
    private static SaveFolderSync.Documents folder(Context c,Uri tree,String name,boolean create)throws IOException {
        Uri root=DocumentsContract.buildDocumentUriUsingTree(tree,DocumentsContract.getTreeDocumentId(tree));
        Uri dir=new SaveFolderSync.Documents(c,tree,root).childDirectory(name,create);
        return dir==null?null:new SaveFolderSync.Documents(c,tree,dir);
    }
    private static SaveFolderSync.Documents currentFolder(Context c,Uri tree,boolean create)throws IOException {
        return folder(c,tree,ScopedBackupPolicy.currentDirectory(c.getPackageName()),create);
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
    private static byte[] latestSnapshot(Context c,Uri tree,String kind) throws Exception {
        ScopedBackupPolicy.prefix(kind);
        Uri dir=children(c,tree,DocumentsContract.getTreeDocumentId(tree)).get(LEGACY_SNAPSHOTS);
        if(dir==null)return null;
        return ScopedBackupPolicy.newestSnapshot(kind,children(c,tree,DocumentsContract.getDocumentId(dir)),u->read(c,u));
    }
    private static AtomicFile journal(Context c) { return new AtomicFile(new File(c.getFilesDir(),"launcher-shared-sync.properties")); }

    private static Properties loadJournal(AtomicFile file) throws IOException {
        Properties state=new Properties();
        try(InputStream in=file.openRead()) { state.load(in); }
        catch(FileNotFoundException firstUse) { /* No previous transaction. */ }
        return state;
    }

    private static void persistJournal(AtomicFile file,Properties state)throws IOException {
        FileOutputStream out=file.startWrite();
        try {
            state.store(out,"Launcher backup transaction");
            out.getFD().sync();
            file.finishWrite(out);
        } catch(IOException | RuntimeException e) { file.failWrite(out); throw e; }
        if(!state.equals(loadJournal(file)))throw new IOException("Could not retain launcher backup transaction");
    }
    private static SaveDocumentWriter<Uri> writer(SaveFolderSync.Documents folder,AtomicFile file,Properties state) {
        return new SaveDocumentWriter<>(folder,state,next->persistJournal(file,next));
    }

    private static RandomAccessFile lock(Context c) throws IOException {
        return new RandomAccessFile(new File(c.getFilesDir(),"launcher-backup-sync.lock"),"rw");
    }

    private static String digest(byte[] data)throws IOException {
        return data==null?null:SaveDocumentWriter.digest(new ByteArrayInputStream(data));
    }
    private static byte[] stableRead(Context c,SaveFolderSync.Documents folder,String name)throws IOException {
        if(folder==null)return null;
        Map<String,Uri> files=folder.files();
        SaveDocumentWriter.requireSettled(files.keySet());
        Uri document=ScopedBackupPolicy.currentFile(files,name);
        if(document==null)return null;
        byte[] data=read(c,document);
        Map<String,Uri> next=folder.files();
        SaveDocumentWriter.requireSettled(next.keySet());
        Uri check=ScopedBackupPolicy.currentFile(next,name);
        if(check==null||!digest(data).equals(digest(read(c,check))))
            throw new IOException("Shared metadata changed while reading; retry after the other game closes");
        return data;
    }
    private static byte[] oldCurrent(Context c,Uri tree,String dir,String name)throws Exception {
        SaveFolderSync.Documents old=folder(c,tree,dir,false);
        if(old==null)return null;
        // Old package-specific folders are read-only, including pending work.
        return stableRead(c,old,name);
    }
    private static byte[] migrationSource(Context c,Uri tree,String kind)throws Exception {
        String name=ScopedBackupPolicy.currentName(kind);
        byte[] release=oldCurrent(c,tree,"Launcher",name);
        byte[] debug=oldCurrent(c,tree,"Launcher-debug",name);
        if(SharedSnapshotPolicy.compatibleLegacy(digest(release),digest(debug))!=null)
            return release==null?debug:release;
        byte[] snapshot=latestSnapshot(c,tree,kind);
        if(snapshot!=null)return snapshot;
        release=legacyFile(c,"Presets",name);
        debug=legacyFile(c,"Presets-debug",name);
        if(kind.equals("presets")) {
            if(release!=null)release=new JSONObject().put("schema",1).put("values",convertLegacy(c,release)).toString().getBytes(StandardCharsets.UTF_8);
            if(debug!=null)debug=new JSONObject().put("schema",1).put("values",convertLegacy(c,debug)).toString().getBytes(StandardCharsets.UTF_8);
        }
        if(SharedSnapshotPolicy.compatibleLegacy(digest(release),digest(debug))==null)return null;
        return release==null?debug:release;
    }
    private static byte[] ownLegacy(Context c,Uri tree,String kind)throws Exception {
        String name=ScopedBackupPolicy.currentName(kind);
        byte[] data=oldCurrent(c,tree,ScopedBackupPolicy.previousDirectory(c.getPackageName()),name);
        if(data!=null)return data;
        data=legacyFile(c,"com.codex.eduke32".equals(c.getPackageName())?"Presets":"Presets-debug",name);
        if(data==null||!kind.equals("presets"))return data;
        return new JSONObject().put("schema",1).put("values",convertLegacy(c,data)).toString().getBytes(StandardCharsets.UTF_8);
    }
    static synchronized byte[] latest(Context c,String kind)throws Exception {
        Uri tree=selected(c);
        if(tree==null)return null;
        // Explicit authorized reads of historical BAT backups remain unchanged.
        if(kind.startsWith("bat-"))return latestSnapshot(c,tree,kind);
        String name=ScopedBackupPolicy.currentName(kind);
        try(RandomAccessFile file=lock(c);FileLock ignored=file.getChannel().lock()) {
            SaveFolderSync.Documents folder=currentFolder(c,tree,false);
            AtomicFile j=journal(c);
            Properties state=loadJournal(j);
            if(folder!=null) {
                writer(folder,j,state).recover();
                byte[] remote=stableRead(c,folder,name);
                if(remote!=null)return remote;
            }
            if(state.containsKey("last."+name)||state.containsKey("pending.token"))
                throw new IOException("Shared metadata is missing; legacy files were retained");
            return migrationSource(c,tree,kind);
        }
    }
    interface LocalSnapshot {
        byte[] capture() throws Exception;
        boolean virgin();
        void apply(byte[] data) throws Exception;
    }
    interface MigrationSnapshot extends LocalSnapshot {
        // Decode/validate and produce the same normalized bytes as capture()
        // would after applying this document; this method must not mutate data.
        byte[] normalized(byte[] data)throws Exception;
    }
    // Only sequential package sessions are supported. Each package keeps its own
    // digest baseline; a different package's pending provider transaction is HOLD.
    static synchronized boolean syncShared(Context c,String kind,LocalSnapshot local)throws Exception {
        Uri tree=selected(c);
        if(tree==null||!enabled(c)||GameSession.pid(c)!=0)return false;
        if(migrationPending(c))throw new IOException("Shared migration was interrupted. Open Launcher settings to finish it; the previous local copy is retained.");
        String name=ScopedBackupPolicy.currentName(kind), remoteKey="last."+name, localKey="local."+name;
        try(RandomAccessFile file=lock(c);FileLock ignored=file.getChannel().lock()) {
            if(migrationPending(c))throw new IOException("Shared migration was interrupted; finish it in Launcher settings.");
            AtomicFile j=journal(c);
            Properties state=loadJournal(j);
            SaveFolderSync.Documents folder=currentFolder(c,tree,false);
            if(folder!=null)writer(folder,j,state).recover();
            else if(state.containsKey("pending.token"))
                throw new IOException("Shared metadata folder is missing; transaction retained");
            byte[] remote=stableRead(c,folder,name);
            byte[] before=local.capture();
            boolean virgin=local.virgin();
            byte[] legacy=null;
            if(state.getProperty(remoteKey)==null
                    && (remote==null || (!virgin && !digest(before).equals(digest(remote))))) {
                try{legacy=migrationSource(c,tree,kind);}
                catch(SharedSnapshotPolicy.LegacyConflict conflict) {
                    // A newly installed package may still use its own verified old
                    // snapshot locally. Neither conflicting document is published.
                    if(virgin&&remote==null&&digest(before).equals(digest(local.capture()))) {
                        byte[] own=ownLegacy(c,tree,kind);
                        if(own!=null)local.apply(own);
                    }
                    throw conflict;
                }
            }
            boolean applied=false;
            SharedSnapshotPolicy.Action action=SharedSnapshotPolicy.decide(
                    digest(before),digest(remote),state.getProperty(localKey),state.getProperty(remoteKey),
                    virgin,digest(legacy));
            if(action==SharedSnapshotPolicy.Action.PULL) {
                byte[] source=remote==null?legacy:remote;
                // Apply only validated source through the caller; a changed local
                // snapshot while reading is not clean and never gets replaced.
                if(!digest(before).equals(digest(local.capture())))
                    throw new IOException("Local metadata changed; retry after edits finish");
                local.apply(source);
                applied=true;
                before=local.capture();
                if(remote!=null) {
                    state.setProperty(remoteKey,digest(remote));
                    state.setProperty(localKey,digest(before));
                    persistJournal(j,state);
                    return true;
                }
                action=SharedSnapshotPolicy.Action.PUSH;
            }
            if(action==SharedSnapshotPolicy.Action.PUSH) {
                if(!digest(before).equals(digest(local.capture())))
                    throw new IOException("Local metadata changed; retry after edits finish");
                if(folder==null)folder=currentFolder(c,tree,true);
                File staged=File.createTempFile("launcher-backup-", ".tmp", c.getCacheDir());
                try {
                    if(before.length>LIMIT)throw new IOException("Backup too large");
                    try(FileOutputStream out=new FileOutputStream(staged)){out.write(before);}
                    writer(folder,j,state).publish(staged,name,true);
                } finally { staged.delete(); }
                remote=before;
            }
            if(remote==null)throw new IOException("Shared metadata is unavailable");
            state.setProperty(remoteKey,digest(remote));
            state.setProperty(localKey,digest(before));
            persistJournal(j,state);
            return applied;
        }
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
            Object path=old.opt("folder");
            if(!(path instanceof String)||((String)path).trim().isEmpty())throw new IOException("Invalid legacy folder");
            String tree=legacyTree(c,(String)path);
            String game=old.getString("game"), name=old.getString("name"), batch=old.optString("batch");
            if(id.isEmpty()||!GamePreset.fromId(game).id.equals(game)||name.trim().isEmpty()
                ||!validBatch(batch))throw new IOException("Invalid legacy preset");
            JSONObject entry=new JSONObject().put("game",game).put("name",name).put("batch",batch);
            if(tree.isEmpty())entry.put("folder",path);
            else entry.put("saf_uri",tree);
            converted.put(id,entry);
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
    static synchronized boolean activate(Context c)throws Exception {
        if(selected(c)==null)return false;
        enable(c);
        return savePresets(c);
    }
    private static JSONObject presetValues(byte[] data)throws Exception {
        if(data==null||data.length>LIMIT)throw new IOException("Invalid preset backup size");
        JSONObject root=new JSONObject(new String(data,StandardCharsets.UTF_8));
        if(root.getInt("schema")!=1)throw new IOException("Unsupported preset backup");
        JSONObject values=root.getJSONObject("values");
        validateValues(values);
        return values;
    }
    static MigrationSnapshot presetSnapshot(Context c) {
        SharedPreferences settings=c.getSharedPreferences("launcher_settings",Context.MODE_PRIVATE);
        return new MigrationSnapshot(){
            @Override public byte[] capture()throws Exception{return snapshot(settings.getAll());}
            @Override public boolean virgin(){
                for(String k:settings.getAll().keySet())if(key(k))return false;
                return true;
            }
            @Override public byte[] normalized(byte[] data)throws Exception {
                JSONObject incoming=presetValues(data);
                Map<String,Object> values=new TreeMap<>();
                for(Iterator<String> keys=incoming.keys();keys.hasNext();){
                    String k=keys.next();values.put(k,incoming.get(k));
                }
                return snapshot(values);
            }
            @Override public void apply(byte[] data)throws Exception{
                JSONObject incoming=presetValues(data);
                SharedPreferences.Editor edit=settings.edit();
                for(String k:settings.getAll().keySet())if(key(k)&&!incoming.has(k))edit.remove(k);
                for(Iterator<String> keys=incoming.keys();keys.hasNext();){
                    String k=keys.next();Object v=incoming.get(k);
                    if(v instanceof Boolean)edit.putBoolean(k,(Boolean)v);else edit.putString(k,(String)v);
                }
                if(!edit.commit())throw new IOException("Could not refresh saved presets");
            }
        };
    }
    static synchronized boolean savePresets(Context c)throws Exception {
        return syncShared(c,"presets",presetSnapshot(c));
    }
    private static AtomicFile migrationMarker(Context c) {
        return new AtomicFile(new File(c.getFilesDir(),"launcher-shared-migration.pending"));
    }
    private static boolean existsAtomic(AtomicFile file) {
        File base=file.getBaseFile();
        return base.exists()||new File(base.getPath()+".new").exists()||new File(base.getPath()+".bak").exists();
    }
    private static boolean migrationPending(Context c){return existsAtomic(migrationMarker(c));}
    private static void writeAtomic(AtomicFile file,byte[] bytes)throws IOException {
        FileOutputStream out=file.startWrite();
        try{
            out.write(bytes);
            out.getFD().sync();
            file.finishWrite(out);
        }catch(IOException | RuntimeException e){file.failWrite(out);throw e;}
        if(!Arrays.equals(bytes,file.readFully()))throw new IOException("Could not verify migration file");
    }
    private static String saveMigrationArchive(Context c,byte[] presets,byte[] layout)throws Exception {
        // This immutable app-private file is created only by an explicitly
        // confirmed migration. It retains the exact UTF-8 user-facing snapshots,
        // not game assets or recurring historical backups.
        byte[] bytes=new JSONObject().put("schema",1)
            .put("presets",new String(presets,StandardCharsets.UTF_8))
            .put("layout",new String(layout,StandardCharsets.UTF_8))
            .toString().getBytes(StandardCharsets.UTF_8);
        String name="launcher-shared-migration-before-"+digest(bytes)+".json";
        AtomicFile archive=new AtomicFile(new File(c.getFilesDir(),name));
        if(archive.getBaseFile().exists()) {
            if(!Arrays.equals(bytes,archive.readFully()))throw new IOException("Migration safety copy does not match");
        } else {
            // A partial creation is never silently overwritten.
            if(existsAtomic(archive))throw new IOException("Incomplete migration safety copy retained");
            writeAtomic(archive,bytes);
        }
        return name;
    }
    private static Uri migrationTree(Context c)throws IOException {
        Uri tree=selected(c);
        if(tree==null||!enabled(c))throw new IOException("Select and grant Documents/EDuke32 first");
        if(GameSession.pid(c)!=0)throw new IOException("Close the game before changing shared data");
        return tree;
    }
    private static int requireAllPresetIds(byte[] current,byte[] next)throws Exception {
        JSONObject currentValues=presetValues(current),nextValues=presetValues(next);
        JSONObject oldCustom=new JSONObject(currentValues.optString("custom_presets","{}"));
        JSONObject sharedCustom=new JSONObject(nextValues.optString("custom_presets","{}"));
        int missing=0;
        for(Iterator<String> ids=oldCustom.keys();ids.hasNext();)if(!sharedCustom.has(ids.next()))missing++;
        if(missing>0)throw new IOException("Shared data is missing "+missing+" local custom preset(s). Merge them before migration; kept all local data.");
        String active=nextValues.optString("active_custom_preset","");
        if(!active.isEmpty()&&!sharedCustom.has(active))throw new IOException("Shared data selects a missing custom preset");
        return sharedCustom.length();
    }
    static final class MigrationSelection {
        final String tree,presetsHash,layoutHash,localPresetsHash,localLayoutHash;
        final int presetsCount;
        final boolean interrupted;
        MigrationSelection(String tree,String presetsHash,String layoutHash,String localPresetsHash,
                           String localLayoutHash,int presetsCount,boolean interrupted){
            this.tree=tree;this.presetsHash=presetsHash;this.layoutHash=layoutHash;
            this.localPresetsHash=localPresetsHash;this.localLayoutHash=localLayoutHash;
            this.presetsCount=presetsCount;this.interrupted=interrupted;
        }
    }
    private static byte[] requiredRemote(Context c,SaveFolderSync.Documents folder,String kind)throws IOException {
        byte[] data=stableRead(c,folder,ScopedBackupPolicy.currentName(kind));
        if(data==null)throw new IOException("Shared "+kind+" document is missing; no changes made");
        return data;
    }
    static synchronized MigrationSelection previewMigration(Context c,MigrationSnapshot layout)throws Exception {
        // Read-only preview: no imports, writes or journal recovery until
        // the user explicitly confirms this exact selection.
        Uri tree=migrationTree(c);
        SaveFolderSync.Documents folder=currentFolder(c,tree,false);
        byte[] remotePresets=requiredRemote(c,folder,"presets"),remoteLayout=requiredRemote(c,folder,"layout");
        MigrationSnapshot presets=presetSnapshot(c);
        byte[] localPresets=presets.capture(),localLayout=layout.capture();
        presets.normalized(remotePresets);layout.normalized(remoteLayout);
        presets.normalized(localPresets);layout.normalized(localLayout);
        int count=requireAllPresetIds(localPresets,remotePresets);
        return new MigrationSelection(tree.toString(),digest(remotePresets),digest(remoteLayout),
                digest(localPresets),digest(localLayout),count,migrationPending(c));
    }
    private static void checkRemoteSelection(Context c,SaveFolderSync.Documents folder,MigrationSelection choice)throws Exception {
        if(!choice.presetsHash.equals(digest(requiredRemote(c,folder,"presets")))
                ||!choice.layoutHash.equals(digest(requiredRemote(c,folder,"layout"))))
            throw new IOException("Shared data changed. Review it again before migrating.");
    }
    static synchronized String adoptMigration(Context c,MigrationSnapshot layout,MigrationSelection choice)throws Exception {
        Uri tree=migrationTree(c);
        if(choice==null||!choice.tree.equals(tree.toString()))throw new IOException("Backup grant changed; review again");
        try(RandomAccessFile file=lock(c);FileLock ignored=file.getChannel().lock()){
            if(!choice.tree.equals(migrationTree(c).toString()))throw new IOException("Backup grant changed; review again");
            SaveFolderSync.Documents folder=currentFolder(c,tree,false);
            byte[] remotePresets=requiredRemote(c,folder,"presets"),remoteLayout=requiredRemote(c,folder,"layout");
            if(!choice.presetsHash.equals(digest(remotePresets))||!choice.layoutHash.equals(digest(remoteLayout)))
                throw new IOException("Shared data changed. Review it again before migrating.");
            MigrationSnapshot presets=presetSnapshot(c);
            byte[] localPresets=presets.capture(),localLayout=layout.capture();
            if(!choice.localPresetsHash.equals(digest(localPresets))||!choice.localLayoutHash.equals(digest(localLayout)))
                throw new IOException("Local data changed. Review it again before migrating.");
            requireAllPresetIds(localPresets,remotePresets);
            String desiredPresets=digest(presets.normalized(remotePresets)),desiredLayout=digest(layout.normalized(remoteLayout));
            String previousPresets=digest(presets.normalized(localPresets)),previousLayout=digest(layout.normalized(localLayout));
            AtomicFile j=journal(c);
            Properties before=loadJournal(j);
            if(before.containsKey("pending.token"))throw new IOException("An unfinished shared document transaction must be resolved first");
            String archive=saveMigrationArchive(c,localPresets,localLayout);
            checkRemoteSelection(c,folder,choice);
            if(!choice.localPresetsHash.equals(digest(presets.capture()))||!choice.localLayoutHash.equals(digest(layout.capture())))
                throw new IOException("Local data changed. Review it again before migrating.");
            if(!choice.tree.equals(migrationTree(c).toString()))throw new IOException("Backup grant changed; review again");
            AtomicFile marker=migrationMarker(c);
            // Write-ahead marker survives process interruption before either
            // local store can be modified; ordinary sync will fail closed.
            writeAtomic(marker,new JSONObject().put("archive",archive)
                    .put("presets",choice.presetsHash).put("layout",choice.layoutHash)
                    .toString().getBytes(StandardCharsets.UTF_8));
            boolean baselineAttempted=false;
            try {
                presets.apply(remotePresets);
                layout.apply(remoteLayout);
                String observedPresets=digest(presets.capture()),observedLayout=digest(layout.capture());
                if(!desiredPresets.equals(observedPresets)||!desiredLayout.equals(observedLayout))
                    throw new IOException("Could not verify migrated local data");
                checkRemoteSelection(c,folder,choice);
                if(!choice.tree.equals(migrationTree(c).toString()))throw new IOException("Backup grant changed during migration");
                Properties after=(Properties)before.clone();
                after.setProperty("last.presets.json",choice.presetsHash);
                after.setProperty("last.touch-layout.json",choice.layoutHash);
                after.setProperty("local.presets.json",observedPresets);
                after.setProperty("local.touch-layout.json",observedLayout);
                baselineAttempted=true;
                persistJournal(j,after);
                marker.delete();
                if(existsAtomic(marker))throw new IOException("Could not clear completed migration marker");
                return archive;
            } catch(Exception failure) {
                boolean restored=true;
                try{presets.apply(localPresets);}catch(Exception e){failure.addSuppressed(e);restored=false;}
                try{layout.apply(localLayout);}catch(Exception e){failure.addSuppressed(e);restored=false;}
                try{
                    if(!previousPresets.equals(digest(presets.capture()))||!previousLayout.equals(digest(layout.capture())))
                        throw new IOException("Previous local snapshots could not be verified");
                }catch(Exception e){failure.addSuppressed(e);restored=false;}
                if(baselineAttempted)try{persistJournal(j,before);}
                catch(Exception e){failure.addSuppressed(e);restored=false;}
                if(restored){marker.delete();if(existsAtomic(marker))restored=false;}
                throw new IOException((restored?"Migration cancelled; previous local data restored.":"Migration interrupted; previous local data retained in the safety copy. ")
                        +" "+failure.getMessage(),failure);
            }
        }
    }
    private static byte[] snapshot(Map<String,?> data)throws Exception {
        JSONObject values=new JSONObject();
        for(String k:new TreeSet<>(data.keySet()))if(key(k)){
            Object v=data.get(k);
            if(!(v instanceof String||v instanceof Boolean))throw new IOException("Invalid setting type");
            values.put(k,v);
        }
        validateValues(values);
        return new JSONObject().put("schema",1).put("values",values).toString().getBytes(StandardCharsets.UTF_8);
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
                    // Preserve direct-storage records verbatim. Only the launcher may resolve
                    // a legacy folder hint and require its own persisted grant at selection.
                    Object location=entry.opt(entry.has("saf_uri")?"saf_uri":"folder");
                    if(!(location instanceof String)||((String)location).trim().isEmpty()
                        ||(entry.has("saf_uri")&&!validTree((String)location))
                        ||!GamePreset.fromId(id).id.equals(id)||entry.optString("name").trim().isEmpty()||!validBatch(entry.optString("batch")))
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

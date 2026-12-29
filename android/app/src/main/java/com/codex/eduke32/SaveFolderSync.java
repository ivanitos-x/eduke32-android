package com.codex.eduke32;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.FileObserver;
import android.provider.DocumentsContract;
import java.io.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.zip.*;

/** Versioned, app-owned snapshots in the user-selected game folder (SAF). */
final class SaveFolderSync {
    private static final ScheduledExecutorService worker=Executors.newSingleThreadScheduledExecutor();
    private static final List<FileObserver> observers=new ArrayList<>();
    private static ScheduledFuture<?> pending;
    private static final String PREFIX="eduke32-state-";
    private static final long LIMIT=256L*1024*1024;

    private static File profile(Context c,String preset) {
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT){
            String location=readLocation(c,preset).getProperty("profile","");
            if(location.isEmpty())throw new IllegalStateException("No scoped save profile bound");
            return new File(location);
        }
        File direct=DirectGameStorage.selected(c,GamePreset.fromId(preset));
        if(direct!=null)return direct;
        return new File(c.getFilesDir(),".config/eduke32"+("bloodcm".equals(preset)?"/presets/bloodcm":""));
    }
    private static boolean allowed(String n) {
        return n.matches("save[0-9A-Za-z_-]*\\.(esv|sav)") || n.equals("settings.cfg")
                || n.equals("eduke32.cfg") || n.equals("bloodcm-android.cfg")
                || n.equals("bloodcm-android_settings.cfg") || n.equals("eduke32_settings.cfg");
    }
    private static boolean allowed(String preset,String name) {
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return allowed(name);
        String n=name.toLowerCase(Locale.ROOT);
        if(n.contains("/")||n.contains("\\"))return false;
        if(n.matches("nblood-(blood|cryptic)-0[0-9][.]sav"))return GamePreset.NBLOOD.id.equals(preset);
        return allowed(n)||n.matches("game[0-9]+[.]sav")||n.equals("savgamea.sav")
            ||n.equals("nblood.cfg")||n.equals("nblood_cvars.cfg")||n.equals("voidsw.cfg")
            ||n.equals("rednukem.cfg")||n.equals("pcexhumed.cfg")
            ||n.matches("(nblood|voidsw|sw|rednukem|pcexhumed)_(settings|cvars)[.]cfg");
    }
    /** Import only game-generated progress/configuration, not data archives or mods. */
    static synchronized void prepareScoped(Context c,GamePreset game,Uri selected,File profile,boolean importRoot)throws Exception{
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT)return;
        File base=new File(c.getFilesDir(),".config/eduke32/saf-profiles");
        if(!profile.getCanonicalPath().startsWith(base.getCanonicalPath()+File.separator))
            throw new IOException("Invalid scoped game profile");
        if(!profile.isDirectory()&&!profile.mkdirs())throw new IOException("Cannot create profile");
        Properties values=new Properties();values.setProperty("tree",selected.toString());
        values.setProperty("root",DocumentsContract.getTreeDocumentId(selected));
        values.setProperty("profile",profile.getCanonicalPath());
        values.setProperty("profile_id",profile.getName());
        File f=location(c,game.id);android.util.AtomicFile mapping=new android.util.AtomicFile(f);
        FileOutputStream out=mapping.startWrite();
        try{values.store(out,"Scoped game profile");mapping.finishWrite(out);}
        catch(Exception error){mapping.failWrite(out);throw error;}
        File marker=new File(profile,"android-scoped-progress-imported");
        if(marker.exists())return;
        // Recover absent files only. A prior launch may already have newer local progress.
        restore(c,game.id,true);
        if(importRoot){
            ResourceTree tree=new SafReadTree(c,selected).resourceTree();
            long total=0;
            java.util.List<String> names=new ArrayList<>();
            java.util.Collections.addAll(names,tree.list(""));
            if(game==GamePreset.NBLOOD&&tree.isDirectory("nblood-android"))
                for(String name:tree.list("nblood-android"))names.add("nblood-android/"+name);
            for(String path:names){
                String name=path.substring(path.lastIndexOf('/')+1);
                if(!allowed(game.id,name)||!tree.isFile(path))continue;
                File dest=new File(profile,name.toLowerCase(Locale.ROOT));
                if(dest.exists())continue;
                long size=tree.length(path);
                if(size<0||size>LIMIT||(total+=size)>LIMIT)throw new IOException("Existing progress exceeds backup limit");
                android.util.AtomicFile target=new android.util.AtomicFile(dest);
                FileOutputStream write=target.startWrite();
                try(InputStream in=tree.open(path)){
                    byte[] b=new byte[65536]; long copied=0;int n;
                    while((n=in.read(b))!=-1){copied+=n;if(copied>size)throw new IOException("Progress changed during import");write.write(b,0,n);}
                    if(copied!=size)throw new IOException("Progress changed during import");
                    target.finishWrite(write);
                }catch(Exception error){target.failWrite(write);throw error;}
            }
        }
        importLegacyShadow(c,game,selected,profile,importRoot);
        StorageText.write(marker,"done\\n");
    }
    /** On a direct-storage upgrade, import old private SW progress only into
     * the same explicitly granted game folder. Never overwrite a newer save. */
    private static void importLegacyShadow(Context c,GamePreset game,Uri selected,File profile,boolean original)throws IOException{
        if(game!=GamePreset.SHADOWWARRIOR||!"com.android.externalstorage.documents".equals(selected.getAuthority()))return;
        File prior=DirectGameStorage.selected(c,game);
        if(prior==null || !Objects.equals(LegacySafPath.documentId(prior.getPath()),DocumentsContract.getTreeDocumentId(selected)))return;
        File old=new File(c.getFilesDir(),".config/eduke32/presets/shadowwarrior");
        if(!original){
            String addon=profile.getName();
            if(!("wanton".equals(addon)||"dragon".equals(addon))||!"addons".equals(profile.getParentFile().getName()))return;
            old=new File(old,"addons/"+addon);
        }
        if(!old.isDirectory())return;
        List<File> files=new ArrayList<>();collect(old,old,game.id,files);
        long total=0;
        for(File source:files){
            String name=source.getName().toLowerCase(Locale.ROOT);
            File dest=new File(profile,name);
            if(dest.exists())continue;
            long size=source.length();
            if(size<0||size>LIMIT||(total+=size)>LIMIT)throw new IOException("Legacy SW progress exceeds backup limit");
            android.util.AtomicFile f=new android.util.AtomicFile(dest);FileOutputStream out=f.startWrite();
            try(InputStream in=new FileInputStream(source)){
                byte[] b=new byte[65536];long copied=0;int n;
                while((n=in.read(b))!=-1){copied+=n;if(copied>size)throw new IOException("Legacy progress changed during import");out.write(b,0,n);}
                if(copied!=size)throw new IOException("Legacy progress changed during import");
                f.finishWrite(out);
            }catch(IOException | RuntimeException e){f.failWrite(out);throw e;}
        }
    }
    static synchronized void flush(Context c,String preset)throws Exception{
        for(FileObserver item:observers)item.stopWatching();observers.clear();
        if(pending!=null)pending.cancel(false);
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT&&configured(c,preset))snapshot(c,preset);
    }
    private static void collect(File root,File dir,String preset,List<File> out) throws IOException {
        File[] children=dir.listFiles();if(children==null)return;
        String prefix=root.getCanonicalPath()+File.separator;
        for(File file:children) {
            String relative=file.getAbsolutePath().substring(root.getAbsolutePath().length()+1).replace(File.separatorChar,'/');
            if(!file.isDirectory() && allowed(preset,relative)) {
                if(!file.getCanonicalPath().startsWith(prefix))throw new IOException("Link outside save profile");
                out.add(file);
            }
        }
    }
    static List<File> previousFiles(Context c,GamePreset p) throws IOException {
        File root=previousRoot(c,p);
        List<File> files=new ArrayList<>();
        if(root.isDirectory())collect(root,root,p.id,files);
        return files;
    }
    static File previousRoot(Context c,GamePreset p) {
        return new File(c.getFilesDir(),
                ".config/eduke32"+(p==GamePreset.BLOODCM?"/presets/bloodcm":""));
    }
    private static void watch(Context app,String preset,File root,File dir) {
        FileObserver item=new FileObserver(dir.getAbsolutePath(),FileObserver.CLOSE_WRITE|FileObserver.MOVED_TO|FileObserver.CREATE|FileObserver.DELETE) {
            @Override public void onEvent(int event,String path) {
                if(path==null)return;
                String relative=new File(dir,path).getAbsolutePath().substring(root.getAbsolutePath().length()+1).replace(File.separatorChar,'/');
                if(allowed(preset,relative))schedule(app,preset);
            }
        };
        observers.add(item);item.startWatching();

    }
    private static File location(Context c,String preset) {
        return new File(c.getFilesDir(),"save-folder-"+preset+".properties");
    }
    private static Properties readLocation(Context c,String preset) {
        Properties values=new Properties();File f=location(c,preset);
        if(f.isFile())try(InputStream in=new FileInputStream(f)) {values.load(in);}
        catch(Exception e) {DiagnosticApp.stage("Cannot read save folder mapping: "+e);}
        return values;
    }
    static boolean configured(Context c,String preset) {
        Properties values=readLocation(c,preset);
        return values.getProperty("tree")!=null &&
                (!org.libsdl.app.BuildConfig.SAF_EXPERIMENT||!values.getProperty("profile","").isEmpty());
    }
    private static Uri tree(Context c,String preset) {
        String value=readLocation(c,preset).getProperty("tree");
        return value==null?null:Uri.parse(value);
    }
    private static List<Uri> children(Context c,Uri tree,String parent) throws IOException {
        List<Uri> list=new ArrayList<>();
        try(Cursor cursor=c.getContentResolver().query(DocumentsContract.buildChildDocumentsUriUsingTree(tree,parent),
                new String[]{DocumentsContract.Document.COLUMN_DOCUMENT_ID},null,null,null)) {
            if(cursor==null)throw new IOException("Folder provider unavailable");
            while(cursor.moveToNext())list.add(DocumentsContract.buildDocumentUriUsingTree(tree,cursor.getString(0)));
        }
        return list;
    }
    private static String name(Context c,Uri doc) throws IOException {
        try(Cursor cursor=c.getContentResolver().query(doc,new String[]{DocumentsContract.Document.COLUMN_DISPLAY_NAME},null,null,null)) {
            if(cursor!=null && cursor.moveToFirst())return cursor.getString(0);
        }
        throw new IOException("Cannot read document name");
    }
    private static Uri find(Context c,Uri tree,String parent,String target) throws IOException {
        for(Uri child:children(c,tree,parent))if(target.equals(name(c,child)))return child;
        return null;
    }
    static void bind(Context c,String preset,Uri selected,String relative) throws Exception {
        String id=DocumentsContract.getTreeDocumentId(selected);
        for(String part:relative.replace('\\','/').split("/"))if(!part.isEmpty()) {
            Uri child=find(c,selected,id,part);
            if(child==null)throw new IOException("Cannot locate game subfolder");
            id=DocumentsContract.getDocumentId(child);
        }
        Properties values=new Properties();values.setProperty("tree",selected.toString());values.setProperty("root",id);
        File f=location(c,preset),tmp=new File(f.getPath()+".tmp");
        try(FileOutputStream out=new FileOutputStream(tmp)) {values.store(out,"Selected game/save folder");out.getFD().sync();}
        if(!tmp.renameTo(f))throw new IOException("Cannot retain save folder mapping");
    }
    private static Uri storage(Context c,String preset,Uri tree,boolean create) throws Exception {
        String root=readLocation(c,preset).getProperty("root",DocumentsContract.getTreeDocumentId(tree));
        String folder="eduke32-android-"+preset;
        if(org.libsdl.app.BuildConfig.SAF_EXPERIMENT)folder+="-"+readLocation(c,preset).getProperty("profile_id","default");
        Uri dir=find(c,tree,root,folder);
        if(dir==null && create)dir=DocumentsContract.createDocument(c.getContentResolver(),
                DocumentsContract.buildDocumentUriUsingTree(tree,root),DocumentsContract.Document.MIME_TYPE_DIR,folder);
        if(dir==null && create)throw new IOException("Game folder is not writable");
        return dir;
    }
    static synchronized void start(Context c,String preset) {
        for(FileObserver item:observers)item.stopWatching();observers.clear();
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT && DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)return;
        if(!configured(c,preset))return;
        Context app=c.getApplicationContext();File dir=profile(app,preset);dir.mkdirs();
        watch(app,preset,dir,dir);
    }
    static synchronized void schedule(Context c,String preset) {
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT && DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)return;
        if(!configured(c,preset))return;
        if(pending!=null)pending.cancel(false);
        Context app=c.getApplicationContext();
        pending=worker.schedule(()->{
            try { snapshot(app,preset); }
            catch(Exception e) {
                DiagnosticApp.stage("Save folder sync failed: "+e);
                new android.os.Handler(android.os.Looper.getMainLooper()).post(()->android.widget.Toast.makeText(app,
                        "Save backup failed. Re-select a writable game folder; details in Send log.",android.widget.Toast.LENGTH_LONG).show());
            }
        },800,TimeUnit.MILLISECONDS);
    }
    private static synchronized void snapshot(Context c,String preset) throws Exception {
        Uri tree=tree(c,preset);if(tree==null)return;
        File root=profile(c,preset);List<File> files=new ArrayList<>();collect(root,root,preset,files);
        if(files.isEmpty())return;
        Map<String,String> before=fingerprint(root,preset);
        File zip=File.createTempFile("save-snapshot-",".zip",c.getCacheDir());
        try {
            long total=0;
            try(ZipOutputStream out=new ZipOutputStream(new FileOutputStream(zip))) {
                byte[] buffer=new byte[65536];
                for(File file:files)if(file.isFile()) {
                    long size=file.length(),modified=file.lastModified();total+=size;
                    if(total>LIMIT)throw new IOException("Save snapshot exceeds 256 MiB");
                    out.putNextEntry(new ZipEntry(file.getAbsolutePath().substring(root.getAbsolutePath().length()+1).replace(File.separatorChar,'/')));
                    try(InputStream in=new FileInputStream(file)) { int n;while((n=in.read(buffer))>0)out.write(buffer,0,n); }
                    out.closeEntry();
                    if(file.length()!=size || file.lastModified()!=modified)throw new IOException("File changed during snapshot; retry on next save");
                }
            }
            if(!before.equals(fingerprint(root,preset)))throw new IOException("Progress changed during backup; retry after pausing the game");
            Uri folder=storage(c,preset,tree,true);
            String fileName=PREFIX+System.currentTimeMillis()+"-"+UUID.randomUUID()+".zip";
            Uri target=DocumentsContract.createDocument(c.getContentResolver(),folder,"application/zip",fileName);
            if(target==null)throw new IOException("Cannot create save archive");
            try(InputStream in=new FileInputStream(zip);OutputStream out=c.getContentResolver().openOutputStream(target,"wt")) {
                if(out==null)throw new IOException("Cannot open save archive");
                byte[] buffer=new byte[65536];int n;while((n=in.read(buffer))>0)out.write(buffer,0,n);
            }
            // A separate completion marker prevents partial archives being restored after a crash.
            Uri complete=DocumentsContract.createDocument(c.getContentResolver(),folder,"text/plain",fileName+".complete");
            if(complete==null)throw new IOException("Cannot commit save archive");
            DiagnosticApp.stage("Saves/settings synchronized to selected game folder: "+fileName);
            // Keep three completed generations; operate only on our uniquely named archives.
            List<Uri> all=children(c,tree,DocumentsContract.getDocumentId(folder));
            List<String> good=new ArrayList<>();
            for(Uri item:all) { String n=name(c,item);if(n.startsWith(PREFIX)&&n.endsWith(".zip.complete"))good.add(n.substring(0,n.length()-9)); }
            Collections.sort(good,Collections.reverseOrder());
            for(int i=3;i<good.size();i++)for(Uri item:all) {
                String n=name(c,item);if(n.equals(good.get(i))||n.equals(good.get(i)+".complete"))DocumentsContract.deleteDocument(c.getContentResolver(),item);
            }
        } finally {zip.delete();}
    }
    private static Map<String,String> fingerprint(File root,String preset) throws Exception {
        List<File> files=new ArrayList<>();collect(root,root,preset,files);
        Map<String,String> result=new TreeMap<>();
        for(File f:files) {
            java.security.MessageDigest hash=java.security.MessageDigest.getInstance("SHA-256");
            try(InputStream in=new FileInputStream(f)){byte[] b=new byte[65536];int n;while((n=in.read(b))!=-1)hash.update(b,0,n);}
            result.put(f.getAbsolutePath().substring(root.getAbsolutePath().length()+1),android.util.Base64.encodeToString(hash.digest(),android.util.Base64.NO_WRAP));
        }
        return result;
    }
    static synchronized void restore(Context c,String preset) throws Exception {
        restore(c,preset,false);
    }

    private static void restore(Context c,String preset,boolean missingOnly) throws Exception {
        if(!org.libsdl.app.BuildConfig.SAF_EXPERIMENT && DirectGameStorage.selected(c,GamePreset.fromId(preset))!=null)
            throw new IOException("Direct folder mode uses the game's own saves; archive restore is disabled");

        Uri tree=tree(c,preset);if(tree==null)return;
        Uri folder=storage(c,preset,tree,false);if(folder==null)return;
        List<Uri> all=children(c,tree,DocumentsContract.getDocumentId(folder));
        Map<String,Uri> byName=new TreeMap<>(Collections.reverseOrder());
        for(Uri item:all)byName.put(name(c,item),item);
        Uri latest=null;
        for(String n:byName.keySet())if(n.startsWith(PREFIX)&&n.endsWith(".zip")&&byName.containsKey(n+".complete")) {latest=byName.get(n);break;}
        if(latest==null)return;
        File staging=new File(c.getCacheDir(),"save-restore-"+UUID.randomUUID());
        if(!staging.mkdirs())throw new IOException("Cannot stage save restore");
        List<File> staged=new ArrayList<>();
        try {
            long total=0;int entries=0;
            try(InputStream raw=c.getContentResolver().openInputStream(latest);ZipInputStream in=new ZipInputStream(raw)) {
                ZipEntry entry;byte[] buffer=new byte[65536];
                while((entry=in.getNextEntry())!=null) {
                    if(++entries>128 || !allowed(preset,entry.getName()))throw new IOException("Invalid save archive entry");
                    File file=new File(staging,entry.getName());
                    if(!file.getCanonicalPath().startsWith(staging.getCanonicalPath()+File.separator))throw new IOException("Unsafe save path");
                    File parent=file.getParentFile();if(!parent.isDirectory()&&!parent.mkdirs())throw new IOException("Cannot stage save directory");
                    try(OutputStream out=new FileOutputStream(file)) {int n;while((n=in.read(buffer))>0) {total+=n;if(total>LIMIT)throw new IOException("Save archive too large");out.write(buffer,0,n);}}
                    staged.add(file);in.closeEntry();
                }
            }
            File dest=profile(c,preset);

            if(!dest.isDirectory()&&!dest.mkdirs())throw new IOException("Cannot create save restore directory");
            for(File file:staged){
                File target=new File(dest,file.getName());
                if(missingOnly && target.exists())continue;
                android.util.AtomicFile atomic=new android.util.AtomicFile(target);
                FileOutputStream out=atomic.startWrite();
                try(InputStream in=new FileInputStream(file)) {
                    byte[] buffer=new byte[65536];int n;while((n=in.read(buffer))>0)out.write(buffer,0,n);
                    atomic.finishWrite(out);
                }catch(IOException | RuntimeException error){atomic.failWrite(out);throw error;}
            }
            DiagnosticApp.stage("Restored saves/settings from selected game folder");
        } finally {removeStaging(staging);}
    }
    private static void removeStaging(File dir) {
        File[] children=dir.listFiles();if(children!=null)for(File f:children){if(f.isDirectory())removeStaging(f);else f.delete();}
        dir.delete();
    }
}

package com.codex.eduke32;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.DocumentsContract;
import android.system.Os;
import android.system.OsConstants;
import java.io.IOException;
import java.io.FileInputStream;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;

/** Scoped SAF backend: assets remain in the original selected folder. */
final class SafReadTree {
    private final Context context;
    private final Uri tree, logicalTree;
    private final String root;
    private SafReadTree mod;
    private String[] searchDirs=new String[0];
    private String profile;
    void setProfile(String path){profile=path;}
    void setMod(SafReadTree other){mod=other;}
    void setSearchDirs(String[] dirs){searchDirs=dirs==null?new String[0]:dirs.clone();}
    private final HashMap<String,List<Entry>> cache = new HashMap<>();
    private static final class Entry {
        final String id, name;
        final boolean directory;
        Entry(String i, String n, boolean d) { id=i;name=n;directory=d; }
    }
    SafReadTree(Context c, Uri t) {
        context=c.getApplicationContext();logicalTree=t;
        Uri grant=grantFor(c,t);
        tree=grant==null?t:grant;
        root=DocumentsContract.getTreeDocumentId(t);
    }
    static boolean covers(Uri granted,Uri requested) {
        if(granted==null||requested==null)return false;
        if(granted.equals(requested))return true;
        try {
            return granted.getAuthority().equals(requested.getAuthority())&&
                ScopedBackupPolicy.covers(granted.getAuthority(),DocumentsContract.getTreeDocumentId(granted),DocumentsContract.getTreeDocumentId(requested));
        }catch(Exception e){return false;}
    }
    static Uri grantFor(Context c,Uri requested) {
        Uri best=null;
        for(android.content.UriPermission grant:c.getContentResolver().getPersistedUriPermissions()) {
            Uri u=grant.getUri();
            if(!grant.isReadPermission()||!covers(u,requested))continue;
            if(u.equals(requested))return u;
            if(best==null||DocumentsContract.getTreeDocumentId(u).length()>DocumentsContract.getTreeDocumentId(best).length())best=u;
        }
        return best;
    }
    private List<Entry> children(String id) throws IOException {
        if(grantFor(context,logicalTree)==null)throw new IOException("Grant access to the saved game folder");
        List<Entry> previous=cache.get(id);if(previous!=null)return previous;
        List<Entry> entries=new ArrayList<>();
        Uri uri=DocumentsContract.buildChildDocumentsUriUsingTree(tree,id);
        String[] cols={DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME,DocumentsContract.Document.COLUMN_MIME_TYPE};
        try(Cursor cursor=context.getContentResolver().query(uri,cols,null,null,null)) {
            if(cursor==null)throw new IOException("Cannot list folder");
            while(cursor.moveToNext()) {
                String name=cursor.getString(1);
                if(name==null || name.isEmpty() || name.contains("/") || name.contains("\\") || name.equals(".") || name.equals(".."))continue;
                entries.add(new Entry(cursor.getString(0),name,DocumentsContract.Document.MIME_TYPE_DIR.equals(cursor.getString(2))));
            }
        }catch(SecurityException denied){throw new IOException("Grant access to the saved game folder",denied);}
        cache.put(id,entries);return entries;
    }
    private Entry resolve(String path) throws IOException {
        if(path==null || path.startsWith("/") || path.startsWith("\\") || path.contains(":"))return null;
        Entry current=new Entry(root,"",true);
        for(String part:path.replace('\\','/').split("/")) {
            if(part.isEmpty() || part.equals("."))continue;
            if(part.equals("..") || !current.directory)return null;
            Entry next=null;
            for(Entry e:children(current.id))if(e.name.equals(part)){next=e;break;}
            if(next==null)for(Entry e:children(current.id))if(e.name.equalsIgnoreCase(part)){
                if(next!=null)return null;next=e;
            }
            if(next==null)return null;
            current=next;
        }
        return current;
    }
    /** Preserve a byte-exact recovery copy of a small BAT before touching the provider. */
    private java.io.File batchRecovery(String name)throws IOException{
        try{
            byte[] hash=java.security.MessageDigest.getInstance("SHA-256").digest(
                (logicalTree.toString()+"\n"+name.toLowerCase(java.util.Locale.ROOT)).getBytes(java.nio.charset.StandardCharsets.UTF_8));
            StringBuilder id=new StringBuilder();
            for(byte value:hash)id.append(String.format(java.util.Locale.ROOT,"%02x",value&255));
            java.io.File dir=new java.io.File(context.getFilesDir(),"saf-bat-recovery");
            if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException("Cannot create BAT recovery folder");
            return new java.io.File(dir,id+".bat");
        }catch(java.security.NoSuchAlgorithmException e){throw new AssertionError(e);}
    }
    private byte[] readSmall(Uri target)throws IOException{
        try(java.io.InputStream in=context.getContentResolver().openInputStream(target);
                java.io.ByteArrayOutputStream bytes=new java.io.ByteArrayOutputStream()){
            if(in==null)throw new IOException("Cannot open BAT");
            byte[] buf=new byte[4096];int n;
            while((n=in.read(buf))!=-1){
                if(bytes.size()+n>65536)throw new IOException("BAT exceeds 64 KiB");
                bytes.write(buf,0,n);
            }
            return bytes.toByteArray();
        }
    }
    private void writeVerified(Uri target,byte[] bytes)throws IOException{
        try(java.io.OutputStream out=context.getContentResolver().openOutputStream(target,"wt")){
            if(out==null)throw new IOException("Cannot open BAT for writing");
            out.write(bytes);
        }
        if(!java.util.Arrays.equals(readSmall(target),bytes))throw new IOException("BAT verification failed");
    }
    private void backupBatch(String name,byte[] bytes)throws IOException{
        android.util.AtomicFile file=new android.util.AtomicFile(batchRecovery(name));
        java.io.FileOutputStream out=file.startWrite();
        try{out.write(bytes);file.finishWrite(out);}
        catch(Exception error){file.failWrite(out);throw new IOException("Cannot save BAT recovery",error);}
        if(!java.util.Arrays.equals(file.readFully(),bytes))throw new IOException("BAT recovery verification failed");
        if(ScopedLauncherBackup.enabled(context))try{
            String key=batchRecovery(name).getName().replace(".bat","");
            ScopedLauncherBackup.store(context,"bat-"+key,bytes);
        }catch(Exception error){DiagnosticApp.stage("SAF external BAT backup failed: "+error.getMessage());}
    }
    synchronized String recoverBatch(String name)throws IOException{
        if(!name.matches("(?i)[a-z0-9_ .-]+\\.bat"))throw new IOException("Invalid BAT");
        byte[] bytes;
        java.io.File recovery=batchRecovery(name);
        try{bytes=new android.util.AtomicFile(recovery).readFully();}
        catch(java.io.FileNotFoundException missing){
            if(ScopedLauncherBackup.selected(context)==null)throw missing;
            try{bytes=ScopedLauncherBackup.latest(context,"bat-"+recovery.getName().replace(".bat",""));}
            catch(Exception error){throw new IOException("External BAT recovery unavailable",error);}
            if(bytes==null)throw missing;
        }
        if(bytes.length>65536)throw new IOException("BAT exceeds 64 KiB");
        return new String(bytes,java.nio.charset.StandardCharsets.UTF_8);
    }
    synchronized void writeBatch(String name,String source)throws IOException{
        byte[] bytes=source.getBytes(java.nio.charset.StandardCharsets.UTF_8);
        if(!name.matches("(?i)[a-z0-9_ .-]+\\.bat")||bytes.length>65536)throw new IOException("Invalid BAT");
        Entry e=resolve(name);
        if(e!=null&&e.directory)throw new IOException("Cannot save BAT over directory");
        byte[] previous=null;
        Uri target;
        if(e==null){
            target=DocumentsContract.createDocument(context.getContentResolver(),
                DocumentsContract.buildDocumentUriUsingTree(tree,root),"application/octet-stream",name);
        }else{
            target=DocumentsContract.buildDocumentUriUsingTree(tree,e.id);
            previous=readSmall(target);
            backupBatch(name,previous);
        }
        if(target==null)throw new IOException("Cannot save BAT");
        try{
            // Reject providers which silently choose a different name.
            cache.clear();
            Entry actual=resolve(name);
            if(actual==null||!actual.id.equals(DocumentsContract.getDocumentId(target)))
                throw new IOException("Provider did not create requested BAT name");
            writeVerified(target,bytes);
        }catch(Exception error){
            // Only delete a file created in this transaction; never delete an existing script.
            try{
                if(previous!=null)writeVerified(target,previous);
                else DocumentsContract.deleteDocument(context.getContentResolver(),target);
            }catch(Exception rollback){error.addSuppressed(rollback);}
            throw new IOException("BAT save failed; existing script recovery retained",error);
        }finally{cache.clear();}
        backupBatch(name,bytes);
    }
    ResourceTree resourceTree(){
        return new ResourceTree(){
            public boolean isFile(String path)throws IOException{
                synchronized(SafReadTree.this){Entry e=resolve(ResourceTree.relative(path));return e!=null&&!e.directory;}
            }
            public boolean isDirectory(String path)throws IOException{
                synchronized(SafReadTree.this){Entry e=resolve(ResourceTree.relative(path));return e!=null&&e.directory;}
            }
            public String[] list(String path)throws IOException{
                synchronized(SafReadTree.this){
                    Entry e=resolve(ResourceTree.relative(path));
                    if(e==null||!e.directory)return new String[0];
                    List<String> names=new ArrayList<>();for(Entry child:children(e.id))names.add(child.name);
                    return names.toArray(new String[0]);
                }
            }
            public FileInputStream open(String path)throws IOException{
                int fd=openLocal(ResourceTree.relative(path));
                if(fd<0)throw new java.io.FileNotFoundException(path);
                return new ParcelFileDescriptor.AutoCloseInputStream(ParcelFileDescriptor.adoptFd(fd));
            }
        };
    }
    private synchronized int openLocal(String path) {
        try {
            Entry e=resolve(path);if(e==null || e.directory)return -1;
            Uri uri=DocumentsContract.buildDocumentUriUsingTree(tree,e.id);
            try(ParcelFileDescriptor p=context.getContentResolver().openFileDescriptor(uri,"r")){
                if(p==null)return -1;
                Os.lseek(p.getFileDescriptor(),0,OsConstants.SEEK_SET);
                return p.detachFd();
            }
        } catch(Exception ex) {return -1;}
    }
    private synchronized String[] listLocal(String path,boolean directories) {
        try {
            Entry dir=resolve(path);if(dir==null || !dir.directory)return new String[0];
            List<String> names=new ArrayList<>();
            for(Entry e:children(dir.id))if(e.directory==directories)names.add(e.name);
            return names.toArray(new String[0]);
        }catch(Exception e){return new String[0];}
    }
    private synchronized boolean existsLocal(String path) {
        try {Entry e=resolve(path);return e!=null&&!e.directory;}
        catch(Exception e){return false;}
    }
    synchronized boolean exists(String path){
        for(String candidate:SafPathSearch.candidates(path,searchDirs,profile)){
            if((mod!=null&&mod.existsLocal(candidate))||existsLocal(candidate))return true;
        }
        return false;
    }
    synchronized int open(String path) {
        for(String candidate:SafPathSearch.candidates(path,searchDirs,profile)){
            int fd=mod==null?-1:mod.openLocal(candidate);
            if(fd<0)fd=openLocal(candidate);
            if(fd>=0)return fd;
        }
        return -1;
    }
    synchronized String[] list(String path,boolean directories){
        java.util.Set<String> result=new java.util.TreeSet<>(String.CASE_INSENSITIVE_ORDER);
        for(String candidate:SafPathSearch.candidates(path,searchDirs,profile)){
            if(mod!=null)java.util.Collections.addAll(result,mod.listLocal(candidate,directories));
            java.util.Collections.addAll(result,listLocal(candidate,directories));
        }
        return result.toArray(new String[0]);
    }
}

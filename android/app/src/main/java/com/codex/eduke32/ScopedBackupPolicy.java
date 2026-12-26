package com.codex.eduke32;

import java.io.IOException;
import java.security.MessageDigest;
import java.util.Locale;
import java.util.regex.Pattern;

/** Host-testable restriction and integrity rules for SAF launcher metadata. */
final class ScopedBackupPolicy {
    static boolean allowedRoot(String authority,String documentId) {
        return "com.android.externalstorage.documents".equals(authority)
            && "primary:Documents/EDuke32".equalsIgnoreCase(documentId);
    }
    // Do not guess paths on other volumes or normalize traversal.
    static String legacyDocumentId(String path) {
        String prefix=null;
        for(String candidate:new String[]{"/storage/emulated/0/","/sdcard/","/mnt/sdcard/"})
            if(path.startsWith(candidate)){prefix=candidate;break;}
        if(prefix==null)return null;
        String relative=path.substring(prefix.length());
        if(relative.isEmpty()||relative.indexOf('\\')>=0||relative.indexOf(0)>=0)return null;
        for(String part:relative.split("/",-1))
            if(part.isEmpty()||part.equals(".")||part.equals(".."))return null;
        return "primary:"+relative;
    }
    // External-storage tree IDs are volume:path; only a real directory boundary counts.
    static boolean covers(String authority,String granted,String requested) {
        if(!"com.android.externalstorage.documents".equals(authority))return false;
        if(!safeDocumentId(granted)||!safeDocumentId(requested))return false;
        return requested.equals(granted)||requested.startsWith(granted+"/");
    }
    private static boolean safeDocumentId(String id) {
        if(id==null||id.indexOf('\\')>=0||id.indexOf(0)>=0)return false;
        int colon=id.indexOf(':');
        if(colon<=0||colon==id.length()-1||id.indexOf(':',colon+1)>=0)return false;
        String path=id.substring(colon+1);
        for(String part:path.split("/",-1))
            if(part.isEmpty()||part.equals(".")||part.equals(".."))return false;
        return true;
    }
    static String prefix(String kind) throws IOException {
        if(kind==null || !kind.matches("presets|layout|bat-[0-9a-f]{64}"))throw new IOException("Invalid backup kind");
        return "saf-"+kind+"-";
    }
    static String sha256(byte[] bytes) throws Exception {
        StringBuilder b=new StringBuilder();
        for(byte x:MessageDigest.getInstance("SHA-256").digest(bytes))b.append(String.format(Locale.ROOT,"%02x",x&255));
        return b.toString();
    }
    static String name(String kind,long millis,byte[] bytes) throws Exception {
        return prefix(kind)+String.format(Locale.ROOT,"%013d",millis)+"-"+sha256(bytes)+".bin";
    }
    static boolean matches(String kind,String filename) throws IOException {
        return filename!=null && filename.matches(Pattern.quote(prefix(kind))+"[0-9]{13}-[0-9a-f]{64}\\.bin");
    }
    static boolean intact(String kind,String filename,byte[] bytes) throws Exception {
        return matches(kind,filename) && filename.endsWith("-"+sha256(bytes)+".bin");
    }
}

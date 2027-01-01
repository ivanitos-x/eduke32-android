package com.codex.eduke32;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Map;
public class ScopedBackupPolicyTest {
    static void require(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args)throws Exception{
        String a="com.android.externalstorage.documents";
        require(ScopedBackupPolicy.allowedRoot(a,"primary:Documents/EDuke32"));
        require(!ScopedBackupPolicy.allowedRoot(a,"primary:Documents"));
        require(!ScopedBackupPolicy.allowedRoot(a,"primary:"));
        require(!ScopedBackupPolicy.allowedRoot(a,"primary:Documents/EDuke32/other"));
        require(!ScopedBackupPolicy.allowedRoot("untrusted.provider","primary:Documents/EDuke32"));
        require(!ScopedBackupPolicy.allowedRoot(a,"primary:Documents/../EDuke32"));
        require("primary:EDuke32/Games/Duke".equals(ScopedBackupPolicy.legacyDocumentId("/storage/emulated/0/EDuke32/Games/Duke")));
        require("primary:EDuke32/Games/Duke".equals(ScopedBackupPolicy.legacyDocumentId("/sdcard/EDuke32/Games/Duke")));
        require(ScopedBackupPolicy.legacyDocumentId("/storage/emulated/0/../data")==null);
        require(ScopedBackupPolicy.legacyDocumentId("/storage/A123-B456/Duke")==null);
        require(ScopedBackupPolicy.legacyDocumentId("/sdcard/")==null);
        require(ScopedBackupPolicy.legacyDocumentId("/sdcard//Duke")==null);
        require(ScopedBackupPolicy.covers(a,"primary:eduke32 games","primary:eduke32 games/NBlood"));
        require(ScopedBackupPolicy.covers(a,"primary:eduke32 games/NBlood","primary:eduke32 games/NBlood"));
        require(!ScopedBackupPolicy.covers(a,"primary:eduke32 games","primary:eduke32 games2/NBlood"));
        require(!ScopedBackupPolicy.covers(a,"primary:eduke32 games","ABCD-1234:eduke32 games/NBlood"));
        require(!ScopedBackupPolicy.covers(a,"primary:eduke32 games","primary:eduke32 games/../secret"));
        require(!ScopedBackupPolicy.covers(a,"primary:","primary:eduke32 games/NBlood"));
        require(!ScopedBackupPolicy.covers("foreign","primary:eduke32 games","primary:eduke32 games/NBlood"));
        byte[] x="valid".getBytes(StandardCharsets.UTF_8), y="changed".getBytes(StandardCharsets.UTF_8);
        String n=ScopedBackupPolicy.name("presets",1798039200000L,x);
        require(ScopedBackupPolicy.intact("presets",n,x));
        require(!ScopedBackupPolicy.intact("presets",n,y));
        require(!ScopedBackupPolicy.intact("layout",n,x));
        require(!ScopedBackupPolicy.matches("presets","../"+n));
        require(!ScopedBackupPolicy.matches("presets",n+".tmp"));
        require(ScopedBackupPolicy.name("presets",1798039200001L,y).compareTo(n)>0);
        boolean refused=false;
        try{ScopedBackupPolicy.name("../presets",1798039200000L,x);}catch(java.io.IOException e){refused=true;}
        require(refused);
        require(ScopedBackupPolicy.currentDirectory("com.codex.eduke32").equals("Launcher-shared"));
        require(ScopedBackupPolicy.currentDirectory("com.codex.eduke32.debug").equals("Launcher-shared"));
        require(ScopedBackupPolicy.previousDirectory("com.codex.eduke32").equals("Launcher"));
        require(ScopedBackupPolicy.previousDirectory("com.codex.eduke32.debug").equals("Launcher-debug"));
        require(ScopedBackupPolicy.currentName("presets").equals("presets.json"));
        require(ScopedBackupPolicy.currentName("layout").equals("touch-layout.json"));
        try { ScopedBackupPolicy.currentName("bat-"+"0".repeat(64)); throw new AssertionError(); }
        catch(java.io.IOException expected) { }
        require(ScopedBackupPolicy.currentFile(Map.of("presets.json",x),"presets.json")==x);
        require(ScopedBackupPolicy.currentFile(Map.of("touch-layout.json",y),"presets.json")==null);
        try { ScopedBackupPolicy.currentFile(Map.of("PRESETS.JSON",x,"presets.json",y),"presets.json"); throw new AssertionError(); }
        catch(java.io.IOException expected) { }
        String newer=ScopedBackupPolicy.name("presets",1798039200001L,x);
        require(Arrays.equals(ScopedBackupPolicy.newestSnapshot("presets",Map.of(n,x,newer,y),data->data),x));
        System.out.println("ScopedBackupPolicyTest passed");
    }
}

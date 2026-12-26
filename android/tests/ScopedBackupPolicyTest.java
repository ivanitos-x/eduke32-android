package com.codex.eduke32;
import java.nio.charset.StandardCharsets;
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
        System.out.println("ScopedBackupPolicyTest passed");
    }
}

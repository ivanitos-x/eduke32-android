package com.codex.eduke32;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Arrays;

public final class ShadowLaunchTest {
    public static void main(String[] args) throws Exception {
        Path root=Files.createTempDirectory("shadow-launch");
        GamePreset sw=GamePreset.SHADOWWARRIOR;
        Files.write(root.resolve("Test.map"),new byte[]{1});
        byte[] demo=new byte[256];
        System.arraycopy("Test.map".getBytes(),0,demo,0,8);
        demo[16]=1;
        Files.write(root.resolve("clip.dmo"),demo);
        Files.createDirectory(root.resolve("Music"));
        Files.writeString(root.resolve("Music/Track02.FLAC"),"fLaC123456789");
        Files.writeString(root.resolve("Track03.ogg"),"OggS123456789");
        Files.writeString(root.resolve("Music/254MM.MID"),"MThd123456789012345678901234567890123456789");
        assert BatchLaunch.read("eduke32 -music music/254mm.mid",root.toFile(),sw).args.equals(Arrays.asList("-music","Music/254MM.MID"));
        assert BatchLaunch.read("eduke32 ",root.toFile(),sw).args.isEmpty();
        assert BatchLaunch.read("voidsw -map test.map -music music/track02.flac",root.toFile(),sw)
                .args.equals(Arrays.asList("-music","Music/Track02.FLAC","-map","Test.map"));
        assert BatchLaunch.read("sw.exe -d clip.dmo -music Track03.ogg",root.toFile(),sw)
                .args.equals(Arrays.asList("-music","Track03.ogg","-dpclip.dmo"));
        for(String bad:new String[]{"-map ../x.map","-d clip.dmo -map Test.map","-d missing.dmo"}){
            try { BatchLaunch.read("eduke32 "+bad,root.toFile(),sw); throw new AssertionError(bad); }
            catch(java.io.IOException expected){}
        }
        System.out.println("Shadow launch tests passed");
    }
}

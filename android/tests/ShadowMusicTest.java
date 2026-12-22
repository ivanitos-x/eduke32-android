package com.codex.eduke32;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

final class ShadowMusicTest {
    private static List<String> names(ShadowMusic music,int n){
        List<String> result=new ArrayList<>();
        music.candidates(n).forEach(result::add);
        return result;
    }

    public static void main(String[] args)throws Exception {
        Path root=Files.createTempDirectory("sw-soundtrack");
        Files.createDirectory(root.resolve("MUSIC"));
        Files.writeString(root.resolve("MUSIC/Track02.FLAC"),"fLaC123456789");
        Files.writeString(root.resolve("Track02.ogg"),"OggS123456789");
        Files.writeString(root.resolve("Track3.flac"),"fLaC123456789");
        Files.writeString(root.resolve("Track14.flac"),"invalid format");
        ShadowMusic tracks=new ShadowMusic(root.toFile(),null);
        assert names(tracks,2).equals(Arrays.asList("MUSIC/Track02.FLAC","Track02.ogg"));
        assert names(tracks,3).equals(Arrays.asList("Track3.flac"));
        assert names(tracks,14).isEmpty() && names(tracks,-1).isEmpty();
        assert names(new ShadowMusic(root.toFile(),"Track02.ogg"),3).equals(Arrays.asList("Track02.ogg"));
        System.out.println("VoidSW track mapping and fallback order passed");
    }
}

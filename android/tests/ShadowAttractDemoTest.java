package com.codex.eduke32;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public final class ShadowAttractDemoTest{
    static int n;
    static void check(boolean ok){if(!ok)throw new AssertionError("test "+(n+1));n++;}
    public static void main(String[] args)throws Exception{
        ResourceTree root=ResourceTree.local(new File(args[0]));
        File asset=new File(args[1]);
        check(ShadowAttractDemo.normal(new String[0]));
        check(ShadowAttractDemo.normal(new String[]{"-android-sw-addon=wanton:x"}));
        check(ShadowAttractDemo.normal(new String[]{"-android-sw-addon=dragon:x"}));
        check(!ShadowAttractDemo.normal(new String[]{"-dpfoo.dmo"}));
        check(!ShadowAttractDemo.normal(new String[]{"-map","foo.map"}));
        check(!ShadowAttractDemo.normal(new String[]{"-android-sw-addon=unknown:x"}));
        check(!ShadowAttractDemo.normal(new String[]{"-android-sw-addon=wanton:x","-map"}));
        check(ShadowAttractDemo.compatible(root,new String[0]));
        check(ShadowAttractDemo.compatible(root,new String[]{"-android-sw-addon=wanton:"+new File(args[0],"WT.GRP").getAbsolutePath()}));
        check(ShadowAttractDemo.compatible(root,new String[]{"-android-sw-addon=dragon:"+new File(args[0],"dragon").getAbsolutePath()}));
        check(ShadowAttractDemo.compatible(root,new String[]{"-android-sw-addon=wanton:saf://WT.GRP"}));
        check(ShadowAttractDemo.compatible(root,new String[]{"-android-sw-addon=dragon:saf://dragon"}));
        check(!ShadowAttractDemo.compatible(root,new String[]{"-dpfoo.dmo"}));
        Path files=Files.createTempDirectory("sw-attract-test");
        File profile=Files.createDirectories(files.resolve(".config/eduke32/presets/shadowwarrior")).toFile();
        File addon=Files.createDirectories(profile.toPath().resolve("addons/dragon")).toFile();
        try(InputStream in=new FileInputStream(asset)){check(ShadowAttractDemo.prepare(files.toFile(),profile,in));}
        check(Arrays.equals(Files.readAllBytes(asset.toPath()),Files.readAllBytes(new File(profile,ShadowAttractDemo.NAME).toPath())));
        try(InputStream in=new ByteArrayInputStream(new byte[0])){check(ShadowAttractDemo.prepare(files.toFile(),profile,in));}
        try(InputStream in=new FileInputStream(asset)){check(ShadowAttractDemo.prepare(files.toFile(),addon,in));}
        try(InputStream in=new FileInputStream(asset)){check(!ShadowAttractDemo.prepare(files.toFile(),files.toFile(),in));}
        File existing=new File(addon,ShadowAttractDemo.NAME);
        Files.write(existing.toPath(),new byte[]{1,2,3});
        try(InputStream in=new FileInputStream(asset)){check(!ShadowAttractDemo.prepare(files.toFile(),addon,in));}
        check(Arrays.equals(Files.readAllBytes(existing.toPath()),new byte[]{1,2,3}));
        File bad=Files.createDirectories(files.resolve(".config/eduke32/bad")).toFile();
        try(InputStream in=new ByteArrayInputStream(new byte[ShadowAttractDemo.SIZE])){check(!ShadowAttractDemo.prepare(files.toFile(),bad,in));}
        check(!new File(bad,ShadowAttractDemo.NAME).exists());
        ResourceTree missing=ResourceTree.local(files.toFile());
        check(!ShadowAttractDemo.compatible(missing,new String[0]));
        System.out.println(n+" SW built-in demo checks passed");
    }
}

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
        // Synthetic bytes with the expected size and CRC, never a playable map.
        byte[] synthetic=new byte[172022];
        System.arraycopy(new byte[]{38,-86,-80,116},0,synthetic,synthetic.length-4,4);
        Path folder=Files.createDirectory(files.resolve("loose"));
        try(DataOutputStream out=new DataOutputStream(Files.newOutputStream(folder.resolve("SW.GRP")))){
            out.writeBytes("KenSilverman");
            out.writeInt(Integer.reverseBytes(1));
            out.writeBytes("$BULLET.MAP");
            out.writeByte(0);
            out.writeInt(Integer.reverseBytes(synthetic.length));
            out.write(synthetic);
        }
        ResourceTree local=ResourceTree.local(folder.toFile());
        Path map=folder.resolve("$bullet.map");
        Files.write(map,new byte[synthetic.length]);
        check(!ShadowAttractDemo.compatible(local,new String[0]));
        Files.write(map,synthetic);
        check(ShadowAttractDemo.compatible(local,new String[0]));
        File profile=Files.createDirectories(files.resolve(".config/eduke32/presets/shadowwarrior")).toFile();
        Path override=profile.toPath().resolve("$Bullet.map");
        Files.write(override,new byte[synthetic.length]);
        try(InputStream in=new FileInputStream(asset)){check(!ShadowAttractDemo.prepare(files.toFile(),profile,in));}
        check(!new File(profile,ShadowAttractDemo.NAME).exists());
        Files.write(override,synthetic);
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
        Files.write(override,new byte[synthetic.length]);
        try(InputStream in=new FileInputStream(asset)){check(!ShadowAttractDemo.prepare(files.toFile(),profile,in));}
        File bad=Files.createDirectories(files.resolve(".config/eduke32/bad")).toFile();
        try(InputStream in=new ByteArrayInputStream(new byte[ShadowAttractDemo.SIZE])){check(!ShadowAttractDemo.prepare(files.toFile(),bad,in));}
        check(!new File(bad,ShadowAttractDemo.NAME).exists());
        ResourceTree missing=ResourceTree.local(files.toFile());
        check(!ShadowAttractDemo.compatible(missing,new String[0]));
        System.out.println(n+" SW built-in demo checks passed");
    }
}

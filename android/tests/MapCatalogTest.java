package com.codex.eduke32;

import java.io.*;
import java.nio.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;

public class MapCatalogTest {
    static Path root;
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    static byte[] ascii(String s){return s.getBytes(java.nio.charset.StandardCharsets.US_ASCII);}
    static void grp(String file,String... names)throws Exception{
        ByteBuffer b=ByteBuffer.allocate(16+17*names.length).order(ByteOrder.LITTLE_ENDIAN);
        b.put(ascii("KenSilverman")).putInt(names.length);
        for(int i=0;i<names.length;i++){
            b.put(ascii(names[i]));
            b.position(28+16*i);
            b.putInt(1);
        }
        Files.write(root.resolve(file),b.array());
    }
    static void rff(int version)throws Exception{
        ByteBuffer b=ByteBuffer.allocate(96).order(ByteOrder.LITTLE_ENDIAN);
        b.put(ascii("RFF\032")).putShort((short)version).putShort((short)0).putInt(48).putInt(1);
        b.position(64); b.putInt(32).putInt(1);
        b.position(81); b.put(ascii("MAPE1M1"));
        if(version>=768)for(int i=0;i<48;i++)b.array()[48+i]^=(byte)((48*((version&255)+1)+i)>>1);
        Files.write(root.resolve("BLOOD.RFF"),b.array());
    }
    static List<String> hints(GamePreset game,String prefix)throws Exception{
        ArgumentHints h=new ArgumentHints(prefix,prefix.length(),root.toFile(),game,true);
        for(String item:h.items){
            String cmd=prefix.substring(0,h.start)+h.insert(item);
            List<String> args=BatchLaunch.read(cmd,root.toFile(),game).args;
            check(args.get(args.size()-2).equals("-map") && args.get(args.size()-1).equals(item));
        }
        return h.items;
    }
    public static void main(String[] ignored)throws Exception{
        root=Files.createTempDirectory(Paths.get("build/check"),"synthetic");
        check(BatchLaunch.scripts(root.toFile()).length==0);
        Files.write(root.resolve("first.BAT"),ascii("eduke32"));
        check(Arrays.equals(BatchLaunch.scripts(root.toFile()),new String[]{"first.BAT"}));
        Files.write(root.resolve("another.bat"),ascii("eduke32"));
        Files.write(root.resolve("ignored.cmd"),ascii("eduke32"));
        Files.createDirectory(root.resolve("dir.bat"));
        check(Arrays.equals(BatchLaunch.scripts(root.toFile()),new String[]{"another.bat","first.BAT"}));
        try{BatchLaunch.scripts(root.resolve("missing").toFile());throw new AssertionError();}
        catch(IOException expected){}
        grp("DUKE3D.GRP","A.MAP","space 1.map","ART.TXT","DUP.MAP","old.map","OLD.MAP");
        grp("BloodCM.grp","CM.MAP");
        grp("REDNECK.GRP","RR.MAP");
        grp("STUFF.DAT","LEV1.MAP");
        grp("unmounted.grp","BAD.MAP");
        grp("extra.grp","a.map","B.MAP");
        Files.write(root.resolve("dup.map"),new byte[]{1});
        Files.write(root.resolve("loose map.MAP"),new byte[]{1});
        Files.write(root.resolve("junk.txt"),new byte[]{1});
        String p="eduke32 -map ";
        for(int version:new int[]{512,768,769}){
            rff(version);
            check(hints(GamePreset.NBLOOD,p).equals(Arrays.asList("dup.map","E1M1.MAP","loose map.MAP")));
        }
        check(hints(GamePreset.EXHUMED,p+"lev").equals(Arrays.asList("LEV1.MAP")));
        check(hints(GamePreset.REDNECK,p+"r").equals(Arrays.asList("RR.MAP")));
        check(hints(GamePreset.BLOODCM,p+"c").equals(Arrays.asList("CM.MAP")));
        check(hints(GamePreset.DUKE3D,p).equals(Arrays.asList("A.MAP","dup.map","loose map.MAP","OLD.MAP","space 1.map")));
        check(hints(GamePreset.DUKE3D,p+"\"space ").equals(Arrays.asList("space 1.map")));
        check(hints(GamePreset.DUKE3D,"eduke32 -g extra.grp -map a").equals(Arrays.asList("a.map")));
        Files.createDirectories(root.resolve("autoload"));
        grp("autoload/custom.grp","AUTO.MAP");
        check(hints(GamePreset.DUKE3D,p+"auto").isEmpty());
        Files.write(root.resolve("eduke32.cfg"),ascii("[Setup]\nNoAutoLoad = 0\n"));
        check(hints(GamePreset.DUKE3D,p+"auto").equals(Arrays.asList("AUTO.MAP")));
        check(BatchLaunch.read(p+"BAD.MAP",root.toFile(),GamePreset.DUKE3D).args.isEmpty());
        try{BatchLaunch.read(p+"../bad.map",root.toFile(),GamePreset.DUKE3D);throw new AssertionError();}
        catch(IOException expected){}
        try(ZipOutputStream z=new ZipOutputStream(Files.newOutputStream(root.resolve("STUFF.DAT")))){
            for(String name:new String[]{"lev 2.map","../bad.map","art.dat"}){
                z.putNextEntry(new ZipEntry(name));z.write(1);z.closeEntry();
            }
        }
        check(hints(GamePreset.EXHUMED,p+"lev").equals(Arrays.asList("lev 2.map")));
        Files.write(root.resolve("STUFF.DAT"),ascii("KenSilvermanxxxx"));
        check(hints(GamePreset.EXHUMED,p+"lev").isEmpty());
        check(BatchLaunch.suffix("test_009.bat",1).equals("test_010.bat"));
        check(BatchLaunch.suffix("test_009.BAT",1).equals("test_010.bat"));
        grp("DUKE3D.GRP","E1L1.MAP","E1 two.map");
        for(String line:new String[]{"eduke32 -map E1 -renderer polymer","eduke32 -map \"E1 old.map\" -renderer polymer"}){
            int cursor=line.indexOf("E1")+2;
            ArgumentHints h=new ArgumentHints(line,cursor,root.toFile(),GamePreset.DUKE3D,true);
            check(h.items.contains("E1 two.map"));
            check((line.substring(0,h.start)+h.insert("E1 two.map")+line.substring(h.end))
                    .equals("eduke32 -map \"E1 two.map\" -renderer polymer"));
        }
        for(int i=0;i<30;i++)Files.write(root.resolve("test"+i+".map"),new byte[]{1});
        check(hints(GamePreset.DUKE3D,p).size()==24);
    }
}

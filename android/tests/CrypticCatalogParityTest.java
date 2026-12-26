package com.codex.eduke32;

import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;

/** Characterize both launcher catalog entry points against the same scoped resources. */
public final class CrypticCatalogParityTest {
    private static final String VALID = "; Comment\n[Episode1]\nTitle=Cryptic Passage\nBloodBathOnly=0\nMap2=CP2\nMap1=CP1\n[CP1]\n[CP2]\n";
    private static final byte[] BLM = {'B','L','M',0x1a};
    private static int cases;

    private static byte[] art(int tile) {
        return ByteBuffer.allocate(25).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(1).putInt(1).putInt(tile).putInt(tile)
            .putShort((short)1).putShort((short)1).putInt(0).put((byte)0).array();
    }
    private static void check(Path parent,String label,String ini,boolean expected,String damaged) throws Exception {
        Path root=Files.createTempDirectory(parent,"fixture-");
        Files.write(root.resolve("CRYPTIC.INI"),ini.getBytes(StandardCharsets.ISO_8859_1));
        for(String name:new String[]{"CP1.MAP","CP2.MAP","CP3.MAP"})Files.write(root.resolve(name),BLM);
        for(String[] pair:new String[][]{{"TILES007.ART","CPART07.AR_"},{"TILES015.ART","CPART15.AR_"}})
            for(String name:pair)Files.write(root.resolve(name),art(pair[0].contains("007")?700:1500));
        if(damaged!=null) {
            if(damaged.equals("mismatch"))Files.write(root.resolve("CPART15.AR_"),art(1501));
            else if(damaged.equals("bad-map"))Files.write(root.resolve("CP2.MAP"),new byte[]{'B','L','M',0});
            else Files.delete(root.resolve(damaged));
        }
        ResourceTree local=ResourceTree.local(root.toFile());
        ResourceTree scoped=new ResourceTree(){
            public boolean isFile(String p)throws IOException{return local.isFile(p);}
            public boolean isDirectory(String p)throws IOException{return local.isDirectory(p);}
            public String[] list(String p)throws IOException{return local.list(p);}
            public FileInputStream open(String p)throws IOException{return local.open(p);}
        };
        for(List<AddonCatalog.Choice> choices:Arrays.asList(
                AddonCatalog.find(GamePreset.NBLOOD,root.toFile()),
                AddonCatalog.findTree(GamePreset.NBLOOD,scoped))) {
            if(choices.size()!=(expected?2:1)||choices.get(0)!=AddonCatalog.ORIGINAL)
                throw new AssertionError(label+": unexpected choice count "+choices.size());
            AddonCatalog.Choice selected=AddonCatalog.selected(choices,"cryptic");
            if(expected) {
                if(!"cryptic".equals(selected.id)||!"Cryptic Passage (CRYPTIC.INI)".equals(selected.title)||
                        !Arrays.equals(AddonCatalog.args(selected,Collections.emptyList()),new String[]{"-ini","CRYPTIC.INI"}))
                    throw new AssertionError(label+": wrong launch choice");
            } else if(selected!=AddonCatalog.ORIGINAL)throw new AssertionError(label+": fallback missing");
        }
        cases++;
    }
    public static void main(String[] args)throws Exception {
        Path parent=Files.createTempDirectory(Path.of(args[0]),"cryptic-parity-");
        check(parent,"valid unsorted map indices",VALID,true,null);
        check(parent,"case insensitive keys and sections",VALID.replace("[Episode1]","[ episode1 ]").replace("Title=Cryptic Passage"," tItLe = cryptic passage ").replace("[CP1]","[cp1]"),true,null);
        check(parent,"optional BloodBathOnly",VALID.replace("BloodBathOnly=0\n",""),true,null);
        check(parent,"duplicate index overwritten",VALID.replace("Map1=CP1","Map1=CP3\nMap1=CP1"),true,null);
        check(parent,"foreign section ignored",VALID+"[Other]\nBloodBathOnly=1\nMap1=../bad\n",true,null);
        check(parent,"nonzero BloodBathOnly",VALID.replace("BloodBathOnly=0","BloodBathOnly=1"),false,null);
        check(parent,"wrong title",VALID.replace("Cryptic Passage","Another game"),false,null);
        check(parent,"no title",VALID.replace("Title=Cryptic Passage\n",""),false,null);
        check(parent,"no Episode1",VALID.replace("Episode1","Episode2"),false,null);
        check(parent,"missing map index",VALID.replace("Map1=CP1\n",""),false,null);
        check(parent,"map index zero",VALID.replace("Map1=CP1","Map0=CP1"),false,null);
        check(parent,"map index >16",VALID.replace("Map2=CP2","Map17=CP2"),false,null);
        check(parent,"unsafe map name",VALID.replace("Map1=CP1","Map1=../CP1"),false,null);
        check(parent,"missing map section",VALID.replace("[CP2]\n",""),false,null);
        check(parent,"missing map file",VALID,false,"CP2.MAP");
        check(parent,"bad map signature",VALID,false,"bad-map");
        check(parent,"missing alternate ART",VALID,false,"CPART07.AR_");
        check(parent,"mismatched ART",VALID,false,"mismatch");
        check(parent,"missing INI",VALID,false,"CRYPTIC.INI");
        check(parent,"oversized INI",VALID+";"+"x".repeat(262144),false,null);
        System.out.println("Cryptic Passage parity: "+cases+" fixtures x 2 catalog entry points passed.");
    }
}

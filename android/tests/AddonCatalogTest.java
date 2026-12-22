package com.codex.eduke32;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public final class AddonCatalogTest {
    public static void main(String[] args)throws Exception {
        File gog=new File(args[0]);
        List<AddonCatalog.Choice> sw=AddonCatalog.find(GamePreset.SHADOWWARRIOR,gog);
        assert sw.size()==3:sw.size();
        assert sw.stream().anyMatch(x->x.id.equals("wanton"));
        assert sw.stream().anyMatch(x->x.id.equals("dragon"));
        assert AddonCatalog.args(AddonCatalog.selected(sw,"wanton"),Collections.emptyList())[0].startsWith("-android-sw-addon=wanton:");
        File empty=Files.createTempDirectory("empty-addons").toFile();
        assert AddonCatalog.find(GamePreset.SHADOWWARRIOR,empty).size()==1;
        assert AddonCatalog.find(GamePreset.NBLOOD,empty).size()==1;
        try {
            AddonCatalog.args(AddonCatalog.selected(sw,"dragon"),Arrays.asList("-map","a.map"));
            throw new AssertionError("Conflicting map must fail");
        } catch(IOException expected){}
        assert AddonCatalog.args(new AddonCatalog.Choice("cryptic","Cryptic","CRYPTIC.INI"),Collections.emptyList())[0].equals("-ini");
        if(args.length>1){ List<AddonCatalog.Choice> blood=AddonCatalog.find(GamePreset.NBLOOD,new File(args[1])); assert blood.size()==2:blood.size(); assert AddonCatalog.selected(blood,"cryptic").argument.equals("CRYPTIC.INI"); System.out.println("Detected actual Cryptic Passage on POCO"); }
        System.out.println("Addon detection: actual GOG Wanton and Twin Dragon, missing assets, direct INI, conflicts passed.");
    }
}

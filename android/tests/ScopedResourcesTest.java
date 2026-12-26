package com.codex.eduke32;
import java.io.*;
import java.nio.file.*;
import java.util.*;
import java.util.zip.*;
/** Synthetic descriptor-only provider: no local pathname is exposed to the catalog. */
public class ScopedResourcesTest {
    public static void main(String[] args)throws Exception{
        Path root=Files.createTempDirectory(Path.of(args[0]),"scoped-");
        try(ZipOutputStream z=new ZipOutputStream(Files.newOutputStream(root.resolve("random mod.pk3")))){
            for(String name:new String[]{" E1.map","GAME.CON","content/level.map","theme.mid"}){
                z.putNextEntry(new ZipEntry(name));
                z.write(name.endsWith(".mid")?new byte[]{77,84,104,100,0,0,0,6,0,0,0,1,0,96}:new byte[]{1,2,3});
                z.closeEntry();
            }
        }
        Files.writeString(root.resolve("launch.bat"),"eduke32 -g \"random mod.pk3\" -x GAME.CON -map content/level.map");
        ResourceTree local=ResourceTree.local(root.toFile());
        ResourceTree descriptorOnly=new ResourceTree(){
            public boolean isFile(String p)throws IOException{return local.isFile(p);}
            public boolean isDirectory(String p)throws IOException{return local.isDirectory(p);}
            public String[] list(String p)throws IOException{return local.list(p);}
            public FileInputStream open(String p)throws IOException{return local.open(p);}
        };
        String source=descriptorOnly.readText("launch.bat",65536);
        BatchLaunch parsed=BatchLaunch.parseTree(source,descriptorOnly,GamePreset.DUKE3D,true,false);
        if(!parsed.warnings.isEmpty())throw new AssertionError(parsed.warnings);
        if(!parsed.args.contains("-g"+"random mod.pk3")||!parsed.args.contains("-xGAME.CON")||!parsed.args.contains("content/level.map"))throw new AssertionError(parsed.args);
        String query="eduke32 -g \"random mod.pk3\" -map ";
        ArgumentHints hints=new ArgumentHints(query,query.length(),descriptorOnly,GamePreset.DUKE3D,true,true);
        if(!hints.items.contains("content/level.map")||!hints.archived.contains("content/level.map"))throw new AssertionError(hints.items);
        MapCatalog music=MapCatalog.loadTree(descriptorOnly,GamePreset.DUKE3D,Arrays.asList("-grandom mod.pk3"),"-music",false);
        if(!music.names.containsKey("theme.mid"))throw new AssertionError(music.names);
        try{descriptorOnly.open("../launch.bat");throw new AssertionError("Scope escape");}catch(IOException expected){}
        if(args.length>1){
            ResourceTree files=ResourceTree.local(new File(args[1]));
            ResourceTree scopedAddon=new ResourceTree(){
                public boolean isFile(String p)throws IOException{return files.isFile(p);}
                public boolean isDirectory(String p)throws IOException{return files.isDirectory(p);}
                public String[] list(String p)throws IOException{return files.list(p);}
                public FileInputStream open(String p)throws IOException{return files.open(p);}
            };
            List<AddonCatalog.Choice> choices=AddonCatalog.findTree(GamePreset.SHADOWWARRIOR,scopedAddon);
            if(choices.size()!=3)throw new AssertionError("Scoped SW addons: "+choices.size());
            for(String id:new String[]{"wanton","dragon"}){
                AddonCatalog.Choice choice=AddonCatalog.selected(choices,id);
                if(!choice.argument.startsWith("saf://"))throw new AssertionError(choice.argument);
            }
            System.out.println("Scoped Wanton and Twin Dragon detected using actual GOG data");
        }
        System.out.println("Scoped descriptor catalog, argument editor, ZIP and BAT match original behavior");
    }
}

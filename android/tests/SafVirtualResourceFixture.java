package com.codex.eduke32;
import java.nio.file.*;
import java.util.*;
import java.io.*;

/** Build synthetic files only, and export the actual Java SAF policy answers
 * for the native VFS test bridge. No Android provider or user files are read. */
public final class SafVirtualResourceFixture {
    static final String PROFILE="/data/user/0/com.codex.eduke32.saf/files/profile";
    static final String[] DIRS={"DukePlus","Imperium"};
    static void put(Path root,String relative,String content)throws IOException{
        Path p=root.resolve(relative);
        Files.createDirectories(p.getParent());
        Files.writeString(p,content);
    }
    static Path find(Path root,String request)throws IOException{
        for(String candidate:SafPathSearch.candidates(request,DIRS,PROFILE)){
            Path p=root;
            for(String piece:candidate.split("/")){
                if(piece.isEmpty())continue;
                if(!Files.isDirectory(p)){p=null;break;}
                Path exact=p.resolve(piece);
                if(Files.exists(exact)){p=exact;continue;}
                try(var children=Files.list(p)){
                    List<Path> same=children.filter(x->x.getFileName().toString().equalsIgnoreCase(piece)).toList();
                    p=same.size()==1?same.get(0):null;
                }
                if(p==null)break;
            }
            if(p!=null&&Files.isRegularFile(p))return p;
        }
        return null;
    }
    public static void main(String[] args)throws Exception{
        Path root=Path.of(args[0]);
        Files.createDirectories(root);
        put(root,"DUKE3D.GRP","synthetic GRP marker");
        put(root,"DukePlus/dukeplus.def","include d1.def\ninclude d2.def\ninclude d3.def\ninclude d4.def\n");
        for(int i=1;i<=4;i++)put(root,"DukePlus/d"+i+".def","// synthetic");
        put(root,"Imperium/prologue.map","fixture-map");
        put(root,"Imperium/ie3.ogg","fixture-ogg"); // path/read sentinel, not music
        put(root,"Imperium/E1L1.MAP","fixture-usermap");
        put(root,"DukePlus/DUKEPLUS_RESOURCES/GRAPHICS/railtailx3.MD3","IDP3fixture");
        put(root,"Imperium/rel/level.map","fixture-nested");
        // Decoys in tree must never let OS-absolute or traversal requests retry.
        put(root,"sdcard/private","blocked");
        put(root,"data/private","blocked");
        put(root,"storage/private","blocked");
        put(root,"secret.map","blocked");
        put(root,"DukePlus/private-profile.map","fixture-profile");
        // Verify real batch parsing retains both sibling search-directory flags
        // consumed by LauncherActivity.dispatch's saf_search_dirs collection.
        BatchLaunch launch=BatchLaunch.parseTree("eduke32 -game_dir DukePlus -j Imperium",ResourceTree.local(root.toFile()),GamePreset.DUKE3D,true,false);
        if(!launch.warnings.isEmpty() || !launch.args.contains("-game_dir") ||
            !launch.args.contains("DukePlus") || !launch.args.contains("-jImperium"))
            throw new AssertionError("Sibling search paths not propagated: "+launch.args+" "+launch.warnings);
        String[] requests={"/prologue.map","prologue.map","/ie3.ogg","ie3.ogg","\\E1L1.MAP","E1L1.MAP",
            "/rel/level.map","rel/level.map","DUKEPLUS_RESOURCES/graphics/railtailx3.md3",
            "imperium/models/railtailx3.md3","/sdcard/private","sdcard/private","/data/private","data/private",
            "/storage/private","storage/private","/../secret.map","../secret.map","secret.map",
            "//prologue.map","/./prologue.map","/bad:map","/archived.map","archived.map",
            PROFILE+"/DukePlus/private-profile.map","DukePlus/private-profile.map",
            "/data/data/com.codex.eduke32.saf/files/profile/DukePlus/private-profile.map"};
        try(BufferedWriter w=Files.newBufferedWriter(Path.of(args[1]))){
            for(String request:requests){
                Path p=find(root,request);
                if(p!=null)w.write(request+"\t"+p.toAbsolutePath()+"\n");
            }
        }
        for(String request:new String[]{"/prologue.map","/ie3.ogg","\\E1L1.MAP","/sdcard/private","/../secret.map","//prologue.map"})
            if(find(root,request)!=null)throw new AssertionError("Java absolute policy changed: "+request);
        if(find(root,"prologue.map")==null || find(root,"ie3.ogg")==null || find(root,"E1L1.MAP")==null)
            throw new AssertionError("Search directories lost");
        if(find(root,"imperium/models/railtailx3.md3")!=null)throw new AssertionError("Invented model location");
        System.out.println("PASS actual SafPathSearch scoped directory fixture");
    }
}

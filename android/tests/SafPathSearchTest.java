package com.codex.eduke32;
import java.nio.file.*;
import java.util.*;
import java.util.regex.*;
public class SafPathSearchTest {
    private static final String[] DIRS={"DukePlus"};
    private static final String PROFILE="/data/user/0/com.codex.eduke32.saf/files/profile";
    static void expect(String name,String... expected) {
        List<String> actual=SafPathSearch.candidates(name,DIRS,PROFILE);
        if(!actual.equals(Arrays.asList(expected))) throw new AssertionError(name+":"+actual);
    }
    static Path find(Path root,String name) throws Exception {
        for(String candidate:SafPathSearch.candidates(name,DIRS,PROFILE)){
            Path f=root;
            for(String piece:candidate.split("/")){
                if(piece.isEmpty())continue;
                if(!Files.isDirectory(f)){f=null;break;}
                Path exact=f.resolve(piece);
                if(Files.exists(exact)){f=exact;continue;}
                try(var entries=Files.list(f)){
                    f=entries.filter(x->x.getFileName().toString().equalsIgnoreCase(piece)).findFirst().orElse(null);
                }
                if(f==null)break;
            }
            if(f!=null&&Files.isRegularFile(f))return f;
        }
        return null;
    }
    public static void main(String[] args)throws Exception{
        expect("dukeplus.def","dukeplus.def","DukePlus/dukeplus.def");
        expect("DUKEPLUS_RESOURCES\\GRAPHICS/../GRAPHICS/tilefromtexture/dptiles.def","DUKEPLUS_RESOURCES/GRAPHICS/tilefromtexture/dptiles.def","DukePlus/DUKEPLUS_RESOURCES/GRAPHICS/tilefromtexture/dptiles.def");
        expect("../DUKE3D.GRP","DUKE3D.GRP");
        expect("../../private");
        expect("/sdcard/private");
        expect(PROFILE+"/DukePlus/dukeplus.def","DukePlus/dukeplus.def");
        expect("/data/data/com.codex.eduke32.saf/files/profile/DukePlus/dukeplus.def","DukePlus/dukeplus.def");
        expect(PROFILE+"/../../secret");
        Path root=Path.of(args[0]);
        if(find(root,"DUKE3D.GRP")==null)throw new AssertionError("No fixture GRP");
        Path def=find(root,"dukeplus.def");
        if(def==null)throw new AssertionError("No main DEF");
        Matcher m=Pattern.compile("(?im)^include\\s+([^\\s]+)").matcher(Files.readString(def,java.nio.charset.StandardCharsets.ISO_8859_1));
        int found=0,missing=0;
        while(m.find()){
            String name=m.group(1);
            if(find(root,name)==null){System.out.println("Absent in original mod data: "+name);missing++;}
            else {System.out.println("Found: "+name);found++;}
        }
        if(found<4)throw new AssertionError("Unresolved mod include");
        System.out.println("Scoped paths tested against actual Duke Plus data: "+found+" includes available, "+missing+" absent");
    }
}

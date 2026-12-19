package com.codex.eduke32;

import java.io.*;
import java.nio.file.*;

public class RealArchiveTest {
    public static void main(String[] args)throws Exception{
        File root=new File(args[0]);
        for(String flag:new String[]{"-d","-music","-map"}){
            String cmd="eduke32 "+flag+" ";
            ArgumentHints h=new ArgumentHints(cmd,cmd.length(),root,GamePreset.DUKE3D,true);
            System.out.println(flag+" archive count "+h.archived.size());
            if(flag.equals("-d"))for(int i=1;i<=3;i++)
                check(h.archived.contains("DEMO"+i+".DMO"));
            if(flag.equals("-music"))check(!h.archived.isEmpty());
            if(flag.equals("-map"))cmd+="e3";
            else cmd+=h.archived.iterator().next();
            h=new ArgumentHints(cmd,cmd.length(),root,GamePreset.DUKE3D,true);
            check(!h.items.isEmpty());
            if(flag.equals("-map")){
                for(String item:h.items)check(item.regionMatches(true,0,"e3",0,2));
            }else check(BatchLaunch.read(cmd,root,GamePreset.DUKE3D).warnings.isEmpty());
        }
        File dir=Files.createTempDirectory(Paths.get(args[1]),"save").toFile();
        File recovery=Files.createDirectory(dir.toPath().resolve("Documents")).toFile();
        File f=new File(dir,"x.bat"), backup=new File(recovery,"x.bat.previous");
        StorageText.saveBatch(f,"old",recovery);
        StorageText.saveBatch(f,"new",recovery);
        check(!backup.exists() && StorageText.read(f).equals("new"));
        StorageText.write(backup,"previous");
        try{StorageText.saveBatch(f,"lost",recovery);throw new AssertionError();}
        catch(IOException expected){}
        check(StorageText.read(backup).equals("previous") && StorageText.read(f).equals("new"));
    }
    static void check(boolean ok){if(!ok)throw new AssertionError();}
}

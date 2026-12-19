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
    }
    static void checkBatchRecovery(Path scratch)throws Exception {
        File dir=Files.createTempDirectory(scratch,"save").toFile();
        File recovery=Files.createDirectory(dir.toPath().resolve("Documents")).toFile();
        File f=new File(dir,"x.bat"), backup=new File(StorageText.batchBackups(dir,recovery),"x.bat");
        StorageText.saveBatch(f,"old",recovery);
        StorageText.saveBatch(f,"new",recovery);
        check(StorageText.read(backup).equals("new") && StorageText.read(f).equals("new"));
        File unavailable=new File(dir,"unavailable Documents");
        StorageText.write(unavailable,"storage unavailable");
        try{StorageText.saveBatch(f,"lost",unavailable);throw new AssertionError();}
        catch(IOException expected){}
        try{StorageText.saveBatch(f,new String(new char[65537]),recovery);throw new AssertionError();}
        catch(IOException expected){}
        check(StorageText.read(backup).equals("new") && StorageText.read(f).equals("new"));
        check(f.delete());
        StorageText.restoreBatch(f,recovery);
        check(StorageText.read(f).equals("new"));
        try{StorageText.restoreBatch(f,recovery);throw new AssertionError();}
        catch(IOException expected){}
    }
    static void check(boolean ok){if(!ok)throw new AssertionError();}
}

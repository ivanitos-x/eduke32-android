package com.codex.eduke32;
import java.io.*;
public class ArgumentsTest {
 public static void main(String[] a)throws Exception{
    File root=new File(a[0]);
    File dir=new File(root,"mods");
    dir.mkdirs();
    java.nio.file.Files.write(new File(dir,"demo one.dmo").toPath(),EditorResourcesTest.header(117));
    BatchLaunch r=BatchLaunch.read("@echo off\ncd /d %~dp0mods\nset demo=demo one.dmo\neduke32 -d \"%demo%\" -j missing -debug -map",root,GamePreset.DUKE3D);
    if(!r.args.toString().equals("[-dmods/demo one.dmo]")||!r.debug||r.warnings.size()!=2)throw new AssertionError();
    for(String s:new String[]{"eduke32 & echo","echo off > out","x/eduke32","cd ../x\neduke32","eduke32 -j C:/tmp","eduke32 -x \"bad","eduke32 -androidsafe","eduke32 -map /tmp","eduke32 -g %PATH%"}){
        try{BatchLaunch.read(s,root,GamePreset.DUKE3D);throw new AssertionError(s);}
        catch(IOException expected){}
    }
    if(!BatchLaunch.suffix("test009.bat",1).equals("test010.bat"))throw new AssertionError();
 }
}

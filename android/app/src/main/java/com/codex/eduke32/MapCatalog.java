package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.*;

/** Read only directory records. Construct on a worker, never extract an entry. */
final class MapCatalog {
    static final int LIMIT=8192;
    final NavigableMap<String,String> names=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> zip=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> loose=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private int archives;
    private static boolean valid(String path) {
        return path.getBytes(StandardCharsets.UTF_8).length<240 && path.toLowerCase(Locale.ROOT).endsWith(".map")
                && !path.startsWith("-") && !path.startsWith("/") && !path.contains("\\")
                && !path.matches("(?s).*[\\p{Cntrl}\"&|<>^!%:].*")
                && !Arrays.asList(path.split("/")).contains("..");
    }
    private static void add(Map<String,String> to,String name) {
        if(valid(name) && (to.size()<LIMIT || to.containsKey(name))) to.put(name,name);
    }
    private static String text(byte[] b,int start,int len){
        int end=start;
        while(end<start+len && b[end]!=0)end++;
        return new String(b,start,end-start,StandardCharsets.US_ASCII);
    }
    private static long u32(byte[] b,int at){
        return (b[at]&255L)|((b[at+1]&255L)<<8)|((b[at+2]&255L)<<16)|((b[at+3]&255L)<<24);
    }
    private void archive(File f,boolean blood) throws IOException {
        if(!f.isFile() || ++archives>64)return;
        try(RandomAccessFile in=new RandomAccessFile(f,"r")){
            long length=in.length();
            byte[] header=new byte[16];
            in.readFully(header);
            if(!blood && header[0]=='P' && header[1]=='K'){
                try(ZipFile z=new ZipFile(f)){
                    Enumeration<? extends ZipEntry> entries=z.entries();
                    for(int i=0;i<65536 && entries.hasMoreElements();i++){
                        ZipEntry e=entries.nextElement();
                        if(!e.isDirectory() && e.getSize()>0 && (e.getMethod()==ZipEntry.STORED || e.getMethod()==ZipEntry.DEFLATED))add(zip,e.getName());
                    }
                }
                return;
            }
            int version=(header[4]&255)|((header[5]&255)<<8);
            if(blood){
                if(!text(header,0,4).equals("RFF\032") || (version>>8)!=2 && (version>>8)!=3)return;
            }else if(!text(header,0,12).equals("KenSilverman"))return;
            long count=u32(header,12), offset=blood?u32(header,8):16;
            int stride=blood?48:16;
            if(count>65536 || offset<16 || offset+stride*count>length)return;
            byte[] dir=new byte[(int)count*stride];
            in.seek(offset);
            in.readFully(dir);
            if(blood && version>>8==3){
                long key=offset*(1+(version&255));
                for(int i=0;i<dir.length;i++)dir[i]^=(byte)((key+i)>>1);
            }
            long data=16+dir.length;
            List<String> found=new ArrayList<>();
            for(int i=0;i<dir.length;i+=stride){
                if(blood){
                    long size=u32(dir,i+20);
                    if(size>0 && u32(dir,i+16)+size<=length && text(dir,i+33,3).equalsIgnoreCase("MAP"))
                        found.add(text(dir,i+36,8)+".MAP");
                }else{
                    long size=u32(dir,i+12);
                    data+=size;
                    if(data>length)return;
                    if(size>0)found.add(text(dir,i,12));
                }
            }
            for(String name:found)add(names,name);
        }
    }
    private void mount(File root,File f,boolean blood){
        try { archive(BatchLaunch.scoped(root,f.getName()),blood); }
        catch(IOException ignored) { /* unavailable archive */ }
    }
    private void directory(File root,String main,boolean blood,boolean mods)throws IOException{
        File[] files=root.listFiles();
        if(files==null)return;
        Arrays.sort(files,Comparator.comparing(File::getName,String.CASE_INSENSITIVE_ORDER));
        for(File f:files){
            String name=f.getName();
            if(valid(name) && f.isFile() && f.canRead()){
                try { if(BatchLaunch.scoped(root,name).length()>0)add(loose,name); }
                catch(IOException ignored){}
            }
            if(name.equalsIgnoreCase(main))mount(root,f,blood);
        }
        if(mods)groups(root,files);
    }
    private void groups(File root,File[] files){
        for(String ext:new String[]{".grp",".zip",".pk3",".pk4"})
            for(File f:files)if(f.getName().toLowerCase(Locale.ROOT).endsWith(ext))mount(root,f,false);
    }
    private void autoload(File root,String relative)throws IOException{
        File dir=BatchLaunch.scoped(root,relative);
        File[] files=dir.listFiles();
        if(files==null)return;
        Arrays.sort(files,Comparator.comparing(File::getName,String.CASE_INSENSITIVE_ORDER));
        groups(dir,files);
    }
    private static boolean autoloadEnabled(File root,GamePreset game)throws IOException{
        File config=BatchLaunch.scoped(root,game.configName);
        if(!config.isFile() || config.length()>1048576)return false;
        boolean setup=false;
        try(BufferedReader reader=new BufferedReader(new FileReader(config))){
            String line;
            while((line=reader.readLine())!=null){
                line=line.trim();
                if(line.startsWith("["))setup=line.equalsIgnoreCase("[Setup]");
                else if(setup && line.matches("(?i)NoAutoLoad\\s*=\\s*0\\s*(;.*)?"))return true;
            }
        }
        return false;
    }
    static MapCatalog load(File root,GamePreset game,List<String> args)throws IOException{
        MapCatalog result=new MapCatalog();
        if(root==null)return result;
        String main;
        switch(game){
            case NBLOOD: main="BLOOD.RFF";break;
            case EXHUMED: main="STUFF.DAT";break;
            case REDNECK: main="REDNECK.GRP";break;
            case BLOODCM: main="BloodCM.grp";break;
            default: main="DUKE3D.GRP";
        }
        result.directory(root,main,game==GamePreset.NBLOOD,false);
        boolean auto=game!=GamePreset.NBLOOD && autoloadEnabled(root,game);
        if(auto){
            result.autoload(root,"autoload");
            result.autoload(root,"autoload/"+main);
        }
        if(game==GamePreset.NBLOOD)result.directory(BatchLaunch.scoped(root,"nblood-android"),"",false,false);
        String mod=null;
        for(int i=0;i<args.size();i++){
            String arg=args.get(i);
            if(arg.equals("-game_dir"))mod=args.get(++i);
            else if(arg.startsWith("-j"))result.directory(BatchLaunch.scoped(root,arg.substring(2)),"",false,false);
        }
        if(mod!=null)result.directory(BatchLaunch.scoped(root,mod),"",false,true);
        for(int i=0;i<args.size();i++){
            String arg=args.get(i);
            if(arg.equals("-game_dir")){i++;continue;}
            if(arg.startsWith("-g")){
                result.archive(BatchLaunch.scoped(root,arg.substring(2)),false);
                if(auto)result.autoload(root,"autoload/"+arg.substring(2));
            }
        }
        result.names.putAll(result.zip);
        result.names.putAll(result.loose);
        return result;
    }
}

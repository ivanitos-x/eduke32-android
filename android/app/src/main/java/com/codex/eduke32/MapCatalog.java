package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.zip.*;

/** Read directory records and bounded format headers on a worker. No files are extracted. */
final class MapCatalog {
    static final int LIMIT=8192;
    final NavigableMap<String,String> names=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> zip=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> loose=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private int archives;
    private String kind="-map";
    private GamePreset game;
    private boolean dos;
    final Map<String,String> sources=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> looseSource=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    private final Map<String,String> zipSource=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    static boolean demoType(GamePreset game,String lower){
        switch(game){
            case SHADOWWARRIOR:return lower.endsWith(".dmo");
            case NBLOOD:return lower.endsWith(".dem");
            case EXHUMED:return lower.endsWith(".vcr");
            case BLOODCM:return lower.endsWith(".edm");
            default:return lower.endsWith(".edm") || lower.endsWith(".dmo");
        }
    }
    private boolean valid(String path) {
        String lower=path.toLowerCase(Locale.ROOT);
        boolean match;
        switch(kind){
            case "-x": match=lower.endsWith(".con");break;
            case "-h": match=lower.endsWith(".def");break;
            case "-d": match=game==GamePreset.SHADOWWARRIOR ? lower.endsWith(".dmo") && path.getBytes(StandardCharsets.UTF_8).length<16 : demoType(game,lower) && (!lower.endsWith(".dmo") || dos);break;
            case "-music": match=game==GamePreset.SHADOWWARRIOR ? lower.endsWith(".flac") || lower.endsWith(".ogg") || lower.endsWith(".mid") : game!=GamePreset.EXHUMED && lower.endsWith(".mid")
                    || game!=GamePreset.NBLOOD && (lower.endsWith(".mp3") || lower.endsWith(".ogg"));break;
            case "-midibank": match=BatchLaunch.supportsMidiBank(game) && lower.endsWith(".sf2");break;
            default: match=lower.endsWith(".map");
        }
        return match && path.getBytes(StandardCharsets.UTF_8).length<240
                && !path.startsWith("-") && !path.startsWith("/") && !path.contains("\\")
                && !path.matches("(?s).*[\\p{Cntrl}\"&|<>^!%:].*")
                && !Arrays.asList(path.split("/")).contains("..");
    }
    // Inspect a bounded prefix only. The engine still checks the full payload,
    // CON version and level availability at playback.
    private boolean compatible(String name,DataInput input,long size)throws IOException{
        String n=name.toLowerCase(Locale.ROOT);
        if(kind.equals("-map") || BatchLaunch.definition(kind))return size>0;
        // RR omits Duke's 4-byte autorun and 128-byte map name after legacydemo_t.
        if(game==GamePreset.SHADOWWARRIOR){
            if(n.endsWith(".dmo")){
                if(size<64)return false;
                byte[] header=new byte[35];
                input.readFully(header);
                String map=text(header,0,16);
                return header[16]==1 && map.length()<16 && map.toLowerCase(Locale.ROOT).endsWith(".map")
                        && text(header,19,16).length()<16;
            }
            return size>12 && input.readInt()==(n.endsWith(".mid")?0x4d546864:n.endsWith(".flac")?0x664c6143:0x4f676753);
        }
        boolean rr=game==GamePreset.REDNECK;
        int need=n.endsWith(".dmo")?(rr?543:675):n.endsWith(".edm")?36:n.endsWith(".dem")?38:12;
        if(size<need)return false;
        byte[] h=new byte[need];
        input.readFully(h);
        if(n.endsWith(".dem")){
            int version=(h[4]&255)+256*(h[5]&255);
            return size>38 && u32(h,10)>0 && u32(h,14)==1
                    && (u32(h,0)==0x1a4d4544 && version==0x115 || u32(h,0)==0x1a4d4445 && version==109);
        }
        if(n.endsWith(".vcr"))return size>=128 && h[0]>=1 && h[0]<=20;
        if(n.endsWith(".dmo")){
            long ticks=u32(h,0);
            return ticks>0 && ticks<=3600*30 && size>need && h[4]==(rr?108:117)
                && (h[5]&255)<7 && (h[6]&255)<64 && h[7]>=1 && h[7]<=4 && h[10]==1 && h[11]==0 && (rr || h[546]==0);
        }
        if(n.endsWith(".edm")){
            int version=(h[14]&255)+256*(h[15]&255);
            int base=game==GamePreset.REDNECK?342:348;
            return text(h,0,11).equals("E32SAVEGAME") && h[11]==1 && h[12]==7
                    && h[13]==8 && version>=base && version<=base+2 && u32(h,28)>0 && u32(h,32)>0;
        }
        if(n.endsWith(".mid"))return text(h,0,4).equals("MThd");
        if(n.endsWith(".ogg"))return text(h,0,4).equals("OggS") && h[4]==0;
        if(n.endsWith(".sf2"))return text(h,0,4).equals("RIFF") && text(h,8,4).equals("sfbk");
        return text(h,0,3).equals("ID3") || (h[0]&255)==255 && (h[1]&0xe6)==0xe2;
    }
    private void add(Map<String,String> to,String name,String origin,boolean ok) {
        if(!valid(name) || to.size()>=LIMIT && !to.containsKey(name))return;
        // A broken higher-priority file also shadows older entries.
        to.put(name,ok?name:null);
        (to==loose?looseSource:to==zip?zipSource:sources).put(name,origin);
    }
    private static String text(byte[] b,int start,int len){
        int end=start;
        while(end<start+len && b[end]!=0)end++;
        return new String(b,start,end-start,StandardCharsets.US_ASCII);
    }
    private static long u32(byte[] b,int at){
        return (b[at]&255L)|((b[at+1]&255L)<<8)|((b[at+2]&255L)<<16)|((b[at+3]&255L)<<24);
    }
    private void archive(ResourceTree tree,String path,boolean blood) throws IOException {
        if(!tree.isFile(path) || ++archives>64)return;
        String archiveName=path.substring(path.lastIndexOf('/')+1);
        try(ResourceReader in=new ResourceReader(tree.open(path))){
            long length=in.length();
            byte[] header=new byte[16];
            in.readFully(header);
            if(!blood && header[0]=='P' && header[1]=='K'){
                File local=tree.localFile(path);
                if(local!=null){
                    try(ZipFile z=new ZipFile(local)){
                        Enumeration<? extends ZipEntry> entries=z.entries();
                        for(int i=0;i<65536&&entries.hasMoreElements();i++){
                            ZipEntry e=entries.nextElement();
                            if(!valid(e.getName())||e.isDirectory())continue;
                            if(e.getMethod()!=ZipEntry.STORED&&e.getMethod()!=ZipEntry.DEFLATED)continue;
                            if(kind.equals("-map"))add(zip,e.getName(),archiveName,e.getSize()>0);
                            else try(DataInputStream stream=new DataInputStream(z.getInputStream(e))){
                                add(zip,e.getName(),archiveName,compatible(e.getName(),stream,e.getSize()));
                            }
                        }
                    }
                }else for(ResourceZip.Entry e:ResourceZip.entries(in)){
                    if(!valid(e.name)||e.name.endsWith("/")||e.size<=0)continue;
                    if(kind.equals("-map")||BatchLaunch.definition(kind))add(zip,e.name,archiveName,true);
                    else try(DataInputStream stream=new DataInputStream(ResourceZip.open(in,e))){
                        add(zip,e.name,archiveName,compatible(e.name,stream,e.size));
                    }catch(IOException invalid){add(zip,e.name,archiveName,false);}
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
            Map<String,Boolean> found=new LinkedHashMap<>();
            for(int i=0;i<dir.length;i+=stride){
                if(blood){
                    long size=u32(dir,i+20);
                    String type=kind.equals("-music")?"MID":kind.equals("-d")?"DEM":"MAP";
                    if(size>0 && u32(dir,i+16)+size<=length && text(dir,i+33,3).equalsIgnoreCase(type))
                        {
                        String name=text(dir,i+36,8)+"."+type;
                        byte[] prefix=new byte[(int)Math.min(38,size)];
                        in.seek(u32(dir,i+16));
                        in.readFully(prefix);
                        if((dir[i+32]&16)!=0)for(int j=0;j<prefix.length;j++)prefix[j]^=(byte)(j>>1);
                        found.put(name,compatible(name,new DataInputStream(new ByteArrayInputStream(prefix)),size));
                    }
                }else{
                    long size=u32(dir,i+12);
                    data+=size;
                    if(data>length)return;
                    String name=text(dir,i,12);
                    if(valid(name)){
                        if(!kind.equals("-map"))in.seek(data-size);
                        found.put(name,compatible(name,in,size));
                    }
                }
            }
            for(Map.Entry<String,Boolean> e:found.entrySet())add(names,e.getKey(),archiveName,e.getValue());
        }
    }
    private void mount(ResourceTree tree,String path,boolean blood){
        try { archive(tree,path,blood); } catch(IOException ignored) { }
    }
    private void directory(ResourceTree root,String base,String main,boolean blood,boolean mods)throws IOException{
        String[] files=root.list(base);
        Arrays.sort(files,String.CASE_INSENSITIVE_ORDER);
        for(String name:files){
            String path=ResourceTree.join(base,name);
            if(valid(name)&&root.isFile(path)){
                try{looseFileTree(root,path,name);}catch(IOException ignored){}
            }
            if(name.equalsIgnoreCase(main))mount(root,path,blood);
        }
        if(mods)groups(root,base,files);
    }
    String resolve(File root,String name)throws IOException{return resolveTree(ResourceTree.local(root),name);}
    String resolveTree(ResourceTree root,String name)throws IOException{
        if(root==null||name==null||name.isEmpty()||!valid(name))return null;
        if(name.indexOf('/')>=0&&!names.containsKey(name)){looseFileTree(root,name,name);return loose.get(name);}
        return names.get(name);
    }
    void looseFile(File root,String name)throws IOException{looseFileTree(ResourceTree.local(root),name,name);}
    void looseFileTree(ResourceTree root,String path,String name)throws IOException{
        if(root==null||!valid(name)||!root.isFile(path))return;
        try(ResourceReader data=new ResourceReader(root.open(path))){
            add(loose,name,"Loose file",compatible(name,data,data.length()));
        }
    }
    private void groups(ResourceTree root,String base,String[] files)throws IOException{
        for(String ext:new String[]{".grp",".zip",".pk3",".pk4"})
            for(String name:files)if(name.toLowerCase(Locale.ROOT).endsWith(ext))mount(root,ResourceTree.join(base,name),false);
    }
    private void autoload(ResourceTree root,String relative)throws IOException{
        String[] files=root.list(relative);Arrays.sort(files,String.CASE_INSENSITIVE_ORDER);groups(root,relative,files);
    }
    private static boolean autoloadEnabled(ResourceTree root,GamePreset game)throws IOException{
        if(!root.isFile(game.configName)||root.length(game.configName)>1048576)return false;
        boolean setup=false;
        try(BufferedReader reader=new BufferedReader(new StringReader(root.readText(game.configName,1048576)))){
            String line;
            while((line=reader.readLine())!=null){
                line=line.trim();
                if(line.startsWith("["))setup=line.equalsIgnoreCase("[Setup]");
                else if(setup&&line.matches("(?i)NoAutoLoad\\s*=\\s*0\\s*(;.*)?"))return true;
            }
        }
        return false;
    }
    static MapCatalog load(File root,GamePreset game,List<String> args)throws IOException{
        return load(root,game,args,"-map",false);
    }
    static MapCatalog load(File root,GamePreset game,List<String> args,String kind,boolean script)throws IOException{
        return loadTree(ResourceTree.local(root),game,args,kind,script);
    }
    static MapCatalog loadTree(ResourceTree root,GamePreset game,List<String> args)throws IOException{
        return loadTree(root,game,args,"-map",false);
    }
    static MapCatalog loadTree(ResourceTree root,GamePreset game,List<String> args,String kind,boolean script)throws IOException{
        MapCatalog result=new MapCatalog();
        result.kind=kind;
        result.game=game;
        result.dos=game==GamePreset.REDNECK || game==GamePreset.DUKE3D && !script;
        if(root==null)return result;
        String main;
        switch(game){
            case NBLOOD: main=kind.equals("-music")?"SOUNDS.RFF":"BLOOD.RFF";break;
            case EXHUMED: main="STUFF.DAT";break;
            case REDNECK: main="REDNECK.GRP";break;
            case SHADOWWARRIOR: main=kind.equals("-music")?"":"SW.GRP";break;
            case BLOODCM: main="BloodCM.grp";break;
            default: main="DUKE3D.GRP";
        }
        result.directory(root,"",main,game==GamePreset.NBLOOD,false);
        boolean auto=game!=GamePreset.SHADOWWARRIOR && game!=GamePreset.NBLOOD && autoloadEnabled(root,game);
        if(auto){
            result.autoload(root,"autoload");
            result.autoload(root,"autoload/"+main);
        }
        if(game==GamePreset.NBLOOD)result.directory(root,"nblood-android","",false,false);
        String mod=null;
        for(int i=0;i<args.size();i++){
            String arg=args.get(i);
            if(arg.equals("-game_dir"))mod=args.get(++i);
            else if(arg.startsWith("-j"))result.directory(root,ResourceTree.relative(arg.substring(2)),"",false,false);
        }
        if(mod!=null)result.directory(root,ResourceTree.relative(mod),"",false,true);
        for(int i=0;i<args.size();i++){
            String arg=args.get(i);
            if(arg.equals("-game_dir")){i++;continue;}
            if(arg.startsWith("-g")){
                result.archive(root,ResourceTree.relative(arg.substring(2)),false);
                if(auto)result.autoload(root,"autoload/"+arg.substring(2));
            }
        }
        if(kind.equals("-music")){
            String folder="music";
            if(game==GamePreset.SHADOWWARRIOR){
                String[] dirs=root.list("");
                if(dirs!=null)for(String dir:dirs)if(dir.equalsIgnoreCase("music"))folder=dir;
            }
            for(String track:root.list(folder))result.looseFileTree(root,ResourceTree.join(folder,track),folder+"/"+track);
        }
        result.sources.putAll(result.zipSource);
        result.sources.putAll(result.looseSource);
        result.names.putAll(result.zip);
        result.names.putAll(result.loose);
        result.names.values().removeAll(Collections.singleton(null));
        return result;
    }
}

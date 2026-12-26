package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;

/** Recognized expansions only; never infer an episode from a stray MAP file. */
final class AddonCatalog {
    static final class Choice {
        final String id,title,argument;
        Choice(String id,String title,String argument){this.id=id;this.title=title;this.argument=argument;}
    }
    static final Choice ORIGINAL=new Choice("original","Original game","");
    static File child(File dir,String name){
        if(dir==null)return null;
        File[] list=dir.listFiles();if(list==null)return null;
        for(File f:list)if(f.getName().equalsIgnoreCase(name))try{
            File canonical=f.getCanonicalFile();
            if(canonical.getParentFile().equals(dir.getCanonicalFile()))return canonical;
        }catch(IOException ignored){}
        return null;
    }
    static boolean prefix(File f,byte[] wanted){
        if(f==null || !f.isFile() || !f.canRead() || f.length()<wanted.length)return false;
        try(DataInputStream in=new DataInputStream(new FileInputStream(f))){
            byte[] b=new byte[wanted.length];in.readFully(b);return Arrays.equals(b,wanted);
        }catch(IOException e){return false;}
    }
    private static int le(RandomAccessFile f)throws IOException{return Integer.reverseBytes(f.readInt());}
    private static int[] art(File file){
        if(file==null || !file.isFile())return null;
        try(RandomAccessFile in=new RandomAccessFile(file,"r")){
            if(in.length()<16 || le(in)!=1)return null;le(in);
            int start=le(in),end=le(in),n=end-start+1;
            if(start<0 || end<start || end>=30720 || n>1024)return null;
            int[] w=new int[n];for(int i=0;i<n;i++)w[i]=Short.toUnsignedInt(Short.reverseBytes(in.readShort()));
            long size=16L+8L*n;for(int i=0;i<n;i++)size+=(long)w[i]*Short.toUnsignedInt(Short.reverseBytes(in.readShort()));
            return size<=in.length()?new int[]{start,end}:null;
        }catch(IOException|RuntimeException e){return null;}
    }
    /**
     * Storage-independent INI interpretation. Each caller still opens its own
     * files and validates MAP signatures in its own namespace.
     */
    private static CrypticMaps parseCryptic(BufferedReader reader)throws IOException{
        TreeMap<Integer,String> maps=new TreeMap<>();
        HashSet<String> sections=new HashSet<>();
        boolean ep=false;String title=null;
        String line;while((line=reader.readLine())!=null){
            line=line.trim();if(line.startsWith(";") || line.isEmpty())continue;
            if(line.startsWith("[") && line.endsWith("]")){
                String section=line.substring(1,line.length()-1).trim();ep=section.equalsIgnoreCase("Episode1");
                sections.add(section.toUpperCase(Locale.ROOT));continue;
            }
            if(!ep)continue;
            int equal=line.indexOf('=');if(equal<0)continue;
            String key=line.substring(0,equal).trim(),value=line.substring(equal+1).trim();
            if(key.equalsIgnoreCase("BloodBathOnly") && !value.equals("0"))return null;
            if(key.equalsIgnoreCase("Title"))title=value;
            if(key.matches("(?i)Map[0-9]{1,2}")){
                int index=Integer.parseInt(key.substring(3));if(index<1 || index>16 || !value.matches("[a-zA-Z0-9_$-]{1,40}"))return null;
                maps.put(index,value);
            }
        }
        if(title==null || !title.equalsIgnoreCase("Cryptic Passage") || maps.isEmpty())return null;
        return new CrypticMaps(maps,sections);
    }
    private static final class CrypticMaps{
        final TreeMap<Integer,String> maps;
        final Set<String> sections;
        CrypticMaps(TreeMap<Integer,String> maps,Set<String> sections){this.maps=maps;this.sections=sections;}
        String firstValidMap(java.util.function.Predicate<String> isMap){
            int expected=1;
            for(Map.Entry<Integer,String> e:maps.entrySet()){
                if(e.getKey()!=expected++ || !sections.contains(e.getValue().toUpperCase(Locale.ROOT)))return null;
                if(!isMap.test(e.getValue()+".MAP"))return null;
            }
            return maps.firstEntry().getValue()+".MAP";
        }
    }
    private static String cryptic(File root){
        File f=child(root,"CRYPTIC.INI");
        if(f==null || !f.isFile() || f.length()>262144)return null;
        for(String[] pair:new String[][]{{"TILES007.ART","CPART07.AR_"},{"TILES015.ART","CPART15.AR_"}}){
            int[] a=art(child(root,pair[0])),b=art(child(root,pair[1]));
            if(a==null || b==null || !Arrays.equals(a,b))return null;
        }
        CrypticMaps parsed;
        try(BufferedReader reader=new BufferedReader(new InputStreamReader(new FileInputStream(f),StandardCharsets.ISO_8859_1))){
            parsed=parseCryptic(reader);
        }catch(IOException|RuntimeException e){return null;}
        return parsed==null?null:parsed.firstValidMap(name->prefix(child(root,name),new byte[]{'B','L','M',0x1a}));
    }
    private static final String[] DRAGON_MAPS={"$AIRPORT.MAP","$BATH.MAP","$BOAT.MAP","$DMSHRIN.MAP","$DMWOODS.MAP","$GARDEN.MAP","$HIDTEMP.MAP","$NEWMINE.MAP","$OUTPOST.MAP","$PLAX1.MAP","$REFINER.MAP","$SHORE.MAP","$TANK.MAP","$VOLCANO.MAP","$WHIRL.MAP","TANK.MAP"};
    private static boolean dragon(File dir){
        if(dir==null || !dir.isDirectory())return false;
        for(String n:DRAGON_MAPS)if(!prefix(child(dir,n),new byte[]{7,0,0,0}))return false;
        for(String n:new String[]{"TILES021.ART","TILES022.ART","TILES023.ART"})if(art(child(dir,n))==null)return false;
        File v=child(dir,"ZFCIN.ANM"),s=child(dir,"ZC1.VOC");
        return v!=null&&v.length()>16&&s!=null&&s.length()>16;
    }
    static List<Choice> find(GamePreset game,File root){
        ArrayList<Choice> result=new ArrayList<>();result.add(ORIGINAL);
        if(root==null||!root.isDirectory())return result;
        if(game==GamePreset.NBLOOD){
            String map=cryptic(root);if(map!=null)result.add(new Choice("cryptic","Cryptic Passage (CRYPTIC.INI)","CRYPTIC.INI"));return result;
        }
        if(game!=GamePreset.SHADOWWARRIOR)return result;
        File addons=child(root,"addons");
        File sibling=child(root.getParentFile(),root.getName()+" Addons");
        for(File parent:new File[]{root,addons,sibling}){
            File wanton=child(parent,"WT.GRP");
            if(wanton==null)wanton=child(child(parent,"Wanton Destruction"),"WT.GRP");
            if(wanton!=null && wanton.length()==48698128L && prefix(wanton,"KenSilverman".getBytes(StandardCharsets.US_ASCII)) &&
               result.stream().noneMatch(c->c.id.equals("wanton")))
                result.add(new Choice("wanton","Wanton Destruction",wanton.getPath()));
            File td=child(parent,"Twin Dragon");if(td==null)td=child(parent,"dragon");
            if(dragon(td) && result.stream().noneMatch(c->c.id.equals("dragon")))
                result.add(new Choice("dragon","Twin Dragon",td.getPath()));
        }
        return result;
    }
    private static boolean prefix(ResourceTree root,String path,byte[] wanted){
        try(DataInputStream in=new DataInputStream(root.open(path))){
            byte[] b=new byte[wanted.length];in.readFully(b);return Arrays.equals(b,wanted);
        }catch(IOException e){return false;}
    }
    private static int[] art(ResourceTree root,String path){
        try(ResourceReader in=new ResourceReader(root.open(path))){
            if(in.length()<16||Integer.reverseBytes(in.readInt())!=1)return null;in.readInt();
            int start=Integer.reverseBytes(in.readInt()),end=Integer.reverseBytes(in.readInt()),n=end-start+1;
            if(start<0||end<start||end>=30720||n>1024)return null;
            int[] w=new int[n];for(int i=0;i<n;i++)w[i]=Short.toUnsignedInt(Short.reverseBytes(in.readShort()));
            long size=16L+8L*n;for(int i=0;i<n;i++)size+=(long)w[i]*Short.toUnsignedInt(Short.reverseBytes(in.readShort()));
            return size<=in.length()?new int[]{start,end}:null;
        }catch(IOException|RuntimeException e){return null;}
    }
    private static String cryptic(ResourceTree root){
        String f="CRYPTIC.INI";
        try{if(!root.isFile(f)||root.length(f)>262144)return null;}catch(IOException e){return null;}
        for(String[] pair:new String[][]{{"TILES007.ART","CPART07.AR_"},{"TILES015.ART","CPART15.AR_"}}){
            int[] a=art(root,pair[0]),b=art(root,pair[1]);
            if(a==null || b==null || !Arrays.equals(a,b))return null;
        }
        CrypticMaps parsed;
        try(BufferedReader reader=new BufferedReader(new InputStreamReader(root.open(f),StandardCharsets.ISO_8859_1))){
            parsed=parseCryptic(reader);
        }catch(IOException|RuntimeException e){return null;}
        return parsed==null?null:parsed.firstValidMap(name->prefix(root,name,new byte[]{'B','L','M',0x1a}));
    }

    private static boolean dragon(ResourceTree root,String dir){
        try{
            if(!root.isDirectory(dir))return false;
            for(String n:DRAGON_MAPS)if(!prefix(root,ResourceTree.join(dir,n),new byte[]{7,0,0,0}))return false;
            for(String n:new String[]{"TILES021.ART","TILES022.ART","TILES023.ART"})if(art(root,ResourceTree.join(dir,n))==null)return false;
            return root.length(ResourceTree.join(dir,"ZFCIN.ANM"))>16&&root.length(ResourceTree.join(dir,"ZC1.VOC"))>16;
        }catch(IOException e){return false;}
    }
    static List<Choice> findTree(GamePreset game,ResourceTree root){
        ArrayList<Choice> result=new ArrayList<>();result.add(ORIGINAL);
        if(root==null)return result;
        if(game==GamePreset.NBLOOD){
            if(cryptic(root)!=null)result.add(new Choice("cryptic","Cryptic Passage (CRYPTIC.INI)","CRYPTIC.INI"));
            return result;
        }
        if(game!=GamePreset.SHADOWWARRIOR)return result;
        for(String parent:new String[]{"","addons"}){
            try {
                for(String suffix:new String[]{"WT.GRP","Wanton Destruction/WT.GRP"}){
                    String n=ResourceTree.join(parent,suffix);
                    if(root.isFile(n)&&root.length(n)==48698128L&&prefix(root,n,"KenSilverman".getBytes(StandardCharsets.US_ASCII))&&result.stream().noneMatch(c->c.id.equals("wanton")))
                        result.add(new Choice("wanton","Wanton Destruction","saf://"+n));
                }
                for(String suffix:new String[]{"Twin Dragon","dragon"}){
                    String n=ResourceTree.join(parent,suffix);
                    if(dragon(root,n)&&result.stream().noneMatch(c->c.id.equals("dragon")))
                        result.add(new Choice("dragon","Twin Dragon","saf://"+n));
                }
            }catch(IOException ignored){}
        }
        return result;
    }
    static Choice selected(List<Choice> choices,String id){
        for(Choice c:choices)if(c.id.equals(id))return c;return ORIGINAL;
    }
    static String[] args(Choice c,List<String> args)throws IOException{
        ArrayList<String> out=new ArrayList<>(args);
        if(c==ORIGINAL || c.id.equals("original"))return out.toArray(new String[0]);
        if(new BatchLaunch.Routing(out.toArray(new String[0])).nativeArgs.length!=0)
            throw new IOException("Remove custom map/demo arguments or select Original game before launching an add-on.");
        if(c.id.equals("cryptic")){out.add("-ini");out.add(c.argument);}
        else out.add("-android-sw-addon="+c.id+":"+c.argument);
        return out.toArray(new String[0]);
    }
}

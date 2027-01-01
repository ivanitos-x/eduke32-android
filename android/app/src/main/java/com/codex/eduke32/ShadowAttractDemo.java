package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.*;
import java.util.zip.CRC32;

/** App-owned, optional SW attract demo. Never writes selected game resources. */
final class ShadowAttractDemo {
    static final String NAME="swiv2712b.dmo";
    static final String ASSET="sw-demo/"+NAME;
    static final int SIZE=41045;
    static final String HASH="4279b1149e7726aa34bc969e926ff5dd3a41989008da18f29df2d9876141dca9";
    private static final String MAP="$BULLET.MAP";
    private static final long MAP_SIZE=172022, MAP_CRC=0xa15a5e9dL;
    private static final String ADDON="-android-sw-addon=";

    // No fallback when the user explicitly requests an unrelated map or demo.
    static boolean normal(String[] args) {
        return args.length==0 || args.length==1 &&
                (args[0].startsWith(ADDON+"wanton:") || args[0].startsWith(ADDON+"dragon:"));
    }
    private static String unique(ResourceTree tree,String dir,String wanted)throws IOException {
        String match=null;
        for(String n:tree.list(dir))if(n.equalsIgnoreCase(wanted)){
            if(match!=null)throw new IOException("Ambiguous SW resource");
            match=n;
        }
        return match==null?null:ResourceTree.join(dir,match);
    }
    private static long u32(DataInput in)throws IOException {
        return Integer.toUnsignedLong(Integer.reverseBytes(in.readInt()));
    }
    private static boolean mapCRC(InputStream in,long size)throws IOException {
        if(size!=MAP_SIZE)return false;
        CRC32 crc=new CRC32();byte[] buf=new byte[8192];
        for(long left=size;left>0;){
            int n=in.read(buf,0,(int)Math.min(buf.length,left));
            if(n<=0)return false;
            crc.update(buf,0,n);left-=n;
        }
        return crc.getValue()==MAP_CRC;
    }
    // Read only the directory plus the selected level; do not extract anything.
    private static boolean groupMap(ResourceTree root,String grp)throws IOException {
        try(ResourceReader in=new ResourceReader(root.open(grp))){
            long length=in.length();
            byte[] sig=new byte[12];in.readFully(sig);
            if(!Arrays.equals(sig,"KenSilverman".getBytes(StandardCharsets.US_ASCII)))return false;
            long count=u32(in),offset=16+16L*count;
            if(count<1||count>4096||offset>length)return false;
            long mapOffset=-1,mapLength=0;
            for(int i=0;i<count;i++){
                byte[] name=new byte[12];in.readFully(name);
                int end=0;while(end<name.length&&name[end]!=0)end++;
                long size=u32(in);
                if(size>length-offset)return false;
                if(new String(name,0,end,StandardCharsets.US_ASCII).equalsIgnoreCase(MAP)){
                    if(mapOffset!=-1)return false;
                    mapOffset=offset;mapLength=size;
                }
                offset+=size;
            }
            if(mapOffset<0||mapLength!=MAP_SIZE)return false;
            in.seek(mapOffset);
            return mapCRC(in,mapLength);
        }
    }
    static boolean compatible(ResourceTree root,String[] args)throws IOException {
        if(!normal(args))return false;
        String base=unique(root,"","SW.GRP");
        if(base==null||!groupMap(root,base))return false;
        // Do not shadow a user's resource of the same name.
        if(unique(root,"",NAME)!=null || !looseMap(root,""))return false;
        if(args.length==0)return true;
        String spec=args[0].substring(ADDON.length());
        int colon=spec.indexOf(':');String mode=spec.substring(0,colon),path=spec.substring(colon+1);
        if(path.isEmpty())return false;
        ResourceTree addonRoot=root;String sub;
        if(path.startsWith("saf://"))sub=ResourceTree.relative(path.substring(6));
        else {
            File absolute=new File(path);
            if(!absolute.isAbsolute())return false;
            File parent=mode.equals("wanton")?absolute.getParentFile():absolute;
            if(parent==null)return false;
            addonRoot=ResourceTree.local(parent);
            sub=mode.equals("wanton")?absolute.getName():"";
        }
        if(mode.equals("wanton"))return groupMap(addonRoot,sub);
        if(!addonRoot.isDirectory(sub))return false;
        String[] entries=addonRoot.list(sub);
        if(entries.length==0)return false; // inaccessible is not proof of absence
        return looseMap(addonRoot,sub);
    }
    private static boolean looseMap(ResourceTree tree,String dir)throws IOException {
        String override=unique(tree,dir,MAP);
        if(override==null)return true;
        try(InputStream in=tree.open(override)){return mapCRC(in,tree.length(override));}
    }
    private static boolean correct(byte[] bytes)throws IOException {
        if(bytes.length!=SIZE)return false;
        try{
            byte[] digest=MessageDigest.getInstance("SHA-256").digest(bytes);
            StringBuilder hex=new StringBuilder();for(byte b:digest)hex.append(String.format(Locale.ROOT,"%02x",b&255));
            return HASH.contentEquals(hex);
        }catch(java.security.NoSuchAlgorithmException impossible){throw new IOException(impossible);}
    }
    private static byte[] bounded(InputStream in)throws IOException {
        ByteArrayOutputStream out=new ByteArrayOutputStream(SIZE);
        byte[] buf=new byte[8192];int n;
        while((n=in.read(buf))!=-1){
            if(n==0||out.size()+n>SIZE)throw new IOException("Unexpected demo length");
            out.write(buf,0,n);
        }
        return out.toByteArray();
    }
    static boolean prepare(File filesDir,File profile,InputStream asset)throws IOException {
        File base=new File(filesDir,".config/eduke32").getCanonicalFile();
        profile=profile.getCanonicalFile();
        if(!profile.getPath().startsWith(base.getPath()+File.separator)||!profile.isDirectory())return false;
        // A profile override may take precedence even when the demo is already cached.
        if(profile.list()==null || !looseMap(ResourceTree.local(profile),""))return false;
        File target=new File(profile,NAME);
        if(!target.getCanonicalFile().equals(target.getAbsoluteFile()))return false;
        if(target.exists()){
            try(InputStream in=new FileInputStream(target)){return correct(bounded(in));}
        }
        byte[] bytes=bounded(asset);if(!correct(bytes))return false;
        File tmp=File.createTempFile("sw-attract-", ".tmp", profile);
        try{
            try(FileOutputStream out=new FileOutputStream(tmp)){out.write(bytes);out.getFD().sync();}
            return !target.exists()&&tmp.renameTo(target);
        }finally{if(tmp.exists())tmp.delete();}
    }
}

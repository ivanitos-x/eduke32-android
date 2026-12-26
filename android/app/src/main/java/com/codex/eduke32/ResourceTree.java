package com.codex.eduke32;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
/** Uniform resource namespace for the existing launch editor and catalogs. */
interface ResourceTree {
    boolean isFile(String path)throws IOException;
    boolean isDirectory(String path)throws IOException;
    String[] list(String path)throws IOException;
    FileInputStream open(String path)throws IOException;
    default void check(String path)throws IOException{relative(path);}
    default File localFile(String path)throws IOException{return null;}
    default long length(String path)throws IOException{
        try(FileInputStream stream=open(path)){return stream.getChannel().size();}
    }
    default String readText(String path,int limit)throws IOException{
        try(FileInputStream in=open(path);ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] buf=new byte[4096];
            int count;
            while((count=in.read(buf))!=-1){if(out.size()+count>limit)throw new IOException("Resource too large");out.write(buf,0,count);}
            return new String(out.toByteArray(),StandardCharsets.UTF_8);
        }
    }
    static String relative(String path)throws IOException{
        if(path==null||path.startsWith("/")||path.startsWith("\\")||path.contains(":")||path.indexOf(0)>=0)
            throw new IOException("Invalid relative resource path");
        List<String> parts=new ArrayList<>();
        for(String part:path.replace('\\','/').split("/")){
            if(part.isEmpty()||part.equals("."))continue;
            if(part.equals(".."))throw new IOException("Outside game folder");
            parts.add(part);
        }
        return String.join("/",parts);
    }
    static String join(String base,String name)throws IOException{
        return relative(base.isEmpty()?name:base+"/"+name);
    }
    static ResourceTree local(File root){
        if(root==null)return null;
        return new ResourceTree(){
            File file(String path)throws IOException{
                String key=relative(path);
                File canonical=root.getCanonicalFile(), f=new File(canonical,key).getCanonicalFile();
                if(!f.equals(canonical)&&!f.getPath().startsWith(canonical.getPath()+File.separator))
                    throw new IOException("Outside game folder");
                return f;
            }
            public void check(String path)throws IOException{file(path);}
            public File localFile(String path)throws IOException{return file(path);}
            public boolean isFile(String path)throws IOException{return file(path).isFile();}
            public boolean isDirectory(String path)throws IOException{return file(path).isDirectory();}
            public String[] list(String path)throws IOException{
                String[] entries=file(path).list();
                return entries==null?new String[0]:entries;
            }
            public FileInputStream open(String path)throws IOException{return new FileInputStream(file(path));}
        };
    }
}

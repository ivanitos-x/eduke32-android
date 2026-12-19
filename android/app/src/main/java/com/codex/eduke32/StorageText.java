package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;

/** Small, bounded storage metadata; game resources use native file I/O. */
final class StorageText {
    static String read(File file) throws IOException {
        if(file.length()>8*1024*1024)throw new IOException("Storage metadata is too large");
        byte[] data=new byte[(int)file.length()];
        try(DataInputStream in=new DataInputStream(new FileInputStream(file))){in.readFully(data);}
        return new String(data,StandardCharsets.UTF_8);
    }
    static void saveBatch(File target,String source,File recovery)throws IOException {
        File backup=new File(recovery,target.getName()+".previous");
        if(backup.exists())throw new IOException("Recover "+backup.getAbsolutePath()+" before saving");
        if(target.exists()){
            if(!recovery.isDirectory())throw new IOException("Preset backup folder unavailable in Documents");
            if(target.length()>65536)throw new IOException("Previous BAT exceeds 64 KiB");
            byte[] old=new byte[(int)target.length()];
            try(DataInputStream in=new DataInputStream(new FileInputStream(target))){in.readFully(old);}
            if(!backup.createNewFile())throw new IOException("Cannot reserve backup");
            try(FileOutputStream out=new FileOutputStream(backup)){out.write(old);out.getFD().sync();}
            verify(backup,old);
        }
        write(target,source);
        verify(target,source.getBytes(StandardCharsets.UTF_8));
        if(backup.exists()&&!backup.delete())throw new IOException("Saved. Previous BAT retained");
    }
    private static void verify(File file,byte[] expected)throws IOException{
        try(InputStream in=new BufferedInputStream(new FileInputStream(file))){
            for(byte b:expected)if(in.read()!=(b&255))throw new IOException("BAT verification failed");
            if(in.read()!=-1)throw new IOException("Unexpected BAT data");
        }
    }
    static void write(File file,String text) throws IOException {
        try(FileOutputStream out=new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));out.getFD().sync();
        }
    }
}

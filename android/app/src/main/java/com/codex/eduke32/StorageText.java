package com.codex.eduke32;

import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

/** Small, bounded storage metadata; game resources use native file I/O. */
final class StorageText {
    private static final int DRAFT_LIMIT = 65536;

    static String readDraft(File file,String key)throws IOException {
        if(!file.isFile() || file.length()>DRAFT_LIMIT+1024)return null;
        String saved=read(file);
        String prefix=key+"\n";
        return saved.startsWith(prefix)?saved.substring(prefix.length()):null;
    }

    static void writeDraft(File file,String key,String text)throws IOException {
        if(text.getBytes(StandardCharsets.UTF_8).length>DRAFT_LIMIT)
            throw new IOException("Draft exceeds 64 KiB");
        replaceVerified(file,(key+"\n"+text).getBytes(StandardCharsets.UTF_8));
    }

    static String read(File file) throws IOException {
        if(file.length()>8*1024*1024)throw new IOException("Storage metadata is too large");
        byte[] data=new byte[(int)file.length()];
        try(DataInputStream in=new DataInputStream(new FileInputStream(file))){in.readFully(data);}
        return new String(data,StandardCharsets.UTF_8);
    }
    static File batchBackups(File root,File recovery)throws IOException {
        try {
            byte[] digest=MessageDigest.getInstance("SHA-256")
                    .digest(root.getCanonicalPath().getBytes(StandardCharsets.UTF_8));
            StringBuilder key=new StringBuilder();
            for(byte value:digest)key.append(String.format(java.util.Locale.ROOT,"%02x",value&255));
            return new File(new File(recovery,"BAT Recovery"),key.toString());
        } catch(NoSuchAlgorithmException e) {
            throw new AssertionError(e);
        }
    }
    static void saveBatch(File target,String source,File recovery)throws IOException {
        byte[] bytes=source.getBytes(StandardCharsets.UTF_8);
        if(bytes.length>65536)throw new IOException("BAT exceeds 64 KiB");
        File folder=batchBackups(target.getParentFile(),recovery);
        if(!folder.isDirectory()&&!folder.mkdirs())throw new IOException("Cannot create BAT recovery folder in Documents");
        File backup=new File(folder,target.getName());
        if(target.exists()) replaceVerified(backup,readBatchBytes(target));
        replaceVerified(target,bytes);
        replaceVerified(backup,bytes);
    }
    static void restoreBatch(File target,File recovery)throws IOException {
        if(target.exists())throw new IOException("A BAT with that name already exists");
        File backup=new File(batchBackups(target.getParentFile(),recovery),target.getName());
        replaceVerified(target,readBatchBytes(backup));
    }
    private static byte[] readBatchBytes(File file)throws IOException {
        if(!file.isFile() || file.length()>65536)throw new IOException("Missing or oversized BAT");
        try(DataInputStream in=new DataInputStream(new FileInputStream(file))){
            byte[] bytes=new byte[(int)file.length()];
            in.readFully(bytes);
            if(in.read()!=-1)throw new IOException("BAT changed during read");
            return bytes;
        }
    }
    private static void replaceVerified(File file,byte[] bytes)throws IOException {
        File staged=File.createTempFile("text-write-", ".tmp", file.getParentFile());
        try {
            try(FileOutputStream out=new FileOutputStream(staged)){
                out.write(bytes);
                out.getFD().sync();
            }
            verify(staged,bytes);
            Files.move(staged.toPath(),file.toPath(),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
            verify(file,bytes);
        } finally {
            if(staged.exists())staged.delete();
        }
    }
    private static void verify(File file,byte[] expected)throws IOException{
        try(InputStream in=new BufferedInputStream(new FileInputStream(file))){
            for(byte b:expected)if(in.read()!=(b&255))throw new IOException("File verification failed");
            if(in.read()!=-1)throw new IOException("Unexpected file data");
        }
    }
    static void write(File file,String text) throws IOException {
        try(FileOutputStream out=new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));out.getFD().sync();
        }
    }
}

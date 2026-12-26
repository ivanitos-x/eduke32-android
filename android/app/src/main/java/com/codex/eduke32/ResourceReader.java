package com.codex.eduke32;
import java.io.*;
/** Seekable stream from a local file or a provider-owned file descriptor. */
final class ResourceReader extends DataInputStream {
    private final FileInputStream file;
    ResourceReader(FileInputStream file){super(file);this.file=file;}
    void seek(long offset)throws IOException{file.getChannel().position(offset);}
    long length()throws IOException{return file.getChannel().size();}
    long position()throws IOException{return file.getChannel().position();}
}

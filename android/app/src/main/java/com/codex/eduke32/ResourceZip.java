package com.codex.eduke32;
import java.io.*;
import java.nio.charset.*;
import java.util.*;
import java.util.zip.*;
/** Reads only the ZIP central directory and requested entry prefixes from a seekable FD. */
final class ResourceZip{
    static final class Entry{
        final String name; final long size,compressed,offset; final int method;
        Entry(String n,long s,long c,long o,int m){name=n;size=s;compressed=c;offset=o;method=m;}
    }
    private static int u16(byte[] b,int i){return (b[i]&255)|((b[i+1]&255)<<8);}
    private static long u32(byte[] b,int i){return (long)u16(b,i)|((long)u16(b,i+2)<<16);}
    static List<Entry> entries(ResourceReader in)throws IOException{
        long length=in.length(), start=Math.max(0,length-65557);
        if(length<22)return Collections.emptyList();
        byte[] tail=new byte[(int)(length-start)];in.seek(start);in.readFully(tail);
        int end=-1;for(int i=tail.length-22;i>=0;i--)if(u32(tail,i)==0x06054b50L&&i+22+u16(tail,i+20)==tail.length){end=i;break;}
        if(end<0||u16(tail,end+4)!=0||u16(tail,end+6)!=0)return Collections.emptyList();
        int count=u16(tail,end+10);long size=u32(tail,end+12),offset=u32(tail,end+16);
        if(count==65535||offset+size>start+end||size>64L*1024*1024)return Collections.emptyList();
        List<Entry> result=new ArrayList<>();in.seek(offset);
        byte[] h=new byte[46];
        for(int i=0;i<count;i++){
            if(in.position()+46>offset+size)break;
            in.readFully(h);if(u32(h,0)!=0x02014b50L)break;
            int flags=u16(h,8),method=u16(h,10),n=u16(h,28),extra=u16(h,30),comment=u16(h,32);
            long next=in.position()+n+extra+comment;
            if(next>offset+size)break;
            if(n>0&&n<4096&&(flags&1)==0&&(method==0||method==8)){
                byte[] bytes=new byte[n];in.readFully(bytes);
                String name=new String(bytes,(flags&2048)!=0?StandardCharsets.UTF_8:Charset.forName("CP437"));
                long compressed=u32(h,20),expanded=u32(h,24),local=u32(h,42);
                if(local<offset&&compressed<=length&&expanded!=0xffffffffL)result.add(new Entry(name,expanded,compressed,local,method));
            }
            in.seek(next);
        }
        return result;
    }
    static InputStream open(ResourceReader in,Entry e)throws IOException{
        byte[] local=new byte[30];in.seek(e.offset);in.readFully(local);
        if(u32(local,0)!=0x04034b50L||u16(local,8)!=e.method)throw new IOException("Invalid ZIP local header");
        long data=e.offset+30+u16(local,26)+u16(local,28);
        if(data<0||data+e.compressed>in.length())throw new IOException("Invalid ZIP range");
        in.seek(data);
        InputStream bounded=new InputStream(){
            long left=e.compressed;
            public int read()throws IOException{if(left==0)return -1;int v=in.read();if(v>=0)left--;return v;}
            public int read(byte[] b,int off,int len)throws IOException{
                if(len==0)return 0;if(left==0)return -1;int n=in.read(b,off,(int)Math.min(len,left));if(n>0)left-=n;return n;
            }
        };
        if(e.method==0)return bounded;
        Inflater inflater=new Inflater(true);
        return new InflaterInputStream(bounded,inflater){public void close()throws IOException{try{super.close();}finally{inflater.end();}}};
    }
}

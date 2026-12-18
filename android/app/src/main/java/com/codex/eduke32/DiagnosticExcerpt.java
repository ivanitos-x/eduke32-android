package com.codex.eduke32;

import java.io.File;
import java.io.IOException;
import java.io.PrintWriter;
import java.io.RandomAccessFile;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;
import java.util.TimeZone;

/** Bounded excerpts preserve both startup and the most recent failure. */
final class DiagnosticExcerpt {
    static String timestamp(long millis) {
        SimpleDateFormat format=new SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss.SSS'Z'",Locale.US);
        format.setTimeZone(TimeZone.getTimeZone("UTC"));
        return format.format(new Date(millis));
    }

    static void append(PrintWriter out, File file, int limit) {
        out.println("modified="+timestamp(file.lastModified())+" bytes="+file.length());
        try (RandomAccessFile input=new RandomAccessFile(file,"r")) {
            long size=input.length();
            if (size<=limit) { writeRange(out,input,0,(int)size,false,false); return; }
            int head=limit/4, tail=limit-head;
            writeRange(out,input,0,head,false,true);
            out.println("\n[truncated middle: "+(size-limit)+" bytes omitted before line alignment]");
            writeRange(out,input,size-tail,tail,true,false);
        } catch (IOException e) { out.println("Cannot read: "+e); }
    }

    private static void writeRange(PrintWriter out, RandomAccessFile input, long start, int count,
                                   boolean skipFirstLine, boolean trimLastLine) throws IOException {
        byte[] bytes=new byte[count];
        input.seek(start);
        input.readFully(bytes);
        int first=0,last=count;
        if (skipFirstLine) {
            while (first<last && bytes[first++]!='\n') { }
        }
        if (trimLastLine) {
            while (last>first && bytes[last-1]!='\n') --last;
        }
        out.print(new String(bytes,first,last-first,StandardCharsets.UTF_8));
        if (last>first && bytes[last-1]!='\n') out.println();
    }

    /** Filter app-wide rotating diagnostics to the selected game session. */
    static void appendSession(PrintWriter out, File file, long started, int pid, boolean logcat) {
        out.println("modified="+timestamp(file.lastModified())+" bytes="+file.length());
        try (RandomAccessFile input=new RandomAccessFile(file,"r")) {
            long size=input.length(), offset=Math.max(0,size-512*1024);
            int count=(int)(size-offset);
            byte[] bytes=new byte[count];
            input.seek(offset); input.readFully(bytes);
            if(offset>0) out.println("[older file content omitted]");
            String content=new String(bytes,StandardCharsets.UTF_8);
            if(offset>0) {
                int newline=content.indexOf('\n');
                content=newline<0 ? "" : content.substring(newline+1);
            }
            out.print(filterSession(content,started,pid,logcat));
        } catch(IOException e) { out.println("Cannot read: "+e); }
    }

    static String filterSession(String content, long started, int pid, boolean logcat) {
        StringBuilder result=new StringBuilder();
        java.util.regex.Pattern prefix=logcat
                ? java.util.regex.Pattern.compile("^(\\d{2}-\\d{2} \\d{2}:\\d{2}:\\d{2}\\.\\d{3})\\s+(\\d+)\\s+\\d+\\s+.*")
                : java.util.regex.Pattern.compile("^(\\d{13})\\s+.*");
        boolean include=false;
        for(String line:content.split("\\n",-1)) {
            java.util.regex.Matcher match=prefix.matcher(line);
            if(match.matches()) {
                if(logcat) {
                    include=false;
                    try {
                        if(Integer.parseInt(match.group(2))==pid) {
                            java.text.SimpleDateFormat format=new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS",Locale.US);
                            java.util.Calendar now=java.util.Calendar.getInstance();
                            long time=format.parse(now.get(java.util.Calendar.YEAR)+"-"+match.group(1)).getTime();
                            if(time>now.getTimeInMillis()+86400000L) {
                                now.add(java.util.Calendar.YEAR,-1);
                                time=format.parse(now.get(java.util.Calendar.YEAR)+"-"+match.group(1)).getTime();
                            }
                            include=time>=started;
                        }
                    } catch(Exception ignored) { }
                } else {
                    try { include=Long.parseLong(match.group(1))>=started; }
                    catch(NumberFormatException ignored) { include=false; }
                }
            } else if(logcat) include=false;
            if(include && !line.isEmpty()) result.append(line).append('\n');
        }
        return result.toString();
    }
}

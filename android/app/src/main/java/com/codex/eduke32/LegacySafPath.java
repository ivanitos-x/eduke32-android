package com.codex.eduke32;

import java.util.Locale;

/** Convert saved path metadata into a picker hint, never a permission grant. */
final class LegacySafPath {
    static String documentId(String path){
        if(path==null||path.indexOf(0)>=0||path.contains("\\")||path.contains(":"))return null;
        while(path.endsWith("/")&&path.length()>1)path=path.substring(0,path.length()-1);
        String volume=null,tail=null;
        for(String prefix:new String[]{"/storage/emulated/0/","/storage/self/primary/","/sdcard/","/mnt/sdcard/"}){
            if(path.startsWith(prefix)){volume="primary";tail=path.substring(prefix.length());break;}
        }
        if(volume==null&&path.startsWith("/storage/")){
            String rest=path.substring("/storage/".length());
            int slash=rest.indexOf('/');
            if(slash>0&&rest.substring(0,slash).matches("(?i)[0-9a-f]{4}-[0-9a-f]{4}")){
                volume=rest.substring(0,slash).toUpperCase(Locale.ROOT);tail=rest.substring(slash+1);
            }
        }
        if(volume==null||tail==null||tail.isEmpty())return null;
        for(String part:tail.split("/",-1))
            if(part.isEmpty()||part.equals(".")||part.equals(".."))return null;
        return volume+":"+tail;
    }
}

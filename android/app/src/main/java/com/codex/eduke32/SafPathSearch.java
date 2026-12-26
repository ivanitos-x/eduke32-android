package com.codex.eduke32;

import java.util.ArrayList;
import java.util.LinkedHashSet;
import java.util.List;

/** Resolve engine resource names inside the selected tree, never above it. */
final class SafPathSearch {
    private SafPathSearch() {}
    static String normalize(String path) {
        if(path==null||path.startsWith("/")||path.startsWith("\\")||path.contains(":")||path.indexOf(0)>=0)return null;
        List<String> parts=new ArrayList<>();
        for(String part:path.replace('\\','/').split("/")){
            if(part.isEmpty()||part.equals("."))continue;
            if(part.equals("..")){
                if(parts.isEmpty())return null;
                parts.remove(parts.size()-1);
            }else parts.add(part);
        }
        return String.join("/",parts);
    }
    static List<String> candidates(String path,String[] dirs,String profile){
        LinkedHashSet<String> result=new LinkedHashSet<>();
        if(path==null)return new ArrayList<>();
        // Native code may reconstruct a path using its private working directory.
        // Only map the exact scoped profile prefix, not arbitrary absolute paths.
        String prefix=profile;
        // Android exposes these two aliases for the same app-private directory.
        if(prefix!=null&&prefix.startsWith("/data/user/0/")&&path.startsWith("/data/data/"))
            prefix="/data/data/"+prefix.substring("/data/user/0/".length());
        else if(prefix!=null&&prefix.startsWith("/data/data/")&&path.startsWith("/data/user/0/"))
            prefix="/data/user/0/"+prefix.substring("/data/data/".length());
        if(prefix!=null&&!prefix.isEmpty()&&path.startsWith(prefix+"/")){
            String relative=normalize(path.substring(prefix.length()+1));
            if(relative!=null)result.add(relative);
            return new ArrayList<>(result);
        }
        if(path.startsWith("/")||path.startsWith("\\")||path.contains(":")||path.indexOf(0)>=0)return new ArrayList<>();
        String root=normalize(path);
        if(root!=null)result.add(root);
        if(dirs!=null)for(int i=dirs.length-1;i>=0;i--){
            String dir=normalize(dirs[i]);
            if(dir==null||dir.isEmpty())continue;
            String relative=normalize(dir+"/"+path);
            if(relative!=null)result.add(relative);
        }
        return new ArrayList<>(result);
    }
}

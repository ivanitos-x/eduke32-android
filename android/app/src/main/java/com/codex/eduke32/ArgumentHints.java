package com.codex.eduke32;

import java.io.File;
import java.util.*;
import java.util.regex.*;

final class ArgumentHints {
    private static final Pattern VALUE=Pattern.compile("(?is)(?:^|\\s)-(map|d|j|game_dir|g|x|h)\\s+(\"[^\"]*\"?|[^\\s\"]*)$");
    final List<String> items=new ArrayList<>();
    int start,end;
    private final String separator;
    boolean error,warning;
    String help="Ready";
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics){
        String prefix=text.substring(0,cursor);
        Matcher m=VALUE.matcher(prefix);
        boolean value=m.find();
        start=value?m.start(2):cursor;
        if(!value)while(start>0 && !Character.isWhitespace(text.charAt(start-1)))start--;
        end=cursor;
        boolean quoted=prefix.substring(start).startsWith("\"");
        if(quoted){
            int close=text.indexOf('"',start+1);
            end=close<0?text.length():close+1;
        }else while(end<text.length() && !Character.isWhitespace(text.charAt(end)))end++;
        separator=end==text.length()?" ":"";
        String part=prefix.substring(start).replace("\"","").toLowerCase(Locale.ROOT);
        BatchLaunch parsed=null;
        try{
            parsed=BatchLaunch.read(text,root,game);
            if(parsed.debug && !diagnostics)parsed.warnings.add("-debug unavailable in this build");
            warning=!parsed.warnings.isEmpty();
            if(warning)help=parsed.warnings.get(0);
        }catch(Exception e){error=true;help=e.getMessage();}
        if(value && m.group(1).equalsIgnoreCase("map")){
            try {
                if(parsed==null){
                    // Completion can use the valid prefix while keeping a trailing
                    // unsupported option visible and blocking execution.
                    String head=text.substring(0,start);
                    if(head.trim().startsWith("-"))head="eduke32 "+head;
                    parsed=BatchLaunch.read(head,root,game);
                }
                if(parsed.maps!=null)for(String name:parsed.maps.names.values()){
                    if(name.toLowerCase(Locale.ROOT).startsWith(part))items.add(name);
                    if(items.size()==24)break;
                }
            }catch(Exception ignored){}
        }else if(value && root!=null){
            File[] files=root.listFiles();
            if(files!=null)for(File f:files){
                if(f.getName().toLowerCase(Locale.ROOT).startsWith(part))items.add(f.getName());
                if(items.size()==24)break;
            }
        }else if(prefix.trim().isEmpty())items.add("eduke32");
        else for(String flag:game==GamePreset.DUKE3D || game==GamePreset.BLOODCM
                ? BatchLaunch.FLAGS:new String[]{"-map","-debug"})
            if(flag.startsWith(part))items.add(flag);
    }
    String insert(String item){return (item.contains(" ")?"\""+item+"\"":item)+separator;}
}

package com.codex.eduke32;

import java.io.File;
import java.util.*;
import java.util.regex.*;

final class ArgumentHints {
    private static final Pattern VALUE=Pattern.compile("(?i)(?:^|\\s)-(map|d|midibank|music|j|game_dir|g|x|h)(?:[ \\t]+(\"[^\"\\r\\n]*\"?|[^\\s\"]*))?$");
    final List<String> items=new ArrayList<>();
    private final Map<String,String> labels=new HashMap<>();
    int start,end;
    private final String before,after;
    boolean error,warning;
    String help="Ready";
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics){
        this(text,cursor,root,game,diagnostics,true);
    }
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics,boolean mp3){
        String prefix=text.substring(0,cursor);
        Matcher m=VALUE.matcher(prefix);
        boolean value=m.find();
        String flag=value?"-"+m.group(1).toLowerCase(Locale.ROOT):"";
        boolean bare=value && m.group(2)==null;
        if(bare && cursor<text.length() && !Character.isWhitespace(text.charAt(cursor)))value=false;
        start=value && !bare?m.start(2):cursor;
        if(!value)while(start>0 && !Character.isWhitespace(text.charAt(start-1)))start--;
        if(value && bare)while(start<text.length() && (text.charAt(start)==' ' || text.charAt(start)=='\t'))start++;
        end=start;
        boolean nextFlag=value && start<text.length() && text.charAt(start)=='-';
        if(!nextFlag && start<text.length() && text.charAt(start)=='"'){
            int close=text.indexOf('"',start+1);
            int newline=text.indexOf('\n',start);
            end=close>=0 && (newline<0 || close<newline)?close+1:Math.max(cursor,start+1);
        }else if(!nextFlag)while(end<text.length() && !Character.isWhitespace(text.charAt(end)))end++;
        before=value && bare && start==cursor?" ":"";
        after=end==text.length() || nextFlag?" ":"";
        String part=start>=cursor?"":prefix.substring(start).replace("\"","").toLowerCase(Locale.ROOT);
        BatchLaunch parsed=null;
        try{
            parsed=BatchLaunch.read(text,root,game,mp3);
            if(parsed.debug && !diagnostics)parsed.warnings.add("-debug unavailable in this build");
            warning=!parsed.warnings.isEmpty();
            if(warning)help=parsed.warnings.get(0);
            else if(BatchLaunch.sessionAudio(text))help="Session only · Music settings stay unchanged";
        }catch(Exception e){error=true;help=e.getMessage();}
        if(value && (flag.equals("-map") || flag.equals("-d") || BatchLaunch.audio(flag))){
            try{
                if(parsed==null){
                    String head=text.substring(0,start);
                    if(head.trim().startsWith("-"))head="eduke32 "+head;
                    parsed=BatchLaunch.read(head,root,game,mp3);
                }
                MapCatalog catalog=flag.equals("-map")?parsed.maps:parsed.catalogs.get(flag);
                if(catalog!=null){
                    for(String name:catalog.names.values()){
                        if(!name.toLowerCase(Locale.ROOT).startsWith(part))continue;
                        items.add(name);
                        labels.put(name,name+"  ·  "+catalog.sources.get(name));
                        if(items.size()==24)break;
                    }
                    if(!error && items.isEmpty()){
                        warning=true;
                        String type=flag.equals("-d")?"demos":flag.equals("-map")?"maps":
                                flag.equals("-music")?"tracks":"SoundFonts";
                        if(part.isEmpty())help="No compatible "+type+" found for this preset";
                        else if(help.equals("Ready") || help.endsWith("needs a file"))help="No matching "+type;
                    }
                }
            }catch(Exception ignored){}
        }else if(value && root!=null){
            File[] files=root.listFiles();
            if(files!=null)for(File f:files){
                if(f.getName().toLowerCase(Locale.ROOT).startsWith(part))items.add(f.getName());
                if(items.size()==24)break;
            }
        }else if(prefix.trim().isEmpty())items.add("eduke32");
        else for(String option:game==GamePreset.DUKE3D || game==GamePreset.BLOODCM
                ? BatchLaunch.FLAGS:game==GamePreset.EXHUMED?new String[]{"-map","-d","-music","-debug"}
                :new String[]{"-map","-d","-midibank","-music","-debug"})
            if(option.startsWith(part))items.add(option);
    }
    String label(String item){
        if(labels.containsKey(item))return labels.get(item);
        switch(item){
            case "-map":return "-map  ·  Launch map";
            case "-d":return "-d  ·  Play demo";
            case "-midibank":return "-midibank  ·  MIDI SoundFont";
            case "-music":return "-music  ·  Choose music track";
            case "-debug":return "-debug  ·  Runtime diagnostics";
            case "-g":return "-g  ·  Load archive";
            case "-j":return "-j  ·  Add search folder";
            case "-game_dir":return "-game_dir  ·  Mod folder";
            case "-x":return "-x  ·  Game script";
            case "-h":return "-h  ·  Definitions";
            case "-forcegl":return "-forcegl  ·  OpenGL";
            default:return item;
        }
    }
    String insert(String item){return before+(item.contains(" ")?"\""+item+"\"":item)+after;}
}

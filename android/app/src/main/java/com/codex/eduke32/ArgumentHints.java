package com.codex.eduke32;

import java.io.File;
import java.util.*;


final class ArgumentHints {
    final CommandCursor command;
    final List<String> items=new ArrayList<>();
    private final Map<String,String> labels=new HashMap<>();
    int start,end;

    boolean error,warning;
    String help="Ready";
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics){
        this(text,cursor,root,game,diagnostics,true);
    }
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics,boolean mp3){
        String prefix=text.substring(0,cursor);
        command=new CommandCursor(text,cursor,game);
        String flag=command.context;
        boolean value=!flag.isEmpty();
        start=value?command.start:command.flagStart;
        end=value?command.end:command.flagEnd;
        String part=command.partial;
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
        else for(String option:command.flags)
            if(option.startsWith(part))items.add(option);
    }
    String label(String item){
        if(labels.containsKey(item))return labels.get(item);
        return optionLabel(item);
    }
    static String optionLabel(String item){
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
    String insert(String item){return item.startsWith("-")?command.flagText(item):command.valueText(item);}
}

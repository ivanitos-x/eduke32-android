package com.codex.eduke32;

import java.io.File;
import java.util.*;


final class ArgumentHints {
    final CommandCursor command;
    final List<String> items=new ArrayList<>();
    private final Map<String,String> labels=new HashMap<>();
    int start,end;

    boolean error,warning;
    final Set<String> archived=new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
    String help="Ready";
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics){
        this(text,cursor,root,game,diagnostics,true);
    }
    ArgumentHints(String text,int cursor,File root,GamePreset game,boolean diagnostics,boolean mp3){
        this(text,cursor,ResourceTree.local(root),game,diagnostics,mp3);
    }
    ArgumentHints(String text,int cursor,ResourceTree root,GamePreset game,boolean diagnostics,boolean mp3){
        String prefix=text.substring(0,cursor);
        command=new CommandCursor(text,cursor,game);
        String flag=command.context;
        boolean value=!flag.isEmpty();
        start=value?command.start:command.flagStart;
        end=value?command.end:command.flagEnd;
        String part=command.partial;
        BatchLaunch parsed=null;
        try{
            parsed=BatchLaunch.parseTree(text,root,game,mp3,true);
            if(parsed.debug && !diagnostics)parsed.warnings.add("-debug unavailable in this build");
            warning=!parsed.warnings.isEmpty();
            if(warning)help=parsed.warnings.get(0);
            else if(BatchLaunch.sessionAudio(text))help="Session only · Music settings stay unchanged";
        }catch(Exception e){error=true;help=e.getMessage();}
        if(value && (flag.equals("-map") || flag.equals("-d") || BatchLaunch.audio(flag) || BatchLaunch.definition(flag))){
            try{
                if(parsed==null){
                    String head=text.substring(0,start);
                    if(head.trim().startsWith("-"))head="eduke32 "+head;
                    parsed=BatchLaunch.parseTree(head,root,game,mp3,true);
                }
                MapCatalog catalog=flag.equals("-map")?parsed.maps:parsed.catalogs.get(flag);
                if(catalog!=null){
                    List<String> folder=new ArrayList<>(), packed=new ArrayList<>();
                    for(String name:catalog.names.values()){
                        if(!name.toLowerCase(Locale.ROOT).startsWith(part))continue;
                        List<String> row="Loose file".equals(catalog.sources.get(name))?folder:packed;
                        if(row.size()==24)continue;
                        row.add(name);
                        labels.put(name,name+"  ·  "+catalog.sources.get(name));
                        if(folder.size()==24 && packed.size()==24)break;
                    }
                    int looseCount=Math.min(folder.size(),Math.max(12,24-packed.size()));
                    items.addAll(folder.subList(0,looseCount));
                    archived.addAll(packed.subList(0,Math.min(24-looseCount,packed.size())));
                    items.addAll(archived);
                    items.sort(String.CASE_INSENSITIVE_ORDER);
                    if(!error && items.isEmpty()){
                        warning=true;
                        String type=flag.equals("-d")?"demos":flag.equals("-map")?"maps":
                                flag.equals("-music")?"tracks":flag.equals("-x")?"scripts":flag.equals("-h")?"definitions":"SoundFonts";
                        if(part.isEmpty())help="No compatible "+type+" found for this preset";
                        else if(help.equals("Ready") || help.endsWith("needs a file"))help="No matching "+type;
                    }
                }
            }catch(Exception ignored){}
        }else if(value && root!=null){
            try{
                for(String name:root.list("")){
                    String lower=name.toLowerCase(Locale.ROOT);
                    if(!lower.startsWith(part))continue;
                    if(flag.equals("-g")?root.isFile(name)&&lower.matches(".*[.](grp|zip|pk3|pk4)"):root.isDirectory(name))items.add(name);
                    if(items.size()==24)break;
                }
            }catch(java.io.IOException ignored){}
        }else if(prefix.trim().isEmpty())items.add("eduke32");
        else for(String option:command.flags)
            if(option.startsWith(part) && (diagnostics || !option.equals("-debug")))items.add(option);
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
            case "-forcegl":return "-forcegl  ·  Windows driver override, ignored on Android";
            default:return item;
        }
    }
    String insert(String item){return item.startsWith("-")?command.flagText(item):command.valueText(item);}
}

package com.codex.eduke32;

import java.io.*;
import java.util.*;
import java.util.regex.*;

/** Static import only. No process, environment or shell access. */
final class BatchLaunch {
    static final String[] FLAGS={"-map","-d","-midibank","-music","-j","-game_dir","-g","-h","-x","-forcegl","-debug"};
    final List<String> args=new ArrayList<>();
    final List<String> warnings=new ArrayList<>();
    private final Map<String,String> vars=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    boolean debug;
    MapCatalog maps;
    String map;
    private boolean script;
    private final Map<String,String> requested=new LinkedHashMap<>();
    final Map<String,MapCatalog> catalogs=new HashMap<>();

    static boolean definition(String flag){return "-x".equals(flag)||"-h".equals(flag);}
    static boolean supportsMidiBank(GamePreset game){
        return game!=GamePreset.SHADOWWARRIOR && game!=GamePreset.EXHUMED;
    }
    static boolean audio(String flag){return "-music".equals(flag) || "-midibank".equals(flag);}
    static boolean sessionAudio(String text){
        return Pattern.compile("(?i)(?:^|[\\s\"])-(music|midibank)(?=[\\s\"]|$)").matcher(text).find();
    }

    // Shared options are a prefix in the validated identity, stripped before SDL.
    static final class Routing {
        String bank,track;
        final String[] nativeArgs;
        Routing(String[] args){
            int i=0;
            while(i+1<args.length && audio(args[i])){
                if(args[i].equals("-music"))track=args[i+1];else bank=args[i+1];
                i+=2;
            }
            nativeArgs=Arrays.copyOfRange(args,i,args.length);
        }
    }
    private final List<String> mounts=new ArrayList<>();
    private String cwd="";

    static String[] scripts(File root)throws IOException{
        if(root==null || !root.isDirectory() || !root.canRead())
            throw new IOException("The preset folder is missing or inaccessible. Check Game folder & mods and storage access.");
        File[] files=root.listFiles();
        if(files==null)throw new IOException("Cannot read the preset folder. Check storage access.");
        List<String> names=new ArrayList<>();
        for(File f:files){
            String name=f.getName();
            if(!name.toLowerCase(Locale.ROOT).endsWith(".bat") || !f.isFile())continue;
            try {if(scoped(root,name).equals(new File(root.getCanonicalFile(),name)))names.add(name);}
            catch(IOException ignored){}
        }
        Collections.sort(names,String.CASE_INSENSITIVE_ORDER);
        return names.toArray(new String[0]);
    }

    static File scoped(File root,String path) throws IOException {
        if(path.isEmpty() || path.startsWith("/") || path.contains(":") ||
                Arrays.asList(path.split("/")).contains("..") || path.indexOf('\0')>=0)
            throw new IOException("Unsafe path: "+path);
        if(root==null)return null;
        File f=new File(root,path).getCanonicalFile();
        if(!f.equals(root.getCanonicalFile()) && !f.getPath().startsWith(root.getCanonicalPath()+File.separator))
            throw new IOException("Outside game folder: "+path);
        return f;
    }

    private String expand(String line) throws IOException {
        Matcher m=Pattern.compile("%~dp0|%([a-zA-Z_][a-zA-Z_0-9]*)%",Pattern.CASE_INSENSITIVE).matcher(line);
        StringBuffer out=new StringBuffer();
        while(m.find()){
            String value=m.group(1)==null?"./":vars.get(m.group(1));
            if(value==null || out.length()+value.length()>65536)throw new IOException("Unknown or oversized variable");
            m.appendReplacement(out,Matcher.quoteReplacement(value));
        }
        return m.appendTail(out).toString();
    }

    static BatchLaunch read(String source,File root,GamePreset game) throws IOException {
        return read(source,root,game,true);
    }
    static BatchLaunch read(String source,File root,GamePreset game,boolean mp3)throws IOException{
        return parse(source,root,game,mp3,false);
    }
    static BatchLaunch parse(String source,File root,GamePreset game,boolean mp3,boolean editing)throws IOException{
        return parseTree(source,ResourceTree.local(root),game,mp3,editing);
    }
    static BatchLaunch parseTree(String source,ResourceTree root,GamePreset game,boolean mp3,boolean editing)throws IOException{
        BatchLaunch result=new BatchLaunch();
        if (game == GamePreset.SHADOWWARRIOR && source.trim().isEmpty()) return result;
        boolean found=false;
        if(source.length()>65536)throw new IOException("Script too large");
        for(String raw:source.replaceFirst("^\\uFEFF","").split("\\r?\\n")){
            String line=raw.trim().replaceFirst("^@","").trim().replace('\\','/');
            if(line.isEmpty())continue;
            if(line.matches(".*[&|<>^!].*"))throw new IOException("Shell operators are forbidden");
            if(line.matches("(?i)(rem( .*)?|::.*|echo off|cls|pause)"))continue;
            line=result.expand(line);
            Matcher set=Pattern.compile("(?i)set +([a-z_][a-z_0-9]*)=([a-z0-9_ ./-]+)").matcher(line);
            if(set.matches()){
                result.vars.put(set.group(1),set.group(2));
                continue;
            }
            List<String> words=tokenize(line);
            if(words.isEmpty())throw new IOException("Empty command");
            String exe=words.remove(0).toLowerCase(Locale.ROOT);
            if(exe.equals("cd")){
                if(words.size()==2 && words.get(0).equalsIgnoreCase("/d"))words.remove(0);
                if(words.size()!=1)throw new IOException("Expected cd /d folder");
                String dir=words.get(0);
                checkResource(root,dir);
                if(!dir.equals("./") && !dir.equals("."))result.cwd+=(dir.startsWith("./")?dir.substring(2):dir)+"/";
                checkResource(root,result.cwd);
                continue;
            }
            if(game==GamePreset.SHADOWWARRIOR && exe.matches("(sw|voidsw)([.]exe)?"))exe="eduke32";
            if(!exe.matches("(\\./)?_?eduke32(\\.exe)?"))throw new IOException("Unsupported command: "+exe);
            if(found)throw new IOException("Multiple launches require a runner");
            found=true;
            result.validate(words,root,game);
        }
        if(!found)throw new IOException("Expected eduke32");
        for(Map.Entry<String,String> request:result.requested.entrySet()){
            String flag=request.getKey(), value=request.getValue();
            MapCatalog catalog=MapCatalog.loadTree(root,game,result.mounts,flag,result.script);
            result.catalogs.put(flag,catalog);
            if(!mp3 && flag.equals("-music"))
                catalog.names.values().removeIf(n->n.toLowerCase(Locale.ROOT).endsWith(".mp3"));
            if(!editing && flag.equals("-d") && value.isEmpty())throw new IOException("-d needs a demo path");
            if(value.isEmpty()){result.warnings.add(flag+" needs a file");continue;}
            String lower=value.toLowerCase(Locale.ROOT);
            if(flag.equals("-music") && lower.endsWith(".mp3") && (!mp3 || game==GamePreset.NBLOOD)){
                result.warnings.add(game==GamePreset.NBLOOD?"NBlood has no MP3 decoder":"MP3 playback is disabled");
                continue;
            }
            String resolved=catalog.resolveTree(root,value);
            if(!editing && resolved==null && flag.equals("-d"))
                throw new IOException("Demo unavailable or incompatible: "+value);
            if(resolved==null){result.warnings.add("Unavailable or incompatible "+flag+" file: "+value);continue;}
            if(definition(flag)){
                result.args.add(flag+resolved);
            }else if(audio(flag)){
                result.args.add(0,resolved);
                result.args.add(0,flag);
            }else if(game==GamePreset.NBLOOD || game==GamePreset.EXHUMED){
                result.args.add("-playback");
                result.args.add(resolved);
            }else result.args.add((game==GamePreset.SHADOWWARRIOR?"-dp":"-d")+resolved);
        }
        Routing route=new Routing(result.args.toArray(new String[0]));
        if(route.track!=null && !route.track.toLowerCase(Locale.ROOT).endsWith(".mid") && route.bank!=null){
            int bank=result.args.indexOf("-midibank");
            result.args.subList(bank,bank+2).clear();
            result.warnings.add("MIDI bank only applies to MIDI tracks");
        }
        if(result.maps!=null){
            result.maps=MapCatalog.loadTree(root,game,result.mounts);
            String resolved=result.map==null?null:result.maps.names.get(result.map);
            if(resolved==null && result.map!=null && (result.map.contains("/") || result.map.contains("\\"))){
                String loose=ResourceTree.relative(result.map);
                if(root!=null && root.isFile(loose) && root.length(loose)>0 && result.map.toLowerCase(Locale.ROOT).endsWith(".map")
                        && result.map.getBytes(java.nio.charset.StandardCharsets.UTF_8).length<240)resolved=result.map;
            }
            if(resolved==null)result.warnings.add(result.map==null?"-map needs a map":"Unavailable map: "+result.map);
            else {
                if(result.requested.containsKey("-d") && !result.requested.get("-d").isEmpty())
                    throw new IOException("Choose either a demo or a map");
                if(game==GamePreset.SHADOWWARRIOR && resolved.getBytes(java.nio.charset.StandardCharsets.UTF_8).length>=16)throw new IOException("VoidSW map path must fit 15 bytes");
                result.args.add("-map");result.args.add(resolved);
            }
        }
        return result;
    }

    private static void checkResource(ResourceTree root,String path)throws IOException{ResourceTree.relative(path);if(root!=null)root.check(path);}

    static String option(String word){
        String flag=word.toLowerCase(Locale.ROOT);
        if(Arrays.asList(FLAGS).contains(flag))return flag;
        return flag.matches("-[jghx].+")?flag.substring(0,2):"";
    }
    static boolean repeatable(String flag){return flag.equals("-j") || flag.equals("-g");}
    static boolean takesValue(String flag){return !flag.equals("-debug") && !flag.equals("-forcegl");}

    private void validate(List<String> words,ResourceTree root,GamePreset game)throws IOException {
        Set<String> seen=new HashSet<>();
        for(int i=0;i<words.size();i++){
            String raw=words.get(i), flag=raw.toLowerCase(Locale.ROOT);
            String key=option(raw);
            if(!key.isEmpty() && !repeatable(key) && !seen.add(key))throw new IOException("Duplicate "+key);
            if(flag.equals("-debug")){ debug=true; continue; }
            if(flag.equals("-forcegl")){warnings.add("-forcegl is a Windows driver override and is ignored on Android");continue;}
            if(!audio(flag) && !flag.equals("-d") && !flag.equals("-map") && game!=GamePreset.DUKE3D && game!=GamePreset.BLOODCM)
                throw new IOException("Unsupported for "+game.title+": "+raw);
            String value="";
            if(!Arrays.asList(FLAGS).contains(flag)){
                if(!flag.matches("-[jghx].+"))throw new IOException("Unknown option: "+raw);
                value=raw.substring(2);
                flag=flag.substring(0,2);
            } else if(i+1<words.size() && !words.get(i+1).startsWith("-"))value=words.get(++i);
            if(definition(flag)){
                if(!value.isEmpty()){
                    checkResource(root,value);
                    value=cwd+value;
                    checkResource(root,value);
                    if(flag.equals("-x"))script=true;
                }
                requested.put(flag,value);
                continue;
            }
            if(audio(flag) || flag.equals("-d")){

                if(flag.equals("-midibank") && !supportsMidiBank(game))
                    throw new IOException(game==GamePreset.SHADOWWARRIOR
                            ? "VoidSW supports FLAC and OGG tracks" : "Exhumed uses CD audio, not a MIDI bank");
                if(!value.isEmpty()){
                    checkResource(root,value);
                    value=cwd+value;
                    checkResource(root,value);
                    String lower=value.toLowerCase(Locale.ROOT);
                    if(flag.equals("-d") && !MapCatalog.demoType(game,lower))
                        throw new IOException("Incompatible demo format for "+game.title);
                    if(flag.equals("-midibank") && !lower.endsWith(".sf2"))throw new IOException("Expected a SoundFont .sf2");
                    if(game==GamePreset.SHADOWWARRIOR && flag.equals("-music")){
                        if(!lower.endsWith(".flac") && !lower.endsWith(".ogg") && !lower.endsWith(".mid"))throw new IOException("Expected FLAC, OGG or MIDI");
                    }else if(flag.equals("-music") && !lower.endsWith(".mid") && !lower.endsWith(".mp3") && !lower.endsWith(".ogg"))
                        throw new IOException("Expected a MIDI, Ogg Vorbis or MP3 track");
                    if(game==GamePreset.EXHUMED && lower.endsWith(".mid"))throw new IOException("Exhumed supports MP3 tracks only");
                }
                requested.put(flag,value);
                continue;
            }
            if(flag.equals("-map")){

                maps=new MapCatalog();
                if(!value.isEmpty()){
                    checkResource(root,value);
                    map=cwd+value;
                    checkResource(root,map);
                }
                continue;
            }
            if(value.isEmpty()){warnings.add(flag+" needs a path");continue;}
            checkResource(root,value);
            value=cwd+value;
            String file=ResourceTree.relative(value);
            boolean dir=flag.equals("-j")||flag.equals("-game_dir");
            if(root==null || !(dir?root.isDirectory(file):root.isFile(file))){
                warnings.add("Unavailable: "+value);
                continue;
            }
            if(dir || flag.equals("-g")){
                if(flag.equals("-game_dir")){mounts.add(flag);mounts.add(value);}
                else mounts.add(flag+value);
            }
            if(flag.length()==2)args.add(flag+value);
            else {args.add(flag);args.add(value);}
        }
    }

    static String suffix(String name,int delta){
        Matcher m=Pattern.compile("(?i)^(.*?)([0-9]*)(?:\\.bat)?$").matcher(name);
        if(!m.matches() || m.group(2).length()>9)return name;
        String n=m.group(2);
        return m.group(1)+String.format(Locale.ROOT,"%0"+(n.isEmpty()?3:n.length())+"d",
                Math.max(0,(n.isEmpty()?0:Integer.parseInt(n))+delta))+".bat";
    }
    static final class Token {
        final int start,end;
        final String value;
        Token(int start,int end,String value){this.start=start;this.end=end;this.value=value;}
    }
    // The editor tolerates an unfinished quote. Execution always uses strict mode.
    static List<Token> tokens(String line,boolean editing)throws IOException{
        List<Token> result=new ArrayList<>();
        StringBuilder token=new StringBuilder();
        int start=-1;
        boolean quoted=false;
        for(int i=0;i<line.length();i++){
            char c=line.charAt(i);
            if(Character.isWhitespace(c) && !quoted){
                if(start>=0)result.add(new Token(start,i,token.toString()));
                start=-1;
                token.setLength(0);
                continue;
            }
            if(start<0)start=i;
            if(c=='"')quoted=!quoted;
            else if(!editing && (c=='%' || c=='!' || (!quoted && "&|<>^".indexOf(c)>=0)))
                throw new IOException("Batch variables and shell operators are not supported");
            else token.append(c);
        }
        if(quoted && !editing)throw new IOException("Unclosed quote in batch launch command");
        if(start>=0)result.add(new Token(start,line.length(),token.toString()));
        return result;
    }
    private static List<String> tokenize(String line)throws IOException{
        List<String> result=new ArrayList<>();
        for(Token token:tokens(line,false))result.add(token.value);
        return result;
    }
}

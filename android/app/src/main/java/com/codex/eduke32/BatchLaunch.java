package com.codex.eduke32;

import java.io.*;
import java.util.*;
import java.util.regex.*;

/** Static import only. No process, environment or shell access. */
final class BatchLaunch {
    static final String[] FLAGS={"-map","-d","-j","-game_dir","-g","-h","-x","-forcegl","-debug"};
    final List<String> args=new ArrayList<>();
    final List<String> warnings=new ArrayList<>();
    private final Map<String,String> vars=new TreeMap<>(String.CASE_INSENSITIVE_ORDER);
    boolean debug;
    private String cwd="";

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
        BatchLaunch result=new BatchLaunch();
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
                scoped(root,dir);
                if(!dir.equals("./") && !dir.equals("."))result.cwd+=(dir.startsWith("./")?dir.substring(2):dir)+"/";
                scoped(root,result.cwd);
                continue;
            }
            if(!exe.matches("(\\./)?_?eduke32(\\.exe)?"))throw new IOException("Unsupported command: "+exe);
            if(found)throw new IOException("Multiple launches require a runner");
            found=true;
            result.validate(words,root,game);
        }
        if(!found)throw new IOException("Expected eduke32");
        return result;
    }

    private void validate(List<String> words,File root,GamePreset game)throws IOException {
        for(int i=0;i<words.size();i++){
            String raw=words.get(i), flag=raw.toLowerCase(Locale.ROOT);
            if(flag.equals("-debug")){ debug=true; continue; }
            if(game!=GamePreset.DUKE3D && game!=GamePreset.BLOODCM)
                throw new IOException("Unsupported for "+game.title+": "+raw);
            if(flag.equals("-forcegl")){args.add(flag);continue;}
            String value="";
            if(!Arrays.asList(FLAGS).contains(flag)){
                if(!flag.matches("-[jghx].+"))throw new IOException("Unknown option: "+raw);
                value=raw.substring(2);
                flag=flag.substring(0,2);
            } else if(i+1<words.size() && !words.get(i+1).startsWith("-"))value=words.get(++i);
            if(value.isEmpty()){warnings.add(flag+" needs a path");continue;}
            scoped(root,value);
            value=cwd+value;
            File file=scoped(root,value);
            boolean dir=flag.equals("-j")||flag.equals("-game_dir");
            if(flag.equals("-d")){
                String lower=value.toLowerCase(Locale.ROOT);
                if(lower.endsWith(".dmo") && game!=GamePreset.DUKE3D)
                    throw new IOException("DOS demos require Duke Nukem 3D");
                if(!lower.endsWith(".dmo") && !lower.endsWith(".edm"))
                    throw new IOException("Expected .edm or Duke .dmo");
                // Native VFS also searches mounted game archives.
                args.add("-d"+value);
                continue;
            }
            if(file==null || !(dir?file.isDirectory():file.isFile())){
                warnings.add("Unavailable: "+value);
                continue;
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
    private static List<String> tokenize(String line) throws IOException {
        List<String> tokens=new ArrayList<>();StringBuilder token=new StringBuilder();
        boolean quoted=false,started=false;
        for(int i=0;i<line.length();i++) {
            char c=line.charAt(i);
            if(c=='"') {quoted=!quoted;started=true;}
            else if(c=='%' || c=='!' || (!quoted && "&|<>^".indexOf(c)>=0))
                throw new IOException("Batch variables and shell operators are not supported");
            else if(Character.isWhitespace(c)&&!quoted) {
                if(started) {tokens.add(token.toString());token.setLength(0);started=false;}
            } else {token.append(c);started=true;}
        }
        if(quoted)throw new IOException("Unclosed quote in batch launch command");
        if(started)tokens.add(token.toString());
        return tokens;
    }
}

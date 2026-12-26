package com.codex.eduke32;
import java.io.IOException;
import java.util.*;
final class SafLaunchArgs {
    String mainGroup="DUKE3D.GRP";
    final List<String> directories=new ArrayList<>(), args=new ArrayList<>();
    static SafLaunchArgs parse(String text)throws IOException{
        SafLaunchArgs out=new SafLaunchArgs();
        List<String> words=new ArrayList<>();
        StringBuilder word=new StringBuilder();boolean quoted=false;
        if(text.length()>8192)throw new IOException("Arguments too long");
        for(char c:text.toCharArray()){
            if(c=='"'){quoted=!quoted;continue;}
            if(Character.isWhitespace(c)&&!quoted){if(word.length()>0){words.add(word.toString());word.setLength(0);}continue;}
            word.append(c);
        }
        if(quoted)throw new IOException("Unclosed quote");
        if(word.length()>0)words.add(word.toString());
        for(int i=0;i<words.size();i++){
            String flag=words.get(i),lower=flag.toLowerCase(Locale.ROOT);
            if(i==0&&(lower.equals("eduke32")||lower.equals("eduke32.exe")))continue;
            if(Arrays.asList("-nosetup","-usecwd","-noautoload","-forcegl","-nomonsters","-nosound","-nomusic").contains(lower)){
                out.args.add(lower);continue;
            }
            String path=null;
            if(Arrays.asList("-gamegrp","-g","-grp","-x","-h","-mx","-mh","-map","-j","-game_dir","-d").contains(lower)){
                if(++i>=words.size())throw new IOException("Missing path for "+flag);
                path=words.get(i);
            }else if(lower.length()>2&&Arrays.asList("-g","-x","-h","-j","-d").contains(lower.substring(0,2))){
                path=flag.substring(2);lower=lower.substring(0,2);
            }else throw new IOException("Unsupported option: "+flag);
            path=path.replace('\\','/');
            if(path.isEmpty()||path.startsWith("/")||path.startsWith("-")||path.contains(":")||path.indexOf(0)>=0||
                    Arrays.asList(path.split("/")).contains("..")||path.getBytes(java.nio.charset.StandardCharsets.UTF_8).length>=240)
                throw new IOException("Use a relative resource path: "+path);
            if(lower.equals("-gamegrp"))out.mainGroup=path;
            else if(lower.equals("-j")||lower.equals("-game_dir"))out.directories.add(path);
            else {out.args.add(lower);out.args.add(path);}
        }
        return out;
    }
    String[] nativeArgs(){
        List<String> result=new ArrayList<>(Arrays.asList("-gamegrp",mainGroup,"-nosetup","-usecwd"));
        result.addAll(args);return result.toArray(new String[0]);
    }
}

package com.codex.eduke32;

import java.io.IOException;
import java.util.*;

public class CommandCursorTest {
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    static CommandCursor cursor(String s){
        return new CommandCursor(s.replace("|",""),s.indexOf('|'),GamePreset.DUKE3D);
    }
    public static void main(String[] args)throws Exception{
        CommandCursor blank=cursor("eduke32 -map|");
        check(!blank.flags.contains("-map") && blank.context.equals("-map"));
        check(cursor("eduke32 |").flags.contains("-map"));
        check(cursor("eduke32 -g \"example -map -d.grp\" |").flags.contains("-map"));
        check(cursor("eduke32 -g \"file -map |name.grp\"").context.equals("-g"));
        check(cursor("eduke32 -map A.map\neduke32 |").flags.contains("-map"));
        check(cursor("eduke32 |\neduke32 -music song.mid").flags.contains("-music"));
        check(!cursor("eduke32 | -MAP -debug").flags.contains("-map"));
        check(cursor("eduke32 -g a.grp -jmods |").flags.containsAll(Arrays.asList("-g","-j")));
        check(cursor("eduke32 -map E1|L1.map -debug").flagText("-d").equals(" -d"));
        String line="eduke32 -map \"old map.map\" -debug";
        CommandCursor inside=new CommandCursor(line,line.indexOf("old")+1,GamePreset.DUKE3D);
        check((line.substring(0,inside.start)+inside.valueText("new map.map")+line.substring(inside.end))
                .equals("eduke32 -map \"new map.map\" -debug"));
        for(String flag:BatchLaunch.FLAGS){
            String cmd="eduke32 "+flag+" "+flag;
            boolean duplicate=false;
            try{BatchLaunch.read(cmd,null,GamePreset.DUKE3D);}
            catch(IOException e){if(!e.getMessage().startsWith("Duplicate "))throw e;duplicate=true;}
            check(duplicate!=BatchLaunch.repeatable(flag));
        }
    }
}

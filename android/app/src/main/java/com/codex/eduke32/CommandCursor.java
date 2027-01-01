package com.codex.eduke32;

import java.util.*;
import static com.codex.eduke32.BatchLaunch.Token;

/** Token spans are local to the invocation containing the caret. */
final class CommandCursor {
    final List<String> flags=new ArrayList<>();
    String context="",partial="";
    int start,end,flagStart,flagEnd;
    private final String text;
    private boolean empty;

    CommandCursor(String text,int cursor,GamePreset game){
        this.text=text;
        int offset=text.lastIndexOf('\n',cursor-1)+1;
        int last=text.indexOf('\n',cursor);
        String line=text.substring(offset,last<0?text.length():last);
        int caret=cursor-offset;
        start=end=flagStart=flagEnd=cursor;
        List<Token> tokens;
        try {tokens=BatchLaunch.tokens(line,true);}
        catch(java.io.IOException impossible){throw new AssertionError(impossible);}
        empty=tokens.isEmpty();
        int first=0;
        if(!empty){
            Token exe=tokens.get(0);
            if(exe.value.matches("(?i)@?(?:\\.[/\\\\])?_?eduke32(?:\\.exe)?")){
                first=1;
                if(caret<exe.end)flagStart=flagEnd=offset+exe.end;
            }else if(!exe.value.startsWith("-"))return;
        }
        Set<String> used=new HashSet<>();
        for(int i=first;i<tokens.size();i++){
            Token token=tokens.get(i);
            if(line.charAt(token.start)=='"')continue;
            String flag=BatchLaunch.option(token.value);
            if(flag.isEmpty()){
                if(token.value.startsWith("-") && token.start<caret && caret<=token.end){
                    flagStart=offset+token.start;
                    flagEnd=offset+token.end;
                    partial=token.value.toLowerCase(Locale.ROOT);
                }
                continue;
            }
            if(!BatchLaunch.repeatable(flag))used.add(flag);
            if(!BatchLaunch.takesValue(flag) || token.value.length()!=flag.length()){
                if(caret>token.start && caret<=token.end)flagStart=flagEnd=offset+token.end;
                continue;
            }
            Token next=i+1<tokens.size()?tokens.get(i+1):null;
            boolean hasValue=next!=null && !next.value.startsWith("-");
            int stop=hasValue?next.end:next==null?line.length():next.start;
            if(caret>token.start && caret<=stop)flagStart=flagEnd=offset+(hasValue?next.end:Math.max(caret,token.end));
            if(caret>=token.end && caret<=stop){
                context=flag;
                start=offset+(hasValue?next.start:Math.max(token.end,caret));
                end=hasValue?offset+next.end:start;
                if(cursor>start)partial=text.substring(start,cursor).replace("\"","").toLowerCase(Locale.ROOT);
            }
            if(hasValue)i++;
        }
        for(String flag:BatchLaunch.FLAGS){
            if(used.contains(flag))continue;
            if(game!=GamePreset.DUKE3D && game!=GamePreset.BLOODCM
                    && !Arrays.asList("-map","-d","-music","-midibank","-debug").contains(flag))continue;
            if(flag.equals("-midibank") && !BatchLaunch.supportsMidiBank(game))continue;
            flags.add(flag);
        }
    }

    private String separated(String item,int from,int to){
        boolean left=from>0 && !Character.isWhitespace(text.charAt(from-1));
        boolean right=to==text.length() || !Character.isWhitespace(text.charAt(to)) || text.charAt(to)=='\n' || text.charAt(to)=='\r';
        return (left?" ":"")+item+(right?" ":"");
    }
    String flagText(String flag){
        return separated((empty?"eduke32 ":"")+flag,flagStart,flagEnd);
    }
    String valueText(String value){
        return separated(value.contains(" ")?"\""+value+"\"":value,start,end);
    }
}

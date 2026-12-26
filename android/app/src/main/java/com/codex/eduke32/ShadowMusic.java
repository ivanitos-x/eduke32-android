package com.codex.eduke32;

import java.io.File;
import java.io.IOException;
import java.util.Collections;
import java.util.LinkedHashSet;
import java.util.Locale;
import java.util.Map;

/** VoidSW supplies RedBookSong numbers. Preserve file case on Android storage. */
final class ShadowMusic implements AndroidMusicPlayer.Tracks {
    private final String forced;
    private final Map<String,String> files;

    ShadowMusic(File folder,String override){
        this(ResourceTree.local(folder),override);
    }
    ShadowMusic(ResourceTree folder,String override){
        forced=override;
        Map<String,String> catalog=Collections.emptyMap();
        if(forced==null){
            try {
                catalog=MapCatalog.loadTree(folder,GamePreset.SHADOWWARRIOR,Collections.emptyList(),"-music",false).names;
            } catch(IOException ignored){ /* Leave playback to the native game. */ }
        }
        files=catalog;
    }

    public Iterable<String> candidates(int track){
        if(forced!=null)return Collections.singletonList(forced);
        if(track<0)return Collections.emptyList();
        LinkedHashSet<String> ordered=new LinkedHashSet<>();
        String padded=String.format(Locale.ROOT,"%02d",track);
        for(String ext:new String[]{".flac",".ogg"})
            for(String number:new String[]{padded,Integer.toString(track)})
                for(String prefix:new String[]{"Track","music/Track","music/",""}){
                    String name=files.get(prefix+number+ext);
                    if(name!=null)ordered.add(name);
                }
        return ordered;
    }
}

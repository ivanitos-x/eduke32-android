package com.codex.eduke32;

import android.media.MediaPlayer;
import java.io.File;
import java.io.IOException;
import java.util.Collections;

// Shared Android decoder for loose soundtracks. Each engine supplies its own
// ordered, relative track names. Archive and MIDI playback stay with audiolib.
final class AndroidMusicPlayer {
    interface Tracks { Iterable<String> candidates(int track); }

    private MediaPlayer player;
    private boolean paused, background, finished;
    private ResourceTree root;
    private Tracks tracks=track -> Collections.emptyList();

    synchronized void configure(File folder,Tracks adapter){
        configure(ResourceTree.local(folder),adapter);
    }
    synchronized void configure(ResourceTree folder,Tracks adapter){
        stop();
        root=folder;
        tracks=adapter;
    }

    private void update(){
        if(player==null || finished)return;
        if(background || paused){
            if(player.isPlaying())player.pause();
        }else if(!player.isPlaying())player.start();
    }

    synchronized void background(boolean value){
        background=value;
        try { update(); } catch(IllegalStateException e){ stop(); }
    }

    private void stop(){
        if(player!=null)player.release();
        player=null;
    }

    private boolean open(String name,int volume,boolean loop){
        if(name==null)return false;
        try {
            if(root==null)return false;
            player=new MediaPlayer();
            try(java.io.FileInputStream file=root.open(name)){
                player.setDataSource(file.getFD());
            }
            player.setLooping(loop);
            player.setOnCompletionListener(p->{ synchronized(this){ if(player==p)finished=true; } });
            player.prepare();
            paused=finished=false;
            player.setVolume(volume/255f,volume/255f);
            update();
            return true;
        } catch(IOException | RuntimeException e){ stop(); return false; }
    }

    synchronized boolean control(int command,int track,int volume,boolean loop){
        try {
            switch(command){
                case 0: stop(); return false;
                case 1:
                    stop();
                    for(String name:tracks.candidates(track))
                        if(open(name,volume,loop))return true;
                    return false;
                case 2: paused=track!=0; update(); break;
                case 3: if(player!=null)player.setVolume(volume/255f,volume/255f); break;
            }
            return player!=null && !finished;
        } catch(IllegalStateException e){ stop(); return false; }
    }
}

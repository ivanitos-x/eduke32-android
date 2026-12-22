package com.codex.eduke32;

import android.view.MotionEvent;
import android.view.View;
import java.util.function.Consumer;
import java.util.function.IntConsumer;
import java.util.function.LongSupplier;

/** Touch targets for Duke's engine-drawn demo strip. No Android widgets are drawn. */
final class DemoPlaybackControls {
    // The original SLIDEBAR uses RS_STRETCH, so its 320-unit X coordinates fill the surface.
    private static final float TRACK_START=62f, TRACK_END=182f;
    private final View surface;
    private final LongSupplier state;
    private final Consumer<Boolean> pause;
    private final Runnable exportAction;
    private final IntConsumer seek, preview;
    private final int[] origin=new int[2];
    private int pointer=-1;
    private boolean dragging;

    DemoPlaybackControls(View surface, LongSupplier state, Consumer<Boolean> pause,
                         IntConsumer seek, IntConsumer preview, Runnable exportAction) {
        this.surface=surface;
        this.state=state;
        this.pause=pause;
        this.seek=seek;
        this.preview=preview;
        this.exportAction=exportAction;
    }

    void cancel() {
        if(dragging)preview.accept(0);
        dragging=false;
        pointer=-1;
    }

    boolean touch(MotionEvent event) {
        int action=event.getActionMasked();
        if(action==MotionEvent.ACTION_CANCEL) {
            boolean handled=pointer!=-1;
            cancel();
            return handled;
        }
        if(action!=MotionEvent.ACTION_DOWN && pointer==-1)return false;
        long snapshot=state.getAsLong();
        if(snapshot<=0 || surface.getWidth()==0 || surface.getHeight()==0) {
            boolean handled=pointer!=-1;
            cancel();
            return handled;
        }
        int index=action==MotionEvent.ACTION_DOWN?0:event.findPointerIndex(pointer);
        if(index<0){cancel();return true;}
        surface.getLocationOnScreen(origin);
        float x=(event.getRawX()-event.getX()+event.getX(index)-origin[0])*320f/surface.getWidth();
        float y=(event.getRawY()-event.getY()+event.getY(index)-origin[1])/surface.getHeight();
        int total=(int)(snapshot>>>32);
        int tick=1+Math.round(Math.max(0f,Math.min(1f,(x-TRACK_START)/(TRACK_END-TRACK_START)))
                * Math.max(0,total-2));
        if(action==MotionEvent.ACTION_DOWN) {
            if(y<0.01f || y>0.18f || x<8f || (x>194f && x<245f) || x>315f)return false;
            pointer=event.getPointerId(index);
            dragging=x>=54f && x<=194f;
            if(dragging)preview.accept(tick);
        }else if(action==MotionEvent.ACTION_UP ||
                (action==MotionEvent.ACTION_POINTER_UP && index==event.getActionIndex())){
            if(dragging) {
                seek.accept(tick);
                dragging=false; // Keeps the selected tick visible until the engine reaches it.
            } else if(x>=245f && x<=315f && y>=.01f && y<=.18f) exportAction.run();
            else if(x>=8f && x<54f && y>=0.01f && y<=0.18f)pause.accept((snapshot&1)==0);
            cancel();
        }else if(action==MotionEvent.ACTION_MOVE && dragging)preview.accept(tick);
        return true;
    }
}

package com.codex.eduke32;

// Activity dispatch owns the raw Shadow Warrior menu stream on the UI thread.
// Pointer IDs can be reused; downTime distinguishes late events from a new press.
final class SharedMenuPointerOwner {
    interface Sink { void pointer(int phase,float x,float y); }
    private int pointer=-1, mode=-1;
    private long downTime;

    void begin(int nextMode,long time,int id,float x,float y,Sink sink) {
        cancel(sink);
        if(nextMode!=3 && nextMode!=4) return;
        pointer=id; mode=nextMode; downTime=time;
        sink.pointer(0,x,y);
    }
    int pointerFor(int nextMode,long time,Sink sink) {
        if(pointer<0 || downTime!=time) return -1;
        cancelUnlessMode(nextMode,sink);
        return pointer;
    }
    void move(float x,float y,Sink sink) {
        if(pointer>=0)sink.pointer(1,x,y);
    }
    void finish(float x,float y,Sink sink) {
        if(pointer<0)return;
        pointer=-1;mode=-1;
        sink.pointer(2,x,y);
    }
    void cancelUnlessMode(int nextMode,Sink sink) {
        if(pointer>=0 && mode!=nextMode)cancel(sink);
    }
    void cancel(Sink sink) {
        if(pointer<0)return;
        pointer=-1;mode=-1;
        sink.pointer(3,0,0);
    }
}

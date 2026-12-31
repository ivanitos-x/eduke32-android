package com.codex.eduke32;

import java.util.ArrayList;
import java.util.List;

public final class SharedMenuPointerOwnerTest {
    static final class Trace implements SharedMenuPointerOwner.Sink {
        final List<String> entries=new ArrayList<>();
        public void pointer(int phase,float x,float y){entries.add(phase+":"+x+":"+y);}
        void check(String... expected){
            if(!entries.equals(List.of(expected)))throw new AssertionError(entries+" != "+List.of(expected));
            entries.clear();
        }
    }
    public static void main(String[] args){
        SharedMenuPointerOwner owner=new SharedMenuPointerOwner();
        Trace trace=new Trace();
        // First DOWN captured before child mode refresh is preserved.
        owner.begin(3,100,0,160,80,trace);
        owner.cancelUnlessMode(3,trace);
        if(owner.pointerFor(3,100,trace)!=0)throw new AssertionError();
        owner.finish(160,80,trace);
        trace.check("0:160.0:80.0","2:160.0:80.0");
        // Valid list drag including footer region coordinates is unchanged.
        owner.begin(4,200,2,160,145,trace);
        owner.cancelUnlessMode(4,trace);
        owner.move(160,100,trace);owner.finish(160,100,trace);
        trace.check("0:160.0:145.0","1:160.0:100.0","2:160.0:100.0");
        owner.begin(4,210,2,160,190,trace);owner.finish(160,190,trace);
        trace.check("0:160.0:190.0","2:160.0:190.0");
        // Focus/pause/resize/layout takeover uses explicit cancel.
        for(int i=0;i<4;i++){
            long t=300+i;
            owner.begin(3,t,1,160,80,trace);owner.cancel(trace);owner.cancel(trace);
            if(owner.pointerFor(3,t,trace)>=0)throw new AssertionError("late event revived canceled owner");
            trace.check("0:160.0:80.0","3:0.0:0.0");
        }
        owner.begin(3,400,1,160,80,trace);owner.cancelUnlessMode(4,trace);
        if(owner.pointerFor(4,400,trace)>=0)throw new AssertionError();
        owner.begin(4,410,1,160,190,trace);
        if(owner.pointerFor(4,400,trace)>=0)throw new AssertionError("late old MOVE/UP/CANCEL accepted");
        if(owner.pointerFor(4,410,trace)!=1)throw new AssertionError("new owner lost");
        owner.finish(160,190,trace);
        trace.check("0:160.0:80.0","3:0.0:0.0","0:160.0:190.0","2:160.0:190.0");
        owner.begin(3,500,3,130,120,trace);owner.begin(3,501,3,140,100,trace);
        if(owner.pointerFor(3,500,trace)>=0)throw new AssertionError();
        if(owner.pointerFor(3,501,trace)!=3)throw new AssertionError();
        owner.finish(140,100,trace);
        trace.check("0:130.0:120.0","3:0.0:0.0","0:140.0:100.0","2:140.0:100.0");
        owner.begin(5,600,0,0,0,trace);
        trace.check();
        System.out.println("SharedMenuPointerOwner: valid taps/drag/footer + lifecycle/late owner parity passed");
    }
}

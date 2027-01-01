package com.codex.eduke32;
import java.io.IOException;
import java.util.concurrent.*;
class SessionLeasePolicyTest {
    public static void main(String[] args)throws Exception{
        assert SessionLeasePolicy.authority(false,false,true,true).equals("com.codex.eduke32.debug");
        assert SessionLeasePolicy.authority(true,true,true,true).equals("com.codex.eduke32");
        assert SessionLeasePolicy.authority(true,true,false,false).equals("com.codex.eduke32");
        try{SessionLeasePolicy.authority(true,false,true,true);throw new AssertionError("old release accepted");}catch(IOException expected){}
        try{SessionLeasePolicy.authority(true,true,true,false);throw new AssertionError("old debug accepted");}catch(IOException expected){}
        boolean[] busy={false};
        SessionLeasePolicy s=new SessionLeasePolicy((v,p,r,n)->busy[0]=v,false);
        Object a=new Object(), b=new Object(), game=new Object();
        ExecutorService ex=Executors.newFixedThreadPool(2);
        CountDownLatch start=new CountDownLatch(1);
        Future<SessionLeasePolicy.Result> fa=ex.submit(()->{start.await();return s.reserve("rel","r",a);});
        Future<SessionLeasePolicy.Result> fb=ex.submit(()->{start.await();return s.reserve("dbg","d",b);});
        start.countDown();
        assert (fa.get()==SessionLeasePolicy.Result.GRANTED) != (fb.get()==SessionLeasePolicy.Result.GRANTED);
        ex.shutdown();
        if(s.ownerPackage().equals("dbg")){s.cancel("dbg","d",b);assert s.reserve("rel","r",a)==SessionLeasePolicy.Result.GRANTED;}
        assert busy[0]&&s.phase()==SessionLeasePolicy.Phase.RESERVED;
        assert !s.attach("dbg","r",a,game);
        assert !s.attach("rel","wrong",a,game);
        assert s.attach("rel","r",a,game);
        s.died(a);assert s.phase()==SessionLeasePolicy.Phase.ATTACHED;
        assert !s.start("dbg","r",game);
        assert s.start("rel","r",game);
        assert s.requestStop("rel")==null;
        assert s.requestStop("dbg")==game;
        assert s.requestStop("dbg")==null;
        assert s.reserve("dbg","d",b)==SessionLeasePolicy.Result.WAIT;
        assert !s.acknowledge("rel","wrong",game,true);
        assert s.acknowledge("rel","r",game,true);
        assert s.reserve("dbg","d",b)==SessionLeasePolicy.Result.WAIT;
        s.died(game);
        assert !busy[0]&&s.phase()==SessionLeasePolicy.Phase.IDLE;
        assert s.reserve("dbg","d",b)==SessionLeasePolicy.Result.GRANTED;
        s.cancel("dbg","wrong",b);assert busy[0];
        s.cancel("dbg","d",b);assert !busy[0];
        assert s.reserve("dbg","d",b)==SessionLeasePolicy.Result.GRANTED;
        assert s.attach("dbg","d",b,game);
        assert s.start("dbg","d",game);
        assert !s.acknowledge("dbg","d",game,false);
        s.died(game);assert busy[0]&&s.phase()==SessionLeasePolicy.Phase.UNKNOWN;
        assert s.reserve("rel","r",a)==SessionLeasePolicy.Result.HOLD;
        assert !s.recoverConfirmed("dbg","d",false,true);
        assert !s.recoverConfirmed("dbg","d",true,false);
        assert !s.recoverConfirmed("rel","d",true,true);
        assert s.recoverConfirmed("dbg","d",true,true);
        SessionLeasePolicy restart=new SessionLeasePolicy((v,p,r,n)->{},true,"rel","r",true);
        assert restart.reserve("rel","r",a)==SessionLeasePolicy.Result.HOLD;
        assert !restart.recoverConfirmed("rel","r",true,false);
        assert restart.recoverConfirmed("rel","r",true,true);
        SessionLeasePolicy failed=new SessionLeasePolicy((v,p,r,n)->{throw new IOException("disk");},false);
        assert failed.reserve("rel","r",a)==SessionLeasePolicy.Result.HOLD;
        SessionLeasePolicy reserveDeath=new SessionLeasePolicy((v,p,r,n)->{},false);
        assert reserveDeath.reserve("rel","r",a)==SessionLeasePolicy.Result.GRANTED;
        reserveDeath.died(a);assert reserveDeath.phase()==SessionLeasePolicy.Phase.IDLE;
        assert !reserveDeath.attach("rel","r",a,game);
        assert reserveDeath.reserve("rel","r",a)==SessionLeasePolicy.Result.GRANTED;
        assert reserveDeath.attach("rel","r",a,game);
        assert reserveDeath.abortBeforeStart("rel","r",game);
        assert reserveDeath.phase()==SessionLeasePolicy.Phase.IDLE;
        assert reserveDeath.reserve("rel","r",a)==SessionLeasePolicy.Result.GRANTED;
        assert reserveDeath.attach("rel","r",a,game);
        reserveDeath.died(game);assert reserveDeath.phase()==SessionLeasePolicy.Phase.IDLE;
        assert reserveDeath.reserve("rel","r",a)==SessionLeasePolicy.Result.GRANTED;
        assert reserveDeath.attach("rel","r",a,game);assert reserveDeath.start("rel","r",game);
        assert !reserveDeath.abortBeforeStart("rel","r",game);
        reserveDeath.died(game);assert reserveDeath.phase()==SessionLeasePolicy.Phase.UNKNOWN;
        assert reserveDeath.recoverConfirmed("rel","r",true,true);
        System.out.println("PASS session lease simultaneous reserve, exact token, stop, saved ACK+death, failure/unknown, cancel, broker crash");
    }
}

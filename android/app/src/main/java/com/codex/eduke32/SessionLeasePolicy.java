package com.codex.eduke32;
import java.io.IOException;
import java.util.Objects;

/** One coordinator owns each reservation. Only verified quiescence may recover UNKNOWN. */
final class SessionLeasePolicy {
    enum Phase { IDLE, RESERVED, ATTACHED, ACTIVE, STOPPING, ACKED, UNKNOWN }
    enum Result { GRANTED, WAIT, HOLD }
    interface Journal { void store(boolean busy,String pkg,String request,boolean started) throws IOException; }
    private final Journal journal;
    private Phase phase;
    private String pkg, request;
    private Object holder;
    private boolean started;
    SessionLeasePolicy(Journal j, boolean busy) {this(j,busy,null,null,false);}
    SessionLeasePolicy(Journal j,boolean busy,String p,String r,boolean started) {
        journal=j;phase=busy?Phase.UNKNOWN:Phase.IDLE;pkg=p;request=r;this.started=started;
    }
    static String authority(boolean release,boolean releaseProtocol,boolean debug,boolean debugProtocol)throws IOException {
        if((release&&!releaseProtocol)||(debug&&!debugProtocol))
            throw new IOException("Update both EDuke32 variants before launching (old package installed)");
        if(!release&&!debug)throw new IOException("No trusted EDuke32 package");
        return release?"com.codex.eduke32":"com.codex.eduke32.debug";
    }
    synchronized Phase phase(){return phase;}
    synchronized String ownerPackage(){return pkg;}
    synchronized String ownerRequest(){return request;}
    synchronized boolean ownerStarted(){return started;}
    synchronized Object holder(){return holder;}
    private boolean same(String p,String r,Object h) {
        return Objects.equals(pkg,p)&&Objects.equals(request,r)&&holder==h;
    }
    private boolean durable(boolean busy) {
        try {journal.store(busy,pkg,request,started);return true;}
        catch(IOException|RuntimeException error){phase=Phase.UNKNOWN;return false;}
    }
    synchronized Result reserve(String p,String r,Object h) {
        if(p==null||r==null||h==null||phase==Phase.UNKNOWN)return Result.HOLD;
        if(phase==Phase.RESERVED&&same(p,r,h))return Result.GRANTED;
        if(phase!=Phase.IDLE)return Result.WAIT;
        pkg=p;request=r;holder=h;started=false;
        if(!durable(true))return Result.HOLD;
        phase=Phase.RESERVED;return Result.GRANTED;
    }
    synchronized boolean attach(String p,String r,Object reservation,Object endpoint) {
        if(phase!=Phase.RESERVED||!same(p,r,reservation)||endpoint==null||endpoint==reservation)return false;
        holder=endpoint;phase=Phase.ATTACHED;return true;
    }
    synchronized boolean start(String p,String r,Object endpoint) {
        if(phase!=Phase.ATTACHED||!same(p,r,endpoint))return false;
        started=true;
        if(!durable(true))return false;
        phase=Phase.ACTIVE;return true;
    }
    synchronized boolean abortBeforeStart(String p,String r,Object endpoint) {
        if(phase!=Phase.ATTACHED||started||!same(p,r,endpoint))return false;
        clear();return phase==Phase.IDLE;
    }
    synchronized Object requestStop(String requesterPackage) {
        if(phase!=Phase.ACTIVE||Objects.equals(pkg,requesterPackage))return null;
        phase=Phase.STOPPING;return holder;
    }
    synchronized boolean acknowledge(String p,String r,Object endpoint,boolean flushed) {
        if((phase!=Phase.ACTIVE&&phase!=Phase.STOPPING)||!same(p,r,endpoint))return false;
        if(!flushed){phase=Phase.UNKNOWN;return false;}
        // Native exit and final publication are confirmed. Normal live broker waits for death.
        if(!durable(false))return false;
        phase=Phase.ACKED;return true;
    }
    synchronized void cancel(String p,String r,Object reservation) {
        if(phase==Phase.RESERVED&&same(p,r,reservation))clear();
    }
    synchronized void died(Object endpoint) {
        if(holder!=endpoint||endpoint==null)return;
        if(phase==Phase.RESERVED||phase==Phase.ATTACHED||phase==Phase.ACKED)clear();
        else if(phase==Phase.ACTIVE||phase==Phase.STOPPING)phase=Phase.UNKNOWN;
    }
    synchronized boolean recoverConfirmed(String p,String r,boolean bothQuiescent,boolean recovered) {
        if(phase!=Phase.UNKNOWN||p==null||r==null||!Objects.equals(pkg,p)||!Objects.equals(request,r)
                ||!bothQuiescent||(started&&!recovered))return false;
        clear();return phase==Phase.IDLE;
    }
    private void clear() {
        if(!durable(false))return;
        pkg=null;request=null;holder=null;started=false;phase=Phase.IDLE;
    }
}
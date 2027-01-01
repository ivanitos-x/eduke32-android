package com.codex.eduke32;

import android.app.Service;
import android.content.Intent;
import android.os.*;
import android.util.AtomicFile;
import java.io.*;
import java.util.IdentityHashMap;
import java.util.Properties;

/** Explicit bound service. Every IPC validates its caller; no intent-based stop commands. */
public final class SessionArbiterService extends Service {
    static final String DESCRIPTOR="com.codex.eduke32.session.v1";
    static final String STOP_DESCRIPTOR=DESCRIPTOR+".stop";
    static final int STATUS=IBinder.FIRST_CALL_TRANSACTION, RESERVE=STATUS+1, ATTACH=STATUS+2,
        CANCEL=STATUS+3, ACK=STATUS+4, START=STATUS+5, ABORT=STATUS+6, LOCAL_STATUS=STATUS+7, RECOVER_LOCAL=STATUS+8;
    private final Object gate=new Object();
    private final IdentityHashMap<IBinder,IBinder.DeathRecipient> deaths=new IdentityHashMap<>();
    private SessionLeasePolicy policy;
    private AtomicFile journal;
    private int endpointPid=-1;
    private boolean recoveryRunning;
    private String recoveryAttempt;
    private final Binder service=new Binder(){
        @Override protected boolean onTransact(int code, Parcel data, Parcel reply,int flags)throws RemoteException {
            if(code==INTERFACE_TRANSACTION){reply.writeString(DESCRIPTOR);return true;}
            if(code<STATUS||code>RECOVER_LOCAL)return super.onTransact(code,data,reply,flags);
            data.enforceInterface(DESCRIPTOR);
            try {
                String pkg=SessionPeerIdentity.caller(SessionArbiterService.this,Binder.getCallingUid());
                int pid=Binder.getCallingPid();
                long identity=Binder.clearCallingIdentity();
                try {
                    String result=transactVerified(code,data,pkg,pid);
                    reply.writeNoException();reply.writeString(result);return true;
                }finally{Binder.restoreCallingIdentity(identity);}
            }catch(IOException|RuntimeException e){reply.writeException(new SecurityException(e.getMessage()));return true;}
        }
    };
    private String transactVerified(int code,Parcel data,String pkg,int pid)throws IOException,RemoteException{
        String request=data.readString();
        IBinder holder=data.readStrongBinder(),endpoint=data.readStrongBinder();
        boolean flushed=data.readInt()!=0;
        String authority=SessionPeerIdentity.authority(this);
        if(code==STATUS){synchronized(gate){return policy.phase().name();}}
        if(code==LOCAL_STATUS||code==RECOVER_LOCAL){
            if(!authority.equals(pkg)||authority.equals(getPackageName()))
                throw new IOException("Untrusted recovery coordinator");
            return code==LOCAL_STATUS?(localQuiescent()?"QUIESCENT":"BUSY"):(recoverLocal(request)?"OK":"HOLD");
        }
        if(!getPackageName().equals(authority)&&code!=CANCEL&&code!=ACK&&code!=ABORT)
            throw new IOException("Session broker changed; close the other game");
        if(request==null||!request.matches("[0-9a-f-]{36}")||holder==null)
            throw new IOException("Invalid session request");
        String result;
        IBinder stop=null;
        synchronized(gate){
            if(code==RESERVE){
                Object old=policy.holder();
                if(old!=holder&&policy.phase()==SessionLeasePolicy.Phase.IDLE)watch(holder);
                SessionLeasePolicy.Result r=policy.reserve(pkg,request,holder);
                if(r!=SessionLeasePolicy.Result.GRANTED&&old!=holder)unwatch(holder);
                result=r.name();
                if(r==SessionLeasePolicy.Result.WAIT)stop=(IBinder)policy.requestStop(pkg);
                if(r==SessionLeasePolicy.Result.HOLD&&policy.phase()==SessionLeasePolicy.Phase.UNKNOWN){
                    if(!recoveryRunning&&!request.equals(recoveryAttempt))startRecovery(request);
                    if(recoveryRunning)result="WAIT";
                }
            } else if(code==ATTACH){
                if(endpoint==null||pid<=0)throw new IOException("Missing game endpoint");
                watch(endpoint);
                boolean ok=policy.attach(pkg,request,holder,endpoint);
                if(ok){endpointPid=pid;unwatch(holder);}else if(policy.holder()!=endpoint)unwatch(endpoint);
                result=ok?"OK":"HOLD";
            } else if(code==CANCEL){
                policy.cancel(pkg,request,holder);
                if(policy.holder()!=holder)unwatch(holder);
                result="OK";
            } else {
                if(pid<=0||pid!=endpointPid)throw new IOException("Incorrect game endpoint process");
                if(code==START)result=policy.start(pkg,request,holder)?"OK":"HOLD";
                else if(code==ABORT){
                    boolean ok=policy.abortBeforeStart(pkg,request,holder);
                    if(ok)unwatch(holder);
                    result=ok?"OK":"HOLD";
                }else result=policy.acknowledge(pkg,request,holder,flushed)?"OK":"HOLD";
            }
        }
        if(stop!=null)sendStop(stop);
        return result;
    }
    @Override public void onCreate(){
        super.onCreate();
        journal=new AtomicFile(new File(getFilesDir(),"exclusive-game-session-v1"));
        boolean busy=true,started=true;
        String owner=null,request=null;
        try {
            Properties record=new Properties();
            try(FileInputStream in=journal.openRead()){record.load(in);}
            busy=!"IDLE".equals(record.getProperty("state"));
            owner=record.getProperty("owner");request=record.getProperty("request");
            started=!"false".equals(record.getProperty("started"));
        }catch(FileNotFoundException noRecord){busy=journal.getBaseFile().exists();}
        catch(IOException|RuntimeException unknown){busy=true;}
        policy=new SessionLeasePolicy(this::persist,busy,owner,request,started);
    }
    private void persist(boolean busy,String pkg,String request,boolean started)throws IOException{
        Properties record=new Properties();record.setProperty("state",busy?"BUSY":"IDLE");
        if(busy){
            if(!SessionPeerIdentity.trustedPackage(pkg)||request==null)throw new IOException("Missing durable session owner");
            record.setProperty("owner",pkg);record.setProperty("request",request);record.setProperty("started",Boolean.toString(started));
        }
        FileOutputStream out=journal.startWrite();
        try{record.store(out,"Exclusive game session");out.getFD().sync();journal.finishWrite(out);}
        catch(IOException|RuntimeException e){journal.failWrite(out);throw e;}
    }
    @Override public IBinder onBind(Intent intent){return service;}
    private boolean localQuiescent(){
        return GameSession.pid(this)==0&&!SessionLeaseClient.localLaunching();
    }
    private boolean recoverLocal(String request){
        if(request==null||!localQuiescent())return false;
        boolean recovered=GameSession.recoverClosedSession(this,request);
        return recovered&&localQuiescent();
    }
    // Only the broker, while UNKNOWN and withholding all reservations, can initiate reconciliation.
    private void startRecovery(String attempt){
        recoveryAttempt=attempt;recoveryRunning=true;
        String owner=policy.ownerPackage(),request=policy.ownerRequest();
        boolean started=policy.ownerStarted();
        new Thread(()->{
            SessionLeaseClient.Connection peerConnection=null;
            try{
                if(!SessionPeerIdentity.trustedPackage(owner)||request==null||
                        !SessionPeerIdentity.installedTrusted(this,owner)||!localQuiescent())return;
                String peer=SessionPeerIdentity.counterpart(getPackageName());
                if(SessionPeerIdentity.installedTrusted(this,peer)){
                    peerConnection=new SessionLeaseClient.Connection(this,peer);
                    peerConnection.bind();peerConnection.await();
                    if(!peerQuiescent(peerConnection))return;
                }
                boolean repaired=!started;
                if(started) repaired=owner.equals(getPackageName())?recoverLocal(request):
                    peerConnection!=null&&"OK".equals(SessionLeaseClient.call(peerConnection.remote,RECOVER_LOCAL,request,null,null,false));
                if(!repaired||!localQuiescent()||!peerQuiescent(peerConnection)||
                        !getPackageName().equals(SessionPeerIdentity.authority(this)))return;
                synchronized(gate){policy.recoverConfirmed(owner,request,true,repaired);}
            }catch(IOException|RuntimeException e){DiagnosticApp.stage("Closed game reconciliation failed: "+e.getMessage());}
            finally{if(peerConnection!=null)peerConnection.close();synchronized(gate){recoveryRunning=false;}}
        },"ClosedGameRecovery").start();
    }
    private boolean peerQuiescent(SessionLeaseClient.Connection peer)throws IOException{
        if(peer==null)return true;
        return "IDLE".equals(SessionLeaseClient.call(peer.remote,STATUS,null,null,null,false))&&
            "QUIESCENT".equals(SessionLeaseClient.call(peer.remote,LOCAL_STATUS,null,null,null,false));
    }
    private void watch(IBinder b)throws RemoteException{
        if(deaths.containsKey(b))return;
        IBinder.DeathRecipient d=()->{synchronized(gate){policy.died(b);deaths.remove(b);}};
        b.linkToDeath(d,0);deaths.put(b,d);
    }
    private void unwatch(IBinder b){
        IBinder.DeathRecipient d=deaths.remove(b);
        if(d!=null)try{b.unlinkToDeath(d,0);}catch(RuntimeException ignored){}
    }
    private void sendStop(IBinder endpoint){
        Parcel data=Parcel.obtain();
        try{
            data.writeInterfaceToken(STOP_DESCRIPTOR);
            if(!endpoint.transact(IBinder.FIRST_CALL_TRANSACTION,data,null,IBinder.FLAG_ONEWAY))
                DiagnosticApp.stage("Game handoff stop endpoint unavailable");
        }catch(RemoteException|RuntimeException e){DiagnosticApp.stage("Game handoff request failed: "+e.getClass().getSimpleName());}
        finally{data.recycle();}
    }
}
package com.codex.eduke32;

import android.app.Activity;
import android.content.*;
import android.os.*;
import java.io.IOException;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

/** Explicit, authenticated bindings; the launcher waits only on a worker thread. */
final class SessionLeaseClient {
    private static final String EXTRA="exclusive_game_session_v1";
    private static final java.util.concurrent.atomic.AtomicInteger preparing=new java.util.concurrent.atomic.AtomicInteger();
    private SessionLeaseClient(){}
    static boolean localLaunching(){return preparing.get()!=0;}
    static final class Connection implements ServiceConnection {
        final Context app;
        final String pkg;
        final CountDownLatch connected=new CountDownLatch(1);
        volatile IBinder remote;
        private boolean bound;
        Connection(Context c,String p){app=c.getApplicationContext();pkg=p;}
        void bind()throws IOException{
            try {
                bound=app.bindService(new Intent().setComponent(new ComponentName(pkg,SessionPeerIdentity.SERVICE)),this,Context.BIND_AUTO_CREATE);
                if(!bound)throw new IOException("Cannot connect to EDuke32 session coordinator");
            }catch(RuntimeException e){throw new IOException("Cannot bind EDuke32 session coordinator",e);}
        }
        IBinder await()throws IOException{
            try{if(!connected.await(5,TimeUnit.SECONDS)||remote==null)throw new IOException("Session coordinator unavailable");}
            catch(InterruptedException e){Thread.currentThread().interrupt();throw new IOException("Session request cancelled",e);}
            return remote;
        }
        @Override public void onServiceConnected(ComponentName name,IBinder service){
            if(pkg.equals(name.getPackageName())&&SessionPeerIdentity.SERVICE.equals(name.getClassName()))remote=service;
            connected.countDown();
        }
        @Override public void onServiceDisconnected(ComponentName name){remote=null;connected.countDown();}
        @Override public void onNullBinding(ComponentName name){remote=null;connected.countDown();}
        void close(){if(bound){bound=false;try{app.unbindService(this);}catch(RuntimeException ignored){}}}
    }
    static String call(IBinder remote,int method,String request,IBinder holder,IBinder endpoint,boolean flushed)throws IOException{
        if(remote==null)throw new IOException("Session coordinator disconnected");
        Parcel data=Parcel.obtain(),reply=Parcel.obtain();
        try {
            data.writeInterfaceToken(SessionArbiterService.DESCRIPTOR);
            data.writeString(request);data.writeStrongBinder(holder);data.writeStrongBinder(endpoint);data.writeInt(flushed?1:0);
            if(!remote.transact(method,data,reply,0))throw new IOException("Incompatible EDuke32 session service");
            reply.readException();return reply.readString();
        }catch(RemoteException|RuntimeException error){throw new IOException("Session coordinator: "+error.getMessage(),error);}
        finally{data.recycle();reply.recycle();}
    }
    static final class Reservation {
        final Connection broker,other;
        final IBinder token=new Binder();
        final String request;
        private final AtomicBoolean closed=new AtomicBoolean();
        private volatile boolean granted;
        void markGranted(){granted=true;preparing.incrementAndGet();}
        Reservation(Connection b,Connection o,String r){broker=b;other=o;request=r;}
        void addTo(Intent i)throws IOException {
            if(broker.remote==null)throw new IOException("Session coordinator disconnected");
            Bundle b=new Bundle();b.putBinder("broker",broker.remote);b.putBinder("holder",token);
            b.putString("package",broker.pkg);b.putString("request",request);i.putExtra(EXTRA,b);
        }
        void close(){
            if(!closed.compareAndSet(false,true))return;
            if(granted)preparing.decrementAndGet();
            new Thread(()->{
                try{call(broker.remote,SessionArbiterService.CANCEL,request,token,null,false);}
                catch(IOException ignored){}
                finally{broker.close();if(other!=null)other.close();}
            },"SessionLeaseCancel").start();
        }
    }
    static Reservation acquire(Context c,String request,AtomicBoolean cancelled)throws IOException{
        String authority=SessionPeerIdentity.authority(c),peer=SessionPeerIdentity.counterpart(authority);
        Connection broker=new Connection(c,authority);
        Connection other=SessionPeerIdentity.installedTrusted(c,peer)?new Connection(c,peer):null;
        Reservation lease=new Reservation(broker,other,request);
        boolean success=false;
        try{
            broker.bind();if(other!=null)other.bind();
            broker.await();if(other!=null)other.await();
            long deadline=SystemClock.elapsedRealtime()+15000;
            do{
                if(cancelled.get())throw new IOException("Launch cancelled");
                if(!authority.equals(SessionPeerIdentity.authority(c)))throw new IOException("Installed EDuke32 variants changed");
                if(other!=null&&!"IDLE".equals(call(other.remote,SessionArbiterService.STATUS,null,null,null,false)))
                    throw new IOException("Previous session coordinator still owns a game; close it first");
                String result=call(broker.remote,SessionArbiterService.RESERVE,request,lease.token,null,false);
                if("GRANTED".equals(result)){
                    if(cancelled.get())throw new IOException("Launch cancelled");
                    lease.markGranted();
                    // If the broker died before our local preparation guard was installed,
                    // the stale reservation cannot proceed into profile preparation.
                    if(!authority.equals(SessionPeerIdentity.authority(c))||cancelled.get()||
                           !"GRANTED".equals(call(broker.remote,SessionArbiterService.RESERVE,request,lease.token,null,false)))
                        throw new IOException("Session reservation changed; launch cancelled");
                    success=true;return lease;
                }
                if(!"WAIT".equals(result))throw new IOException("Previous game recovery blocked; close both games, restore the selected folder access, and retry in the old variant. Saves retained");
                try{Thread.sleep(180);}catch(InterruptedException e){Thread.currentThread().interrupt();throw new IOException("Launch cancelled",e);}
            }while(SystemClock.elapsedRealtime()<deadline);
            throw new IOException("Other game did not finish saving; launch cancelled");
        }finally{if(!success)lease.close();}
    }
    static final class GameLease {
        final String request;
        final IBinder broker, endpoint;
        // Keep this binding until the game process exits.
        final Connection connection;
        GameLease(String request,IBinder broker,IBinder endpoint,Connection c){
            this.request=request;this.broker=broker;this.endpoint=endpoint;connection=c;
        }
        boolean start(){
            java.util.concurrent.FutureTask<String> task=new java.util.concurrent.FutureTask<>(()->call(broker,SessionArbiterService.START,request,endpoint,null,false));
            new Thread(task,"GameLeaseStart").start();
            try{return "OK".equals(task.get(3,TimeUnit.SECONDS));}catch(Exception e){task.cancel(true);return false;}
        }
        void abortBeforeStart(){try{call(broker,SessionArbiterService.ABORT,request,endpoint,null,false);}catch(IOException e){DiagnosticApp.stage("Pre-native reservation abort unavailable");}}
        void acknowledge(boolean flushed){
            java.util.concurrent.FutureTask<String> task=new java.util.concurrent.FutureTask<>(()->
                    call(broker,SessionArbiterService.ACK,request,endpoint,null,flushed));
            new Thread(task,"GameLeaseAck").start();
            try {
                if(!"OK".equals(task.get(3,TimeUnit.SECONDS)))DiagnosticApp.stage("Game handoff not acknowledged; saves retained");
            }catch(Exception e){task.cancel(true);DiagnosticApp.stage("Game handoff acknowledgement unavailable: "+e.getMessage());}
        }
    }
    static GameLease attach(Activity activity,Intent i,Runnable stop)throws IOException{
        java.util.concurrent.FutureTask<GameLease> task=new java.util.concurrent.FutureTask<>(()->attachWorker(activity,i,stop));
        new Thread(task,"GameLeaseAttach").start();
        try{return task.get(3,TimeUnit.SECONDS);}
        catch(Exception error){task.cancel(true);throw new IOException("Game lease attach timed out or failed; native launch blocked",error);}
    }
    private static GameLease attachWorker(Activity activity,Intent i,Runnable stop)throws IOException{
        Bundle b=i.getBundleExtra(EXTRA);
        String request=i.getStringExtra(GameSession.REQUEST),authority=SessionPeerIdentity.authority(activity);
        if(b==null||request==null||!request.equals(b.getString("request"))||!authority.equals(b.getString("package")))
            throw new IOException("Missing exclusive game reservation");
        IBinder broker=b.getBinder("broker"),reservation=b.getBinder("holder");
        if(broker==null||reservation==null)throw new IOException("Missing game session endpoint");
        Handler main=new Handler(Looper.getMainLooper());
        Binder endpoint=new Binder(){
            @Override protected boolean onTransact(int code,Parcel data,Parcel reply,int flags)throws RemoteException{
                if(code!=IBinder.FIRST_CALL_TRANSACTION)return super.onTransact(code,data,reply,flags);
                data.enforceInterface(SessionArbiterService.STOP_DESCRIPTOR);
                try {
                    if(!authority.equals(SessionPeerIdentity.caller(activity,Binder.getCallingUid())))
                        throw new IOException("Untrusted handoff requester");
                    main.post(stop);return true;
                }catch(IOException e){throw new SecurityException(e.getMessage());}
            }
        };
        Connection connection=new Connection(activity,authority);
        connection.bind();
        boolean ok=false;
        try{
            ok="OK".equals(call(broker,SessionArbiterService.ATTACH,request,reservation,endpoint,false));
            if(!ok)throw new IOException("Game reservation expired; return to launcher");
            return new GameLease(request,broker,endpoint,connection);
        }finally{if(!ok)connection.close();}
    }
}
package com.codex.eduke32;

import android.content.Context;
import android.content.ComponentName;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.os.Build;
import java.io.IOException;
import java.security.MessageDigest;
import java.util.Locale;

/** Trust only the two published package identities and their actual signing certificates. */
final class SessionPeerIdentity {
    static final String RELEASE="com.codex.eduke32", DEBUG="com.codex.eduke32.debug";
    static final String SERVICE="com.codex.eduke32.SessionArbiterService";
    private static final String RELEASE_CERT="e0af350e2d4037d74d27ce9c4c6f859b3185dc53b99847d908bb34b0dd2629fd";
    private static final String DEBUG_CERT="28d72855b6c92f7f1177bdbcf7b043a11081636f89328c660c2021dff1b55887";
    private SessionPeerIdentity(){}
    static boolean trustedPackage(String p){return RELEASE.equals(p)||DEBUG.equals(p);}
    @SuppressWarnings("deprecation")
    static boolean installedTrusted(Context c,String p)throws IOException {
        if(!trustedPackage(p))throw new IOException("Untrusted session package");
        PackageManager pm=c.getPackageManager();
        try {
            PackageInfo i=pm.getPackageInfo(p,Build.VERSION.SDK_INT>=28?PackageManager.GET_SIGNING_CERTIFICATES:PackageManager.GET_SIGNATURES);
            Signature[] signs=Build.VERSION.SDK_INT>=28&&i.signingInfo!=null?i.signingInfo.getApkContentsSigners():i.signatures;
            if(signs==null||signs.length!=1)throw new IOException("Unexpected session package signing identity");
            byte[] digest=MessageDigest.getInstance("SHA-256").digest(signs[0].toByteArray());
            StringBuilder hex=new StringBuilder(64);
            for(byte b:digest)hex.append(String.format(Locale.ROOT,"%02x",b&255));
            if(!(RELEASE.equals(p)?RELEASE_CERT:DEBUG_CERT).equals(hex.toString()))
                throw new IOException("Untrusted EDuke32 signing certificate: "+p);
            return true;
        } catch(PackageManager.NameNotFoundException absent){return false;}
        catch(IOException e){throw e;}
        catch(Exception e){throw new IOException("Cannot verify EDuke32 package",e);}
    }
    static String caller(Context c,int uid)throws IOException {
        String[] all=c.getPackageManager().getPackagesForUid(uid);
        if(all==null||all.length!=1||!trustedPackage(all[0])||!installedTrusted(c,all[0]))
            throw new IOException("Untrusted session caller");
        return all[0];
    }
    static String authority(Context c)throws IOException {
        boolean release=installedTrusted(c,RELEASE), debug=installedTrusted(c,DEBUG);
        return SessionLeasePolicy.authority(release,release&&supportsService(c,RELEASE),debug,debug&&supportsService(c,DEBUG));
    }
    private static boolean supportsService(Context c,String p) {
        try {
            android.content.pm.ServiceInfo i=c.getPackageManager().getServiceInfo(new ComponentName(p,SERVICE),0);
            return i.enabled&&i.exported;
        } catch(PackageManager.NameNotFoundException e){return false;}
    }
    static String counterpart(String p){return RELEASE.equals(p)?DEBUG:RELEASE;}
}
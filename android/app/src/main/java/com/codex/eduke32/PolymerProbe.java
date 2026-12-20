package com.codex.eduke32;

import android.media.Image;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import android.os.SystemClock;
import java.io.File;
import java.io.IOException;
import java.nio.ByteBuffer;

/** One second of silent, offline Duke playback for device validation. */
final class PolymerProbe implements AutoCloseable {
    private static final int W=640,H=360,FPS=60;
    private final File temp, output;
    private final MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();
    private MediaCodec encoder;
    private MediaMuxer mux;
    private int track=-1, samples, submitted, lit, shadowed;

    PolymerProbe(File dir) throws IOException {
        temp=new File(dir,"polymer-probe.partial");
        output=new File(dir,"polymer-probe.mp4");
        MediaFormat format=MediaFormat.createVideoFormat("video/avc",W,H);
        format.setInteger(MediaFormat.KEY_COLOR_FORMAT,MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Flexible);
        format.setInteger(MediaFormat.KEY_FRAME_RATE,FPS);
        format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL,1);
        format.setInteger(MediaFormat.KEY_BIT_RATE,4_000_000);
        try {
            encoder=MediaCodec.createEncoderByType("video/avc");
            encoder.configure(format,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);
            encoder.start();
            mux=new MediaMuxer(temp.getPath(),MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
        } catch(IOException | RuntimeException e) {
            close();
            throw e;
        }
    }

    void write(ByteBuffer pixels,int width,int height,int frame,int lights,int shadows) throws IOException {
        if(frame!=submitted || frame>=FPS) throw new IOException("Non-sequential render");
        if(lights>0) lit++;
        if(shadows>0) shadowed++;
        long deadline=SystemClock.elapsedRealtime()+10000;
        int slot;
        while((slot=encoder.dequeueInputBuffer(10000))<0) drain(false,deadline);
        Image image=encoder.getInputImage(slot);
        if(image==null) throw new IOException("No writable YUV image");
        convert(pixels,width,height,image.getPlanes());
        boolean last=++submitted==FPS;
        encoder.queueInputBuffer(slot,0,W*H*3/2,frame*1_000_000L/FPS,last?MediaCodec.BUFFER_FLAG_END_OF_STREAM:0);
        drain(last,deadline);
        if(last) {
            if(samples!=FPS || lit==0 || shadowed==0)
                throw new IOException("Incomplete Polymer proof samples="+samples+" lit="+lit+" shadowed="+shadowed);
            mux.stop();
            mux.release();
            mux=null;
            encoder.release();
            encoder=null;
            if(!temp.renameTo(output)) throw new IOException("Cannot commit probe");
            android.util.Log.i("PolymerProbe","Rendered="+submitted+" samples="+samples+" lit="+lit+" shadowed="+shadowed);
        }
    }

    private void drain(boolean finish,long deadline) throws IOException {
        while(SystemClock.elapsedRealtime()<deadline) {
            int id=encoder.dequeueOutputBuffer(info,finish?10000:0);
            if(id==MediaCodec.INFO_TRY_AGAIN_LATER) {
                if(!finish) return;
                continue;
            }
            if(id==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                track=mux.addTrack(encoder.getOutputFormat());
                mux.start();
            } else if(id>=0) {
                try {
                    if(info.size>0 && (info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0) {
                        if(track<0 || info.presentationTimeUs!=samples*1_000_000L/FPS)
                            throw new IOException("Unexpected AVC timestamp at sample "+samples);
                        mux.writeSampleData(track,encoder.getOutputBuffer(id),info);
                        samples++;
                    }
                    if((info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM)!=0) return;
                } finally { encoder.releaseOutputBuffer(id,false); }
            }
        }
        throw new IOException("AVC encoder timeout");
    }

    // Center crop to 16:9, invert GL's bottom-up rows and honor codec plane strides.
    private static void convert(ByteBuffer src,int w,int h,Image.Plane[] planes) {
        int cw=Math.min(w,h*W/H),ch=Math.min(h,w*H/W);
        ByteBuffer y=planes[0].getBuffer(),u=planes[1].getBuffer(),v=planes[2].getBuffer();
        for(int j=0;j<H;j++) {
            int row=(h-1-((h-ch)/2+j*ch/H))*w;
            for(int i=0;i<W;i++) {
                int k=4*(row+(w-cw)/2+i*cw/W);
                int r=src.get(k)&255,g=src.get(k+1)&255,b=src.get(k+2)&255;
                y.put(offset(planes[0],i,j),(byte)(16+((66*r+129*g+25*b+128)>>8)));
                if(((i|j)&1)==0) {
                    u.put(offset(planes[1],i/2,j/2),(byte)(128+((-38*r-74*g+112*b+128)>>8)));
                    v.put(offset(planes[2],i/2,j/2),(byte)(128+((112*r-94*g-18*b+128)>>8)));
                }
            }
        }
    }

    private static int offset(Image.Plane plane,int x,int y) {
        return y*plane.getRowStride()+x*plane.getPixelStride();
    }

    @Override public void close() {
        if(encoder!=null) { encoder.release(); encoder=null; }
        if(mux!=null) { mux.release(); mux=null; }
        temp.delete();
    }
}

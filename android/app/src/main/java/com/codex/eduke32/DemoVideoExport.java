package com.codex.eduke32;

import android.media.Image;
import android.media.MediaCodec;
import android.media.MediaCodecInfo;
import android.media.MediaExtractor;
import android.media.MediaFormat;
import android.media.MediaMuxer;
import android.os.SystemClock;
import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.channels.FileLock;
import java.util.ArrayList;

/** Encodes frames and mixer samples on the game thread in presentation order. */
final class DemoVideoExport implements AutoCloseable {
    private final int W, H, fps, sampleRate, channels;
    private final int frameCount;
    private final long durationUs;
    private final File output, temp;
    private RandomAccessFile lockFile;
    private FileLock lock;
    private MediaMuxer mux;
    private boolean started;
    private final Track video = new Track();
    private final Track audio = new Track();
    private int frames, videoSamples;
    int encodedFrames() { return videoSamples; }
    private long pcmFrames;
    private long convertNanos, inputWaitNanos;
    private final ArrayList<Sample> pending = new ArrayList<>();

    private static final class Track {
        MediaCodec codec;
        MediaFormat outputFormat;
        final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();
        int index = -1;
        boolean ended;
    }

    private static final class Sample {
        final Track track;
        final ByteBuffer data;
        final MediaCodec.BufferInfo info = new MediaCodec.BufferInfo();

        Sample(Track track, ByteBuffer buffer) {
            this.track = track;
            data = ByteBuffer.allocateDirect(track.info.size);
            data.put(buffer).flip();
            info.set(0, track.info.size, track.info.presentationTimeUs, track.info.flags);
        }
    }

    DemoVideoExport(File files, int height, int fps, int sampleRate, int channels, int frameCount) throws IOException {
        W = height * 16 / 9;
        H = height;
        this.fps = fps;
        this.sampleRate = sampleRate;
        this.channels = channels;
        this.frameCount = frameCount;
        durationUs = frameCount * 1_000_000L / fps;
        File dir = new File(files, "demo-exports");
        if (!dir.isDirectory() && !dir.mkdirs() && !dir.isDirectory())
            throw new IOException("Cannot create demo-exports");
        output = new File(dir, "Duke-" + java.util.UUID.randomUUID() + ".mp4");
        temp = new File(dir, output.getName() + ".partial");

        try {
            lockFile = new RandomAccessFile(new File(dir, ".export.lock"), "rw");
            lock = lockFile.getChannel().tryLock();
            if (lock == null) throw new IOException("Another demo export is active");
            MediaFormat format = MediaFormat.createVideoFormat("video/avc", W, H);
            format.setInteger(MediaFormat.KEY_COLOR_FORMAT,
                    MediaCodecInfo.CodecCapabilities.COLOR_FormatYUV420Flexible);
            format.setInteger(MediaFormat.KEY_FRAME_RATE, fps);
            format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 2);
            format.setInteger(MediaFormat.KEY_BIT_RATE, Math.max(2_000_000, W * H * fps / 5));
            start(video, "video/avc", format);
            if (sampleRate > 0) {
                MediaFormat af = MediaFormat.createAudioFormat("audio/mp4a-latm", sampleRate, channels);
                af.setInteger(MediaFormat.KEY_AAC_PROFILE, MediaCodecInfo.CodecProfileLevel.AACObjectLC);
                af.setInteger(MediaFormat.KEY_BIT_RATE, 128_000);
                start(audio, "audio/mp4a-latm", af);
            }
            if (org.libsdl.app.BuildConfig.DIAGNOSTICS)
                android.util.Log.i("DemoExport", "Encoders started: " + W + "x" + H + " at " + fps
                        + " fps, target frames=" + frameCount + ", audio=" + sampleRate + "Hz/" + channels + "ch");
        } catch (IOException | RuntimeException failure) {
            close();
            throw failure;
        }
    }

    private static void start(Track track, String type, MediaFormat format) throws IOException {
        track.codec = MediaCodec.createEncoderByType(type);
        track.codec.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE);
        track.codec.start();
    }

    void write(ByteBuffer rgba, int width, int height, ByteBuffer pcm) throws IOException {
        DemoFramePixels.requireExactSize(width, height, W, H);
        long deadline = SystemClock.elapsedRealtime() + 10000;
        int slot = input(video, deadline);
        Image image = video.codec.getInputImage(slot);
        if (image == null) throw new IOException("Encoder has no writable YUV image");
        Image.Plane[] planes = image.getPlanes();
        long convertStart = org.libsdl.app.BuildConfig.DIAGNOSTICS ? System.nanoTime() : 0;
        DemoFramePixels.pack(rgba, W, H, plane(planes[0]), plane(planes[1]), plane(planes[2]));
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS)
            convertNanos += System.nanoTime() - convertStart;
        video.codec.queueInputBuffer(slot, 0, W * H * 3 / 2, frames * 1_000_000L / fps, 0);
        frames++;
        if (frames == 1 && org.libsdl.app.BuildConfig.DIAGNOSTICS)
            android.util.Log.i("DemoExport", "First video input queued from " + width + "x" + height);

        while (pcm != null && pcm.hasRemaining()) {
            slot = input(audio, deadline);
            ByteBuffer buffer = audio.codec.getInputBuffer(slot);
            int frameBytes = channels * 2;
            int count = Math.min(pcm.remaining(), buffer.remaining()) / frameBytes * frameBytes;
            if (count == 0) throw new IOException("AAC input buffer is too small");
            int end = pcm.limit();
            pcm.limit(pcm.position() + count);
            buffer.put(pcm);
            pcm.limit(end);
            audio.codec.queueInputBuffer(slot, 0, count, pcmFrames * 1_000_000L / sampleRate, 0);
            pcmFrames += count / frameBytes;
        }
        drain();
    }

    File finish() throws IOException {
        if (frames != frameCount) throw new IOException("Incomplete render");
        long deadline = SystemClock.elapsedRealtime() + 15000;
        video.codec.queueInputBuffer(input(video, deadline), 0, 0,
                frames * 1_000_000L / fps, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
        if (audio.codec != null)
            audio.codec.queueInputBuffer(input(audio, deadline), 0, 0,
                    pcmFrames * 1_000_000L / sampleRate, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
        while (!video.ended || (audio.codec != null && !audio.ended)) {
            if (SystemClock.elapsedRealtime() >= deadline) throw new IOException("Encoder drain timed out");
            drain();
            SystemClock.sleep(1);
        }
        if (!started || videoSamples != frames) throw new IOException("Incomplete video stream");
        MediaCodec.BufferInfo end = new MediaCodec.BufferInfo();
        end.set(0, 0, durationUs, MediaCodec.BUFFER_FLAG_END_OF_STREAM);
        mux.writeSampleData(video.index, ByteBuffer.allocateDirect(0), end);
        if (audio.index >= 0) mux.writeSampleData(audio.index, ByteBuffer.allocateDirect(0), end);
        mux.stop();
        mux.release();
        mux = null;
        verifyMp4();
        try (RandomAccessFile file = new RandomAccessFile(temp, "rw")) {
            file.getFD().sync();
        }
        if (!temp.renameTo(output)) throw new IOException("Cannot publish demo export");
        return output;
    }

    private void verifyMp4() throws IOException {
        MediaExtractor reader = new MediaExtractor();
        try {
            reader.setDataSource(temp.getPath());
            if (reader.getTrackCount() != (sampleRate > 0 ? 2 : 1))
                throw new IOException("Incorrect MP4 track count");
            for (int i = 0; i < reader.getTrackCount(); ++i) {
                MediaFormat format = reader.getTrackFormat(i);
                String mime = format.getString(MediaFormat.KEY_MIME);
                long duration = format.getLong(MediaFormat.KEY_DURATION);
                reader.selectTrack(i);
                reader.seekTo(0, MediaExtractor.SEEK_TO_CLOSEST_SYNC);
                if ("video/avc".equals(mime)) {
                    if (format.getInteger(MediaFormat.KEY_WIDTH) != W
                            || format.getInteger(MediaFormat.KEY_HEIGHT) != H
                            || Math.abs(duration - durationUs) > 1000)
                        throw new IOException("Incorrect MP4 video dimensions or duration");
                    int sample = 0;
                    while (reader.getSampleTrackIndex() == i) {
                        if (Math.abs(reader.getSampleTime() - sample * 1_000_000L / fps) > 1000)
                            throw new IOException("Incorrect MP4 frame timing");
                        sample++;
                        reader.advance();
                    }
                    if (sample != frameCount) throw new IOException("Incorrect MP4 frame count");
                } else if (!"audio/mp4a-latm".equals(mime) || sampleRate == 0
                        || reader.getSampleTrackIndex() != i
                        || format.getInteger(MediaFormat.KEY_SAMPLE_RATE) != sampleRate
                        || format.getInteger(MediaFormat.KEY_CHANNEL_COUNT) != channels
                        || Math.abs(duration - durationUs) > 1024 * 1_000_000L / sampleRate + 1000) {
                    throw new IOException("Incorrect MP4 audio track or duration");
                }
                reader.unselectTrack(i);
            }
        } finally {
            reader.release();
        }
    }

    private int input(Track track, long deadline) throws IOException {
        long started = org.libsdl.app.BuildConfig.DIAGNOSTICS ? System.nanoTime() : 0;
        try {
            while (SystemClock.elapsedRealtime() < deadline) {
                int slot = track.codec.dequeueInputBuffer(2000);
                if (slot >= 0) return slot;
                drain();
            }
            throw new IOException("Encoder input timed out");
        } finally {
            if (org.libsdl.app.BuildConfig.DIAGNOSTICS)
                inputWaitNanos += System.nanoTime() - started;
        }
    }

    private void drain() throws IOException {
        drain(video);
        if (audio.codec != null) drain(audio);
    }

    private void startMuxIfReady() throws IOException {
        if (started || videoSamples == 0 || video.outputFormat == null
                || (audio.codec != null && audio.outputFormat == null)) return;
        mux = new MediaMuxer(temp.getPath(), MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
        video.index = mux.addTrack(video.outputFormat);
        if (audio.codec != null) audio.index = mux.addTrack(audio.outputFormat);
        mux.start();
        started = true;
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS)
            android.util.Log.i("DemoExport", "Mux started after first video sample, audio=" + (audio.index >= 0));
        for (Sample sample : pending)
            mux.writeSampleData(sample.track.index, sample.data, sample.info);
        pending.clear();
    }

    private void drain(Track track) throws IOException {
        while (!track.ended) {
            int id = track.codec.dequeueOutputBuffer(track.info, 0);
            if (id == MediaCodec.INFO_TRY_AGAIN_LATER) return;
            if (id == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) {
                if (started) throw new IOException("Encoder output format changed after mux started");
                track.outputFormat = track.codec.getOutputFormat();
                startMuxIfReady();
            } else if (id >= 0) {
                try {
                    if (track.info.size > 0 && (track.info.flags & MediaCodec.BUFFER_FLAG_CODEC_CONFIG) == 0
                            && (track == video || track.info.presentationTimeUs < durationUs)) {
                        if (track == video) {
                            long expected = videoSamples * 1_000_000L / fps;
                            if (track.info.presentationTimeUs != expected)
                                throw new IOException("Video sample " + videoSamples + " PTS "
                                        + track.info.presentationTimeUs + " expected " + expected);
                            videoSamples++;
                            startMuxIfReady();
                        }
                        ByteBuffer data = track.codec.getOutputBuffer(id);
                        data.position(track.info.offset).limit(track.info.offset + track.info.size);
                        if (started) mux.writeSampleData(track.index, data, track.info);
                        else {
                            if (pending.size() == 120) throw new IOException("Encoder format timed out");
                            pending.add(new Sample(track, data));
                        }
                    }
                    track.ended = (track.info.flags & MediaCodec.BUFFER_FLAG_END_OF_STREAM) != 0;
                } finally {
                    track.codec.releaseOutputBuffer(id, false);
                }
            }
        }
    }

    private static DemoFramePixels.Plane plane(Image.Plane plane) {
        return new DemoFramePixels.Plane(plane.getBuffer(), plane.getRowStride(), plane.getPixelStride());
    }

    @Override public void close() {
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && frames > 0)
            android.util.Log.i("DemoExport", "Timing: frames=" + frames + ", target=" + W + "x" + H
                    + ", convert_ms=" + convertNanos / 1_000_000 + ", codec_input_wait_ms=" + inputWaitNanos / 1_000_000);
        if (org.libsdl.app.BuildConfig.DIAGNOSTICS && mux != null)
            android.util.Log.i("DemoExport", "Closing unfinished mux: inputs=" + frames + ", video samples=" + videoSamples);
        try {
            if (video.codec != null) video.codec.release();
        } catch (RuntimeException ignored) {}
        try {
            if (audio.codec != null) audio.codec.release();
        } catch (RuntimeException ignored) {}
        try {
            if (mux != null) mux.release();
        } catch (RuntimeException ignored) {}
        if (temp.exists()) temp.delete();
        try {
            if (lock != null) lock.release();
        } catch (IOException ignored) {}
        try {
            if (lockFile != null) lockFile.close();
        } catch (IOException ignored) {}
    }
}

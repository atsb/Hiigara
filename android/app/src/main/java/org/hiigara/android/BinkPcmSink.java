package org.hiigara.android;

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import java.io.Closeable;
import java.io.IOException;

/** A/V audio clock and 16-bit PCM sink for a future native/Java Bink decoder.
 * The compressed Bink audio payload cannot be passed directly to AudioTrack.
 */
final class BinkPcmSink implements Closeable {
    private final AudioTrack device;
    private final int sampleRate;
    private boolean playing;

    BinkPcmSink(int sampleRate, int channels) throws IOException {
        if (sampleRate < 8000 || sampleRate > 192000 || (channels != 1 && channels != 2))
            throw new IOException("Unsupported Bink PCM output format");
        this.sampleRate = sampleRate;
        int channelMask = channels == 1 ? AudioFormat.CHANNEL_OUT_MONO
                : AudioFormat.CHANNEL_OUT_STEREO;
        int minBuffer = AudioTrack.getMinBufferSize(sampleRate, channelMask,
                AudioFormat.ENCODING_PCM_16BIT);
        if (minBuffer <= 0) throw new IOException("Android does not support this PCM format");
        int desired = sampleRate * channels * 2 / 4;
        device = new AudioTrack.Builder()
                .setAudioAttributes(new AudioAttributes.Builder()
                        .setUsage(AudioAttributes.USAGE_MEDIA)
                        .setContentType(AudioAttributes.CONTENT_TYPE_MOVIE).build())
                .setAudioFormat(new AudioFormat.Builder()
                        .setSampleRate(sampleRate)
                        .setChannelMask(channelMask)
                        .setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
                .setTransferMode(AudioTrack.MODE_STREAM)
                .setBufferSizeInBytes(Math.max(minBuffer, desired))
                .build();
        if (device.getState() != AudioTrack.STATE_INITIALIZED) {
            device.release();
            throw new IOException("AudioTrack initialization failed");
        }
    }

    /** Blocking write from movie-decoder thread; output is signed PCM16LE. */
    void write(byte[] pcm) throws IOException {
        if (pcm == null || pcm.length == 0) return;
        if (!playing) { device.play(); playing = true; }
        int offset = 0;
        while (offset < pcm.length) {
            int n = device.write(pcm, offset, pcm.length - offset,
                    AudioTrack.WRITE_BLOCKING);
            if (n <= 0) throw new IOException("Android AudioTrack write failed: " + n);
            offset += n;
        }
    }

    /** The hardware playback head is the master clock, not number of samples queued. */
    long positionUs() {
        return (((long) device.getPlaybackHeadPosition()) & 0xffffffffL)
                * 1_000_000L / sampleRate;
    }

    @Override public void close() {
        try { if (playing) { device.pause(); device.flush(); } }
        finally { device.release(); }
    }
}

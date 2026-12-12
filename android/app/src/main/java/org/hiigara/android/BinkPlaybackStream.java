package org.hiigara.android;

import java.io.Closeable;
import java.io.File;
import java.io.IOException;

/**
 * Java-side Bink presentation pipeline. Validates decoded outputs and keeps
 * compressed demuxing independent from the codec, renderer and PCM device.
 *
 * This is NOT a codec and is not a playable movie on its own. An actual Bink1
 * implementation must supply the BinkCodec argument before Android can use it.
 */
final class BinkPlaybackStream implements Closeable {
    static final class Sample {
        final int frameNumber;
        final long presentationUs;
        final int width;
        final int height;
        final int[] argb;
        final byte[] pcm16le;
        final int sampleRate;
        final int channels;

        Sample(int frameNumber, long presentationUs, int width, int height,
               int[] argb, byte[] pcm16le, int sampleRate, int channels) {
            this.frameNumber = frameNumber;
            this.presentationUs = presentationUs;
            this.width = width;
            this.height = height;
            this.argb = argb;
            this.pcm16le = pcm16le;
            this.sampleRate = sampleRate;
            this.channels = channels;
        }
    }

    final BinkContainer container;
    private final BinkCodec codec;
    private final int audioTrack;
    private int nextFrame;

    BinkPlaybackStream(File file, BinkCodec codec, int audioTrack) throws IOException {
        if (codec == null) throw new IllegalArgumentException("Real Bink decoder required");
        this.codec = codec;
        container = new BinkContainer(file);
        if (audioTrack < -1 || audioTrack >= container.audioTracks.size()) {
            container.close();
            throw new IllegalArgumentException("Invalid Bink audio track");
        }
        this.audioTrack = audioTrack;
    }

    int selectedAudioTrack() { return audioTrack; }

    Sample next() throws IOException {
        if (nextFrame >= container.frameCount) return null;
        BinkContainer.Packet packet = container.readPacket(nextFrame);
        int[] pixels = codec.decodeVideo(packet.compressedVideo,
                packet.frame.number, packet.frame.keyFrame);
        if (pixels == null || pixels.length != container.width * container.height)
            throw new IOException("Bink video decoder returned incorrect pixel dimensions");

        byte[] pcm = null;
        int rate = 0, channels = 0;
        if (audioTrack >= 0) {
            BinkContainer.AudioTrack track = container.audioTracks.get(audioTrack);
            rate = track.sampleRate;
            channels = track.channels;
            byte[] compressed = packet.compressedAudio.get(audioTrack);
            if (compressed.length > 0) {
                pcm = codec.decodeAudio(compressed, audioTrack);
                if (pcm == null || pcm.length > BinkContainer.MAX_FRAME_BYTES
                        || (pcm.length % (channels * 2)) != 0)
                    throw new IOException("Bink audio decoder returned invalid PCM16 data");
            }
        }
        nextFrame++;
        return new Sample(packet.frame.number, packet.frame.presentationTimeUs,
                container.width, container.height, pixels, pcm, rate, channels);
    }

    @Override public void close() throws IOException {
        IOException problem = null;
        try { codec.close(); } catch (IOException exception) { problem = exception; }
        try { container.close(); } catch (IOException exception) {
            if (problem == null) problem = exception;
            else problem.addSuppressed(exception);
        }
        if (problem != null) throw problem;
    }
}

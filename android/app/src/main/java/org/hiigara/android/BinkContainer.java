package org.hiigara.android;

import java.io.Closeable;
import java.io.EOFException;
import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/**
 * Strict, dependency-free reader for RAD Bink 1 (.bik) *containers*.
 *
 * This deliberately does NOT claim to decode the Bink 1 video and DCT/RDFT
 * audio bitstreams. An Android MediaCodec cannot decode these bitstreams.
 *
 * All file offsets are treated as unsigned 32-bit values, and reads are
 * validated against the physical file size before allocating buffers.
 */
final class BinkContainer implements Closeable {
    static final int MAX_AUDIO_TRACKS = 256;
    static final int MAX_FRAME_COUNT = 2_000_000;
    static final int MAX_FRAME_BYTES = 128 * 1024 * 1024;

    static final class AudioTrack {
        final int sampleRate;
        final int channels;
        final boolean dct;
        final long trackId;
        final int flags;

        private AudioTrack(int sampleRate, int channels, int flags, long trackId) {
            this.sampleRate = sampleRate;
            this.channels = channels;
            this.flags = flags;
            this.dct = (flags & 0x1000) != 0;
            this.trackId = trackId;
        }
    }

    static final class Frame {
        final int number;
        final long offset;
        final int size;
        final boolean keyFrame;
        final long presentationTimeUs;

        private Frame(int number, long offset, int size, boolean keyFrame,
                      long presentationTimeUs) {
            this.number = number;
            this.offset = offset;
            this.size = size;
            this.keyFrame = keyFrame;
            this.presentationTimeUs = presentationTimeUs;
        }
    }

    final String revision;
    final int width;
    final int height;
    final int frameCount;
    final long frameRateNumerator;
    final long frameRateDenominator;
    final long durationUs;
    final long flags;
    final List<AudioTrack> audioTracks;
    final List<Frame> frames;
    private final RandomAccessFile file;

    static boolean hasBinkExtension(File path) {
        return path != null && path.getName().toLowerCase(java.util.Locale.ROOT).endsWith(".bik");
    }

    BinkContainer(File path) throws IOException {
        file = new RandomAccessFile(path, "r");
        boolean success = false;
        try {
            long fileLength = file.length();
            if (fileLength < 48) throw new IOException("Bink header is truncated");
            byte[] magic = new byte[4];
            file.readFully(magic);
            if (magic[0] == 'K' && magic[1] == 'B' && magic[2] == '2')
                throw new IOException("Bink 2 (KB2) is not a Bink 1 movie");
            if (magic[0] != 'B' || magic[1] != 'I' || magic[2] != 'K')
                throw new IOException("Not a Bink video file");
            char v = (char) (magic[3] & 0xff);
            if ("bdfghik".indexOf(v) < 0)
                throw new IOException("Unsupported Bink 1 revision: " + v);
            revision = "BIK" + v;
            long declaredFileLength = u32(file) + 8L;
            if (declaredFileLength > fileLength)
                throw new IOException("Bink file is shorter than its declared size");
            long count = u32(file);
            long biggest = u32(file);
            u32(file); // duplicate frame count / internal field
            long w = u32(file);
            long h = u32(file);
            long rateNum = u32(file);
            long rateDen = u32(file);
            flags = u32(file);
            long audioCount = u32(file);
            if (w < 1 || w > 32767 || h < 1 || h > 32767 ||
                    (w * h) > 16_777_216L)
                throw new IOException("Invalid Bink dimensions: " + w + "x" + h);
            if (count < 1 || count > MAX_FRAME_COUNT)
                throw new IOException("Invalid Bink frame count: " + count);
            if (rateNum == 0 || rateDen == 0 || rateNum > 1_000_000L || rateDen > 1_000_000L)
                throw new IOException("Invalid Bink frame rate");
            if (audioCount > MAX_AUDIO_TRACKS)
                throw new IOException("Too many Bink audio tracks");
            // BIKk adds a 32-bit field after the common header.
            if (v == 'k') u32(file);
            if (biggest == 0 || biggest > MAX_FRAME_BYTES)
                throw new IOException("Invalid Bink maximum frame size");
            width = (int) w;
            height = (int) h;
            frameCount = (int) count;
            frameRateNumerator = rateNum;
            frameRateDenominator = rateDen;
            durationUs = (count * rateDen * 1_000_000L) / rateNum;

            int tracks = (int) audioCount;
            // First table is the maximum decoded bytes per audio track.
            for (int i = 0; i < tracks; i++) {
                u16(file); // maximum decoded audio bytes (low 16 bits)
                u16(file); // maximum decoded audio bytes (high 16 bits)
            }
            int[] rates = new int[tracks];
            int[] codecFlags = new int[tracks];
            for (int i = 0; i < tracks; i++) {
                rates[i] = u16(file);
                codecFlags[i] = u16(file);
            }
            List<AudioTrack> parsedTracks = new ArrayList<>(tracks);
            for (int i = 0; i < tracks; i++) {
                long id = u32(file);
                int channels = (codecFlags[i] & 0x2000) != 0 ? 2 : 1;
                // The channels field is supplementary; codec flags are authoritative.
                if (rates[i] == 0) throw new IOException("Invalid audio sample rate");
                parsedTracks.add(new AudioTrack(rates[i], channels, codecFlags[i], id));
            }
            audioTracks = Collections.unmodifiableList(parsedTracks);

            // Bink 1 stores one offset per frame, not a trailing end offset.
            // The last frame ends at the declared file size.
            long indexEnd = file.getFilePointer() + count * 4L;
            if (indexEnd > fileLength) throw new EOFException("Truncated Bink frame index");
            long[] indexed = new long[(int) count];
            for (int i = 0; i < indexed.length; i++) indexed[i] = u32(file);
            List<Frame> parsedFrames = new ArrayList<>((int) count);
            long previous = -1;
            for (int i = 0; i < count; i++) {
                long offset = indexed[i] & ~1L;
                if (offset < indexEnd || offset >= declaredFileLength || offset < previous)
                    throw new IOException("Invalid Bink frame offset at index " + i);
                previous = offset;
                long end = (i + 1 == count)
                        ? declaredFileLength : (indexed[i + 1] & ~1L);
                long length = end - offset;
                if (length < 1 || length > MAX_FRAME_BYTES || length > biggest)
                    throw new IOException("Invalid Bink frame length at index " + i);
                long timestamp = (i * rateDen * 1_000_000L) / rateNum;
                parsedFrames.add(new Frame(i, offset, (int) length,
                        (indexed[i] & 1L) != 0L, timestamp));
            }
            frames = Collections.unmodifiableList(parsedFrames);
            success = true;
        } finally {
            if (!success) file.close();
        }
    }

    /** Reads compressed Bink data; the returned bytes are NOT decoded pixels. */
    synchronized byte[] readFrame(int index) throws IOException {
        if (index < 0 || index >= frames.size()) throw new IndexOutOfBoundsException();
        Frame frame = frames.get(index);
        byte[] bytes = new byte[frame.size];
        file.seek(frame.offset);
        file.readFully(bytes);
        return bytes;
    }

    static final class Packet {
        final Frame frame;
        /** Per-track compressed Bink audio packets (including decoded-byte-count prefix). */
        final List<byte[]> compressedAudio;
        /** Compressed Bink video packet; NOT raw pixels or a MediaCodec packet. */
        final byte[] compressedVideo;

        Packet(Frame frame, List<byte[]> compressedAudio, byte[] compressedVideo) {
            this.frame = frame;
            this.compressedAudio = Collections.unmodifiableList(compressedAudio);
            this.compressedVideo = compressedVideo;
        }
    }

    /** Split a frame into compressed video and optional DCT/RDFT audio packets. */
    synchronized Packet readPacket(int index) throws IOException {
        byte[] compressed = readFrame(index);
        int cursor = 0;
        List<byte[]> audio = new ArrayList<>(audioTracks.size());
        for (int track = 0; track < audioTracks.size(); track++) {
            if (compressed.length - cursor < 4)
                throw new IOException("Truncated Bink audio packet header: track " + track);
            long length = ((long) compressed[cursor] & 255L)
                    | (((long) compressed[cursor + 1] & 255L) << 8)
                    | (((long) compressed[cursor + 2] & 255L) << 16)
                    | (((long) compressed[cursor + 3] & 255L) << 24);
            cursor += 4;
            if (length > compressed.length - cursor)
                throw new IOException("Bink audio track exceeds frame packet");
            if (length > 0 && length < 4)
                throw new IOException("Bink audio track has no decoded-length header");
            byte[] payload = new byte[(int) length];
            System.arraycopy(compressed, cursor, payload, 0, (int) length);
            audio.add(payload);
            cursor += (int) length;
        }
        if (cursor == compressed.length)
            throw new IOException("Bink video payload is missing");
        byte[] video = new byte[compressed.length - cursor];
        System.arraycopy(compressed, cursor, video, 0, video.length);
        return new Packet(frames.get(index), audio, video);
    }

    static int u16(RandomAccessFile reader) throws IOException {
        return reader.readUnsignedByte() | (reader.readUnsignedByte() << 8);
    }

    static long u32(RandomAccessFile reader) throws IOException {
        return ((long) u16(reader) | ((long) u16(reader) << 16)) & 0xffffffffL;
    }

    @Override public void close() throws IOException { file.close(); }
}

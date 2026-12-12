package org.hiigara.android;

import java.io.IOException;

/**
 * Codec boundary for a future *actual* Bink 1 implementation.
 *
 * The existing BinkContainer extracts compressed Bink packets. Those packets
 * cannot be used with Android MediaCodec. Implementations of this interface
 * must perform Bink's Huffman/VLC, DCT/MC video decoding and its DCT/RDFT
 * audio decoding. This source drop intentionally does not ship a fake decoder.
 * The interface is independent of Android for deterministic desktop tests.
 */
interface BinkCodec extends AutoCloseable {
    /** Fully decoded ARGB pixels, width*height entries. Decoder retains reference
     * planes internally across frames; do not reset it at non-key frames. */
    int[] decodeVideo(byte[] packet, int frameNumber, boolean keyframe) throws IOException;

    /** Little-endian signed 16-bit interleaved PCM samples, WITHOUT the Bink
     * packet's four-byte uncompressed-length prefix. */
    byte[] decodeAudio(byte[] packet, int trackNumber) throws IOException;

    @Override void close() throws IOException;
}

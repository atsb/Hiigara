package org.hiigara.android;

import android.os.SystemClock;
import java.io.IOException;
import java.util.function.BooleanSupplier;
import java.util.function.LongConsumer;

/**
 * Android transport for decoded Bink video + PCM. This code is NOT wired into
 * GameActivity until an independently validated BinkCodec implementation is
 * present. Invoking it with a fake decoder must never be treated as .bik support.
 *
 * Runs on the SDL game thread, not on the Android UI thread. Video delivery
 * goes through View.post; music/script clock callbacks run on this thread.
 */
final class BinkAndroidPlayback {
    static boolean play(BinkPlaybackStream frames, BinkFrameView video,
                        BooleanSupplier cancelled, LongConsumer onTimeUs)
            throws IOException, InterruptedException {
        final int audioTrack = frames.selectedAudioTrack();
        BinkPcmSink sound = null;
        long startNs = SystemClock.elapsedRealtimeNanos();
        boolean everWroteAudio = false;
        long audioOffsetUs = 0L;
        try {
            if (audioTrack >= 0) {
                var track = frames.container.audioTracks.get(audioTrack);
                sound = new BinkPcmSink(track.sampleRate, track.channels);
            }
            BinkPlaybackStream.Sample sample;
            while (!cancelled.getAsBoolean() && (sample = frames.next()) != null) {
                if (sound != null && sample.pcm16le != null && sample.pcm16le.length > 0) {
                    if (!everWroteAudio) audioOffsetUs = sample.presentationUs;
                    sound.write(sample.pcm16le);
                    everWroteAudio = true;
                }
                long elapsedUs;
                do {
                    elapsedUs = everWroteAudio ? audioOffsetUs + sound.positionUs()
                            : (SystemClock.elapsedRealtimeNanos() - startNs) / 1000L;
                    onTimeUs.accept(elapsedUs);
                    if (cancelled.getAsBoolean()) return false;
                    if (elapsedUs < sample.presentationUs)
                        Thread.sleep(Math.min(15L, Math.max(1L,
                                (sample.presentationUs - elapsedUs) / 1000L)));
                } while (elapsedUs < sample.presentationUs);
                video.submitFrame(sample);
            }
            if (!cancelled.getAsBoolean())
                onTimeUs.accept(frames.container.durationUs);
            return !cancelled.getAsBoolean();
        } finally {
            if (sound != null) sound.close();
        }
    }

    private BinkAndroidPlayback() {}
}

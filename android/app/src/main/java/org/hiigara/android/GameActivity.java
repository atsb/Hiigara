package org.hiigara.android;

import android.graphics.Color;
import android.os.Looper;
import android.os.Handler;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.VideoView;
import android.widget.TextView;
import android.view.Gravity;
import android.graphics.Typeface;
import android.util.TypedValue;
import java.util.concurrent.TimeUnit;
import org.libsdl.app.SDLActivity;
import java.io.File;
import java.util.concurrent.CountDownLatch;

public final class GameActivity extends SDLActivity {
    static final String EXTRA_GAME_DATA = "org.hiigara.android.GAME_DATA";
    private static native void nativeReleaseRightButton();
    /** Called ONLY by the native game thread, not by Android's UI thread. */
    private static native String nativeAnimaticTick(long presentationTimeUs);
    /** FFmpeg Bink 1 demux/video/audio decode, implemented in src/SDL/avi.c. */
    private native boolean nativePlayBink(String absolutePath);
    private int lastMouseButtons;
    private volatile MovieSession movie;

    @Override
    protected String[] getLibraries() {
        return new String[]{"SDL3", "hiigara"};
    }

    @Override
    protected String[] getArguments() {
        return new String[]{getIntent().getStringExtra(EXTRA_GAME_DATA)};
    }

    @Override
    protected void onDestroy() {
        finishMovie();
        super.onDestroy();
        // This engine's globals assume a fresh process for each run.
        if (isFinishing()) android.os.Process.killProcess(android.os.Process.myPid());
    }

    @Override
    protected void onPause() {
        finishMovie(); // A paused Activity must not leave the movie latch blocked.
        super.onPause();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (!hasFocus) {
            lastMouseButtons = 0;
            releaseRightButton();
        }
    }

    /* Certain Android mouse drivers swallow ACTION_BUTTON_RELEASE while SDL
       has pointer capture. Forward an independent release into SDL's queue;
       the game thread handles it normally. Repeated button-up is harmless. */
    private void checkMouseRelease(MotionEvent event) {
        if (!isMouse(event)) return;
        int action = event.getActionMasked();
        int buttons = event.getButtonState();
        boolean released = action == MotionEvent.ACTION_BUTTON_RELEASE
                && (event.getActionButton() & MotionEvent.BUTTON_SECONDARY) != 0;
        boolean lost = (lastMouseButtons & MotionEvent.BUTTON_SECONDARY) != 0
                && (buttons & MotionEvent.BUTTON_SECONDARY) == 0;
        if (released || lost || action == MotionEvent.ACTION_CANCEL) releaseRightButton();
        lastMouseButtons = buttons;
    }

    private static void releaseRightButton() {
        try { nativeReleaseRightButton(); }
        catch (UnsatisfiedLinkError ignored) { /* SDL has not loaded yet */ }
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent event) {
        boolean mouse = isMouse(event);
        boolean result = !mouse || super.dispatchTouchEvent(event);
        if (mouse) checkMouseRelease(event);
        return result;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent event) {
        boolean mouse = isMouse(event);
        boolean result = !mouse || super.dispatchGenericMotionEvent(event);
        if (mouse) checkMouseRelease(event);
        return result;
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent event) {
        MovieSession playing = movie;
        if (playing != null && event.getAction() == KeyEvent.ACTION_DOWN) {
            int code = event.getKeyCode();
            if (code == KeyEvent.KEYCODE_ESCAPE || code == KeyEvent.KEYCODE_BACK
                    || code == KeyEvent.KEYCODE_SPACE) {
                playing.userSkipped = true;
                finishMovie();
                return true;
            }
        }
        if (event.isFromSource(InputDevice.SOURCE_GAMEPAD)
                || event.isFromSource(InputDevice.SOURCE_JOYSTICK)) return true;
        return super.dispatchKeyEvent(event);
    }

    private static boolean isMouse(MotionEvent event) {
        return event.isFromSource(InputDevice.SOURCE_MOUSE)
                || event.isFromSource(InputDevice.SOURCE_MOUSE_RELATIVE)
                || event.isFromSource(InputDevice.SOURCE_TOUCHPAD);
    }

    private static final class MovieSession {
        final CountDownLatch done = new CountDownLatch(1);
        volatile boolean started;
        volatile boolean finished;
        volatile boolean userSkipped;
        volatile long presentationUs;
        volatile long finalPresentationUs;
        volatile boolean failed;
        volatile String lastSubtitle = "";
        FrameLayout overlay;
        VideoView player;
        TextView subtitles;
        Handler clockHandler;
        BinkFrameView frameView;
        BinkPcmSink pcm;
        volatile boolean hasPcm;
        long binkStartNs;
        long binkAudioLastProgressNs;
        long binkAudioPreviousUs;
        long binkMaxClockUs;
    }

    /** Called synchronously from SDL's native game thread. Android MediaPlayer
        drives the presentation clock; the waiting native game thread dispatches
        script events and subtitle updates without crossing engine thread ownership.
        Bink 1 video/audio payloads still require a dedicated decoder. */
    @SuppressWarnings("unused")
    public boolean playMovieFromNative(String requestedPath) {
        if (Looper.myLooper() == Looper.getMainLooper()) return false;
        File source = GameData.findMovie(this, requestedPath);
        if (source == null || movie != null || isFinishing()) return false;
        if (BinkContainer.hasBinkExtension(source)) {
            return playBinkMovieFromNative(source);
        }
        MovieSession session = new MovieSession();
        movie = session;
        runOnUiThread(() -> {
            if (session.finished || isFinishing()) {
                stopMovieOnUiThread(session);
                return;
            }
            try {
                FrameLayout root = findViewById(android.R.id.content);
                if (root == null) throw new IllegalStateException("Missing activity content");
                FrameLayout layer = new FrameLayout(this);
                layer.setBackgroundColor(Color.BLACK);
                VideoView player = new VideoView(this);
                /* Keep the video surface below normal Android overlay views,
                   allowing Java subtitle text to be composited over it. */
                player.setZOrderMediaOverlay(false);
                session.overlay = layer;
                session.player = player;
                layer.addView(player, new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
                TextView subtitleView = new TextView(this);
                subtitleView.setTextColor(Color.WHITE);
                subtitleView.setShadowLayer(3f, 1f, 2f, Color.BLACK);
                subtitleView.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
                subtitleView.setGravity(Gravity.CENTER);
                subtitleView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
                int padding = Math.round(getResources().getDisplayMetrics().density * 20);
                subtitleView.setPadding(padding, padding / 2, padding, padding / 2);
                session.subtitles = subtitleView;
                FrameLayout.LayoutParams subtitlePosition = new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT,
                        Gravity.BOTTOM);
                subtitlePosition.bottomMargin = padding;
                layer.addView(subtitleView, subtitlePosition);
                root.addView(layer, new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
                player.setOnPreparedListener(media -> {
                    if (!session.finished) {
                        session.started = true;
                        media.setLooping(false);
                        player.start();
                        session.clockHandler = new Handler(Looper.getMainLooper());
                        samplePresentationClock(session);
                    }
                });
                player.setOnCompletionListener(media -> {
                    int duration = Math.max(0, player.getDuration());
                    session.finalPresentationUs = duration * 1000L;
                    stopMovieOnUiThread(session);
                });
                player.setOnErrorListener((media, what, extra) -> {
                    android.util.Log.e("Hiigara", "FMV error: " + what + "/" + extra);
                    session.failed = true;
                    stopMovieOnUiThread(session);
                    return true;
                });
                player.setVideoPath(source.getAbsolutePath());
                player.requestFocus();
            } catch (Exception problem) {
                android.util.Log.e("Hiigara", "Cannot start FMV", problem);
                session.failed = true;
                stopMovieOnUiThread(session);
            }
        });
        try {
            // The native game thread owns NIS script dispatch, speech and
            // subtitles. Never call those routines on Android's UI thread.
            long previousUs = -1L;
            long prepareDeadlineNs = SystemClock.elapsedRealtimeNanos()
                    + TimeUnit.SECONDS.toNanos(25);
            while (!session.done.await(30, TimeUnit.MILLISECONDS)) {
                if (!session.started && SystemClock.elapsedRealtimeNanos() > prepareDeadlineNs) {
                    session.failed = true;
                    android.util.Log.e("Hiigara", "Timed out preparing imported movie");
                    finishMovie();
                }
                if (session.started && session.presentationUs != previousUs) {
                    previousUs = session.presentationUs;
                    tickNativeAnimatic(session, previousUs);
                }
            }
            if (session.started && !session.failed) {
                long finalUs = Math.max(session.presentationUs, session.finalPresentationUs);
                if (finalUs != previousUs) tickNativeAnimatic(session, finalUs);
            }
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
            finishMovie();
            return false;
        }
        return session.started && !session.failed;
    }

    /** Play original .bik files, WITHOUT MediaPlayer or converted MP4 assets.
     * The JNI decoder executes on the SDL/game thread; Android UI only draws
     * the converted pixels. Script events remain on the game thread. */
    private boolean playBinkMovieFromNative(File source) {
        if (movie != null || isFinishing()) return false;
        MovieSession session = new MovieSession();
        movie = session;
        CountDownLatch prepared = new CountDownLatch(1);
        runOnUiThread(() -> {
            try {
                if (session.finished || isFinishing()) return;
                FrameLayout root = findViewById(android.R.id.content);
                if (root == null) throw new IllegalStateException("Missing activity content");
                FrameLayout layer = new FrameLayout(this);
                layer.setBackgroundColor(Color.BLACK);
                session.overlay = layer;
                BinkFrameView picture = new BinkFrameView(this);
                session.frameView = picture;
                layer.addView(picture, new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.MATCH_PARENT));
                TextView caption = new TextView(this);
                caption.setTextColor(Color.WHITE);
                caption.setShadowLayer(3f, 1f, 2f, Color.BLACK);
                caption.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
                caption.setGravity(Gravity.CENTER);
                caption.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
                int padding = Math.round(getResources().getDisplayMetrics().density * 20);
                caption.setPadding(padding, padding / 2, padding, padding / 2);
                session.subtitles = caption;
                FrameLayout.LayoutParams captionPosition = new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM);
                captionPosition.bottomMargin = padding;
                layer.addView(caption, captionPosition);
                root.addView(layer, new FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT,
                        ViewGroup.LayoutParams.MATCH_PARENT));
                session.binkStartNs = SystemClock.elapsedRealtimeNanos();
                session.binkAudioLastProgressNs = session.binkStartNs;
                session.started = true;
            } catch (RuntimeException problem) {
                android.util.Log.e("Hiigara", "Cannot create Bink video overlay", problem);
                session.failed = true;
            } finally {
                prepared.countDown();
            }
        });
        boolean success = false;
        try {
            if (!prepared.await(10, TimeUnit.SECONDS) || !session.started || session.failed)
                return false;
            success = nativePlayBink(source.getAbsolutePath());
            // Deliberately skipping a movie counts as normal playback
            // completion for Homeworld's campaign/intro sequencing.
            return (success || session.userSkipped) && !session.failed;
        } catch (UnsatisfiedLinkError | RuntimeException problem) {
            android.util.Log.e("Hiigara", "Native Bink decoder failed", problem);
            session.failed = true;
            return false;
        } catch (InterruptedException interrupted) {
            Thread.currentThread().interrupt();
            return false;
        } finally {
            // PCM is owned by the SDL game thread, never the UI thread.
            if (session.pcm != null) {
                try { session.pcm.close(); }
                catch (RuntimeException error) {
                    android.util.Log.w("Hiigara", "Could not release Bink PCM output", error);
                }
                session.pcm = null;
            }
            runOnUiThread(() -> stopMovieOnUiThread(session));
            try { session.done.await(5, TimeUnit.SECONDS); }
            catch (InterruptedException interrupted) { Thread.currentThread().interrupt(); }
        }
    }

    @SuppressWarnings("unused")
    private boolean binkBegin() {
        MovieSession session = movie;
        if (session == null || session.finished || !session.started) return false;
        // Demuxer probing and codec creation can take noticeable time.
        // The presentation clock must start AFTER that preparation, not when
        // the Java overlay was first attached.
        session.binkStartNs = SystemClock.elapsedRealtimeNanos();
        session.binkAudioLastProgressNs = session.binkStartNs;
        session.binkAudioPreviousUs = 0;
        session.binkMaxClockUs = 0;
        return true;
    }

    /** Native FFmpeg callbacks, all invoked on SDL's game thread. */
    @SuppressWarnings("unused")
    private boolean binkAudioInit(int sampleRate, int channels) {
        MovieSession session = movie;
        if (session == null || !session.started || session.finished) return false;
        if (session.pcm != null) return true;
        try {
            session.pcm = new BinkPcmSink(sampleRate, channels);
            return true;
        } catch (java.io.IOException problem) {
            android.util.Log.e("Hiigara", "Bink AudioTrack initialization failed", problem);
            session.failed = true;
            return false;
        }
    }

    @SuppressWarnings("unused")
    private boolean binkAudioWrite(byte[] pcm16le) {
        MovieSession session = movie;
        if (session == null || session.finished || session.pcm == null) return false;
        try {
            session.pcm.write(pcm16le);
            session.hasPcm = true;
            return !session.finished;
        } catch (java.io.IOException problem) {
            android.util.Log.e("Hiigara", "Bink PCM output failed", problem);
            session.failed = true;
            return false;
        }
    }

    /** Prefer the hardware audio playback head as the presentation clock.
     * If the track underflows near EOF, fall back to elapsed wall time. */
    private long binkPresentationClockUs(MovieSession session) {
        long now = SystemClock.elapsedRealtimeNanos();
        long wallUs = Math.max(0, (now - session.binkStartNs) / 1000L);
        if (!session.hasPcm || session.pcm == null) {
            session.binkMaxClockUs = Math.max(session.binkMaxClockUs, wallUs);
            return session.binkMaxClockUs;
        }
        long audioUs = session.pcm.positionUs();
        if (audioUs > session.binkAudioPreviousUs) {
            session.binkAudioPreviousUs = audioUs;
            session.binkAudioLastProgressNs = now;
        }
        long clockUs = now - session.binkAudioLastProgressNs >
                TimeUnit.MILLISECONDS.toNanos(750) ? Math.max(audioUs, wallUs) : audioUs;
        // When the first audio packet arrives after a video frame, do not
        // rewind the script clock to zero while AudioTrack is starting.
        session.binkMaxClockUs = Math.max(session.binkMaxClockUs, clockUs);
        return session.binkMaxClockUs;
    }

    /** Wait for the A/V clock, checking Back/Escape and script state while
     * paused on each frame. UI updates are asynchronous and coalesced. */
    private boolean binkWaitUntil(MovieSession session, long targetUs) {
        long lastTickUs = -1;
        while (!session.finished && !session.failed) {
            long clockUs = binkPresentationClockUs(session);
            if (clockUs >= targetUs) return true;
            if (clockUs != lastTickUs) {
                lastTickUs = clockUs;
                tickNativeAnimatic(session, clockUs);
            }
            try {
                Thread.sleep(Math.min(15L, Math.max(1L, (targetUs - clockUs) / 1000L)));
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return false;
            }
        }
        return false;
    }

    @SuppressWarnings("unused")
    private boolean binkVideoFrame(int[] argb, int width, int height, long presentationUs) {
        MovieSession session = movie;
        if (session == null || session.finished || session.frameView == null) return false;
        if (!binkWaitUntil(session, Math.max(0, presentationUs))) return false;
        session.presentationUs = presentationUs;
        tickNativeAnimatic(session, presentationUs);
        if (session.failed || session.finished) return false;
        session.frameView.submitFrame(new BinkPlaybackStream.Sample(0,
                presentationUs, width, height, argb, null, 0, 0));
        return true;
    }

    @SuppressWarnings("unused")
    private boolean binkFinished(long durationUs) {
        MovieSession session = movie;
        if (session == null || session.finished || session.failed) return false;
        // Allow already-queued PCM to finish, but never wait indefinitely
        // on a malformed Bink duration or a stalled AudioTrack.
        long end = Math.max(0, durationUs);
        long deadline = SystemClock.elapsedRealtimeNanos() + TimeUnit.SECONDS.toNanos(4);
        while (session.hasPcm && !session.finished &&
                binkPresentationClockUs(session) < end &&
                SystemClock.elapsedRealtimeNanos() < deadline) {
            try { Thread.sleep(15); }
            catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return false;
            }
        }
        tickNativeAnimatic(session, Math.max(session.presentationUs, end));
        return !session.finished && !session.failed;
    }

    private void tickNativeAnimatic(MovieSession session, long presentationUs) {
        try {
            String current = nativeAnimaticTick(presentationUs);
            if (current != null && !current.equals(session.lastSubtitle)) {
                session.lastSubtitle = current;
                runOnUiThread(() -> {
                    if (!session.finished && session.subtitles != null)
                        session.subtitles.setText(current);
                });
            }
        } catch (UnsatisfiedLinkError error) {
            android.util.Log.e("Hiigara", "Missing native animatic synchronization", error);
            session.failed = true;
            finishMovie();
        }
    }

    /** Run on UI thread: MediaPlayer's actual presentation position, not wall
        clock time, is the authoritative script/subtitle clock. */
    private void samplePresentationClock(MovieSession session) {
        if (session.finished || session.player == null || !session.started) return;
        int position = session.player.getCurrentPosition();
        session.presentationUs = Math.max(0, position) * 1000L;
        if (session.clockHandler != null)
            session.clockHandler.postDelayed(() -> samplePresentationClock(session), 25L);
    }

    private void finishMovie() {
        MovieSession session = movie;
        if (session != null) runOnUiThread(() -> stopMovieOnUiThread(session));
    }

    private void stopMovieOnUiThread(MovieSession session) {
        if (session.finished) return;
        session.finished = true;
        if (session.clockHandler != null) session.clockHandler.removeCallbacksAndMessages(null);
        if (session.player != null) session.player.stopPlayback();
        if (session.overlay != null && session.overlay.getParent() instanceof ViewGroup) {
            ((ViewGroup) session.overlay.getParent()).removeView(session.overlay);
        }
        if (movie == session) movie = null;
        session.done.countDown();
    }
}

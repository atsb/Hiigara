package org.hiigara.android;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.View;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;

/** Android presentation surface for ALREADY DECODED Bink ARGB frames.
 * No MediaCodec or FFmpeg usage. Decoder implementations must produce pixels.
 */
final class BinkFrameView extends View {
    private Bitmap bitmap;
    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final RectF destination = new RectF();
    private final AtomicReference<BinkPlaybackStream.Sample> pending = new AtomicReference<>();
    private final AtomicBoolean scheduled = new AtomicBoolean();

    BinkFrameView(Context context) { super(context); }

    /** Thread safe. Coalesces slow UI updates without interrupting decoder state. */
    void submitFrame(BinkPlaybackStream.Sample sample) {
        pending.set(sample);
        schedule();
    }

    private void schedule() {
        if (scheduled.compareAndSet(false, true)) post(this::applyPendingFrame);
    }

    private void applyPendingFrame() {
        BinkPlaybackStream.Sample sample = pending.getAndSet(null);
        if (sample != null) {
            if (bitmap == null || bitmap.getWidth() != sample.width
                    || bitmap.getHeight() != sample.height) {
                if (bitmap != null) bitmap.recycle();
                bitmap = Bitmap.createBitmap(sample.width, sample.height, Bitmap.Config.ARGB_8888);
            }
            bitmap.setPixels(sample.argb, 0, sample.width, 0, 0, sample.width, sample.height);
            invalidate();
        }
        scheduled.set(false);
        if (pending.get() != null) schedule();
    }

    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        canvas.drawColor(Color.BLACK);
        if (bitmap == null) return;
        float scale = Math.min((float)getWidth() / bitmap.getWidth(),
                (float)getHeight() / bitmap.getHeight());
        float width = bitmap.getWidth() * scale;
        float height = bitmap.getHeight() * scale;
        destination.set((getWidth() - width) / 2f, (getHeight() - height) / 2f,
                (getWidth() + width) / 2f, (getHeight() + height) / 2f);
        canvas.drawBitmap(bitmap, null, destination, paint);
    }
}

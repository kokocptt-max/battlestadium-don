package com.kokocptt.don;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.TextView;

/**
 * Android-native landscape shell and touch-input surface.
 * The input bridge is intentionally isolated from the desktop SDL host.
 */
public final class MainActivity extends Activity {
    static {
        System.loadLibrary("don_android");
    }

    private native void nativeStart();
    private native void nativeStop();
    private native void nativeSetInput(float x, float y, int buttons);
    private native String nativeStatus();
    private native String nativeProbeRunner();

    private TextView statusView;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        hideSystemUi();
        nativeStart();

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.rgb(13, 19, 29));

        TextView title = new TextView(this);
        title.setText("BATTLE STADIUM D.O.N");
        title.setTextColor(Color.WHITE);
        title.setTextSize(19);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        title.setGravity(Gravity.CENTER);
        FrameLayout.LayoutParams titleParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, dp(48), Gravity.TOP);
        root.addView(title, titleParams);

        statusView = new TextView(this);
        statusView.setText(nativeStatus() + "\\n" + nativeProbeRunner());
        statusView.setTextColor(Color.rgb(178, 204, 225));
        statusView.setTextSize(12);
        statusView.setGravity(Gravity.CENTER);
        FrameLayout.LayoutParams statusParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, dp(64), Gravity.TOP);
        statusParams.topMargin = dp(46);
        root.addView(statusView, statusParams);

        root.addView(new TouchControls());
        setContentView(root);
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private void hideSystemUi() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) hideSystemUi();
    }

    @Override
    protected void onPause() {
        nativeSetInput(0.0f, 0.0f, 0);
        nativeStop();
        super.onPause();
    }

    @Override
    protected void onResume() {
        super.onResume();
        nativeStart();
        hideSystemUi();
    }

    @Override
    protected void onDestroy() {
        nativeSetInput(0.0f, 0.0f, 0);
        nativeStop();
        super.onDestroy();
    }

    private final class TouchControls extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float axisX;
        private float axisY;
        private int buttons;

        TouchControls() {
            super(MainActivity.this);
            setLayerType(View.LAYER_TYPE_HARDWARE, null);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            float w = getWidth();
            float h = getHeight();
            float cx = w * 0.17f;
            float cy = h * 0.76f;
            float base = Math.min(w, h) * 0.105f;

            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0x553D536B);
            canvas.drawCircle(cx, cy, base * 1.45f, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dp(2));
            paint.setColor(0xCCB8D4EF);
            canvas.drawCircle(cx, cy, base * 1.45f, paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xBB7898B8);
            canvas.drawCircle(cx + axisX * base, cy + axisY * base, base * 0.62f, paint);

            drawButton(canvas, w * 0.86f, h * 0.72f, base * 0.62f, "A", 1);
            drawButton(canvas, w * 0.75f, h * 0.82f, base * 0.62f, "B", 2);
            drawButton(canvas, w * 0.75f, h * 0.62f, base * 0.62f, "X", 4);
            drawButton(canvas, w * 0.64f, h * 0.72f, base * 0.62f, "Y", 8);
        }

        private void drawButton(Canvas canvas, float x, float y, float radius, String label, int bit) {
            paint.setStyle(Paint.Style.FILL);
            paint.setColor((buttons & bit) != 0 ? 0xDDDF9C54 : 0x88647E99);
            canvas.drawCircle(x, y, radius, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dp(2));
            paint.setColor(0xDDE7EDF4);
            canvas.drawCircle(x, y, radius, paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(Color.WHITE);
            paint.setTextAlign(Paint.Align.CENTER);
            paint.setTypeface(Typeface.DEFAULT_BOLD);
            paint.setTextSize(radius * 0.8f);
            canvas.drawText(label, x, y + radius * 0.28f, paint);
        }

        @Override
        public boolean onTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_CANCEL || action == MotionEvent.ACTION_UP) {
                axisX = 0.0f;
                axisY = 0.0f;
                buttons = 0;
                nativeSetInput(axisX, axisY, buttons);
                invalidate();
                return true;
            }

            float w = Math.max(1.0f, getWidth());
            float h = Math.max(1.0f, getHeight());
            float base = Math.min(w, h) * 0.105f;
            float joyX = w * 0.17f;
            float joyY = h * 0.76f;
            float nextX = 0.0f;
            float nextY = 0.0f;
            int nextButtons = 0;

            for (int i = 0; i < event.getPointerCount(); i++) {
                // ACTION_POINTER_UP still includes the lifted pointer in this MotionEvent.
                // Ignore only that finger so other held controls remain active.
                if (action == MotionEvent.ACTION_POINTER_UP && i == event.getActionIndex()) {
                    continue;
                }
                float x = event.getX(i);
                float y = event.getY(i);
                if (x < w * 0.43f) {
                    float dx = (x - joyX) / (base * 1.45f);
                    float dy = (y - joyY) / (base * 1.45f);
                    float length = (float) Math.sqrt(dx * dx + dy * dy);
                    if (length > 1.0f) {
                        dx /= length;
                        dy /= length;
                    }
                    nextX = Math.max(-1.0f, Math.min(1.0f, dx));
                    nextY = Math.max(-1.0f, Math.min(1.0f, dy));
                } else {
                    if (inside(x, y, w * 0.86f, h * 0.72f, base * 0.8f)) nextButtons |= 1;
                    if (inside(x, y, w * 0.75f, h * 0.82f, base * 0.8f)) nextButtons |= 2;
                    if (inside(x, y, w * 0.75f, h * 0.62f, base * 0.8f)) nextButtons |= 4;
                    if (inside(x, y, w * 0.64f, h * 0.72f, base * 0.8f)) nextButtons |= 8;
                }
            }

            axisX = nextX;
            axisY = nextY;
            buttons = nextButtons;
            nativeSetInput(axisX, axisY, buttons);
            invalidate();
            return true;
        }

        private boolean inside(float x, float y, float cx, float cy, float radius) {
            float dx = x - cx;
            float dy = y - cy;
            return dx * dx + dy * dy <= radius * radius;
        }
    }
}

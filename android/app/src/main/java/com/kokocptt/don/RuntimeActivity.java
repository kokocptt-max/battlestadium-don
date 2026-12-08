package com.kokocptt.don;

import android.app.Activity;
import android.graphics.Color;
import android.os.Bundle;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Android surface owner for the future PCSX2 GS renderer. */
public final class RuntimeActivity extends Activity implements SurfaceHolder.Callback {
    static {
        System.loadLibrary("don_android");
    }

    private native void nativeRuntimeStart();
    private native void nativeRuntimeStop();
    private native void nativeRuntimeInput(float x, float y, int buttons);
    private native void nativeSetSurface(Surface surface, int width, int height);

    private TextView surfaceStatus;
    private SurfaceView renderSurface;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.rgb(8, 12, 18));

        renderSurface = new SurfaceView(this);
        renderSurface.getHolder().addCallback(this);
        root.addView(renderSurface, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));

        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER);
        panel.setPadding(dp(24), dp(18), dp(24), dp(18));
        panel.setBackgroundColor(0xCC0D131D);

        TextView title = new TextView(this);
        title.setText("BATTLE STADIUM D.O.N");
        title.setTextColor(Color.WHITE);
        title.setTextSize(22);
        title.setGravity(Gravity.CENTER);
        title.setTypeface(android.graphics.Typeface.DEFAULT, android.graphics.Typeface.BOLD);
        panel.addView(title, new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, dp(48)));

        surfaceStatus = new TextView(this);
        surfaceStatus.setText("Menunggu Android Surface...\\nGS renderer belum terhubung; layar ini hanya menguji handoff native window.");
        surfaceStatus.setTextColor(Color.rgb(218, 230, 242));
        surfaceStatus.setTextSize(15);
        surfaceStatus.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams statusParams = new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        statusParams.topMargin = dp(16);
        panel.addView(surfaceStatus, statusParams);

        Button back = new Button(this);
        back.setText("KEMBALI");
        back.setAllCaps(false);
        back.setOnClickListener(view -> finish());
        LinearLayout.LayoutParams buttonParams = new LinearLayout.LayoutParams(dp(180), dp(48));
        buttonParams.topMargin = dp(22);
        panel.addView(back, buttonParams);

        FrameLayout.LayoutParams panelParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER);
        root.addView(panel, panelParams);
        setContentView(root);
    }

    @Override
    protected void onResume() {
        super.onResume();
        nativeRuntimeStart();
        hideSystemUi();
    }

    @Override
    protected void onPause() {
        nativeRuntimeInput(0.0f, 0.0f, 0);
        nativeRuntimeStop();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        nativeSetSurface(null, 0, 0);
        super.onDestroy();
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        updateNativeSurface(holder);
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        updateNativeSurface(holder);
    }

    @Override
    public void surfaceDestroyed(SurfaceHolder holder) {
        nativeSetSurface(null, 0, 0);
        surfaceStatus.setText("Android Surface dilepas. GS renderer belum dijalankan.");
    }

    private void updateNativeSurface(SurfaceHolder holder) {
        Surface surface = holder.getSurface();
        if (surface != null && surface.isValid()) {
            int width = holder.getSurfaceFrame().width();
            int height = holder.getSurfaceFrame().height();
            nativeSetSurface(surface, width, height);
            surfaceStatus.setText("Android ANativeWindow terhubung: " + width + " x " + height
                    + "\\nNative window bridge siap dipakai GS host. Renderer/game belum dijalankan.");
        }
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

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }
}

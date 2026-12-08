package com.kokocptt.don;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.os.Bundle;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import java.io.File;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.ScrollView;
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
    private native String nativeInspectIso(int fileDescriptor);
    private native String nativeExtractBootElf(int fileDescriptor, String filesDirectory);
    private native String nativeProbeRunner();

    private static final int REQUEST_OPEN_ISO = 4101;
    private static final String PREFS_NAME = "don_android";
    private static final String PREF_ISO_URI = "selected_iso_uri";

    private TextView statusView;
    private Button isoButton;
    private Button runButton;
    private static final String BOOT_ELF_NAME = "SLPS_256.75";
    private Uri selectedIsoUri;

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
        root.addView(new TouchControls());
        title.setElevation(dp(8));
        root.addView(title, titleParams);

        ScrollView statusScroll = new ScrollView(this);
        statusScroll.setFillViewport(false);
        statusScroll.setClipToPadding(false);
        statusScroll.setVerticalScrollBarEnabled(true);
        statusScroll.setBackgroundColor(0xCC172536);
        statusScroll.setPadding(dp(12), dp(8), dp(12), dp(8));
        FrameLayout.LayoutParams statusParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, dp(116), Gravity.TOP);
        statusParams.leftMargin = dp(16);
        statusParams.rightMargin = dp(16);
        statusParams.topMargin = dp(52);
        statusScroll.setElevation(dp(8));

        statusView = new TextView(this);
        statusView.setText(nativeStatus() + "\n" + nativeProbeRunner());
        statusView.setTextColor(Color.rgb(218, 230, 242));
        statusView.setTextSize(12);
        statusView.setGravity(Gravity.TOP | Gravity.START);
        statusView.setLineSpacing(dp(2), 1.0f);
        statusView.setTextIsSelectable(true);
        statusScroll.addView(statusView, new ScrollView.LayoutParams(
                ScrollView.LayoutParams.MATCH_PARENT, ScrollView.LayoutParams.WRAP_CONTENT));
        root.addView(statusScroll, statusParams);

        isoButton = new Button(this);
        isoButton.setText("PILIH ISO PS2");
        isoButton.setAllCaps(false);
        isoButton.setOnClickListener(view -> openIsoPicker());
        FrameLayout.LayoutParams isoParams = new FrameLayout.LayoutParams(
                dp(220), dp(48), Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        isoParams.topMargin = dp(176);
        isoButton.setElevation(dp(12));
        root.addView(isoButton, isoParams);

        runButton = new Button(this);
        runButton.setText("JALANKAN RUNTIME PS2");
        runButton.setAllCaps(false);
        runButton.setEnabled(false);
        runButton.setOnClickListener(view -> launchNativeRuntime());
        FrameLayout.LayoutParams runParams = new FrameLayout.LayoutParams(
                dp(240), dp(48), Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        runParams.topMargin = dp(232);
        runButton.setElevation(dp(12));
        root.addView(runButton, runParams);

        restoreSelectedIso();
        refreshRunButton();
        setContentView(root);
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private void refreshRunButton() {
        boolean bootReady = new File(getFilesDir(), BOOT_ELF_NAME).isFile();
        runButton.setEnabled(bootReady);
        runButton.setText(bootReady ? "JALANKAN RUNTIME PS2" : "ELF PS2 BELUM SIAP");
    }

    private void launchNativeRuntime() {
        File bootElf = new File(getFilesDir(), BOOT_ELF_NAME);
        if (!bootElf.isFile()) {
            statusView.setText("ELF PS2 belum tersedia. Pilih ISO dan tunggu ekstraksi selesai.");
            refreshRunButton();
            return;
        }
        try {
            Intent intent = new Intent(this, android.app.NativeActivity.class);
            startActivity(intent);
        } catch (Exception error) {
            statusView.setText("Gagal membuka NativeActivity: " + error.getMessage());
        }
    }

    private void openIsoPicker() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, REQUEST_OPEN_ISO);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != REQUEST_OPEN_ISO || resultCode != RESULT_OK || data == null || data.getData() == null) return;
        Uri uri = data.getData();
        try {
            getContentResolver().takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
            String isoReport;
            try (android.os.ParcelFileDescriptor descriptor = getContentResolver().openFileDescriptor(uri, "r")) {
                if (descriptor == null) throw new java.io.IOException("Dokumen tidak dapat dibuka");
                isoReport = nativeInspectIso(descriptor.getFd());
                if (isoReport.contains("File boot terdeteksi")) {
                    isoReport += "\n" + nativeExtractBootElf(descriptor.getFd(), getFilesDir().getAbsolutePath());
                }
            }
            selectedIsoUri = uri;
            getSharedPreferences(PREFS_NAME, MODE_PRIVATE).edit().putString(PREF_ISO_URI, uri.toString()).apply();
            updateIsoStatus(uri, isoReport);
        } catch (Exception error) {
            statusView.setText("Gagal mengakses file ISO: " + error.getMessage());
            refreshRunButton();
        }
    }

    private void restoreSelectedIso() {
        String saved = getSharedPreferences(PREFS_NAME, MODE_PRIVATE).getString(PREF_ISO_URI, null);
        if (saved == null) {
            statusView.setText(nativeStatus() + "\n" + nativeProbeRunner() + "\nBelum ada ISO yang dipilih.");
            return;
        }
        try {
            Uri uri = Uri.parse(saved);
            String isoReport;
            try (android.os.ParcelFileDescriptor descriptor = getContentResolver().openFileDescriptor(uri, "r")) {
                if (descriptor == null) throw new java.io.IOException("Dokumen tidak tersedia");
                isoReport = nativeInspectIso(descriptor.getFd());
                if (isoReport.contains("File boot terdeteksi")) {
                    isoReport += "\n" + nativeExtractBootElf(descriptor.getFd(), getFilesDir().getAbsolutePath());
                }
            }
            selectedIsoUri = uri;
            updateIsoStatus(uri, isoReport);
        } catch (Exception error) {
            selectedIsoUri = null;
            statusView.setText("Akses ISO sebelumnya tidak tersedia. Pilih ulang file ISO.");
            refreshRunButton();
        }
    }

    private void updateIsoStatus(Uri uri, String isoReport) {
        String displayName = "ISO PS2";
        String sizeText = "ukuran tidak diketahui";
        try (Cursor cursor = getContentResolver().query(uri,
                new String[]{OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                int nameIndex = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
                if (nameIndex >= 0 && !cursor.isNull(nameIndex)) displayName = cursor.getString(nameIndex);
                int sizeIndex = cursor.getColumnIndex(OpenableColumns.SIZE);
                if (sizeIndex >= 0 && !cursor.isNull(sizeIndex)) {
                    long bytes = cursor.getLong(sizeIndex);
                    sizeText = bytes >= 1073741824L
                            ? String.format(java.util.Locale.US, "%.2f GB", bytes / 1073741824.0)
                            : String.format(java.util.Locale.US, "%.1f MB", bytes / 1048576.0);
                }
            }
        } catch (Exception ignored) {
            // Some document providers do not expose metadata.
        }
        isoButton.setText("GANTI ISO PS2");
        refreshRunButton();
        statusView.setText("ISO dipilih: " + displayName + "\n" + sizeText
                + "\n" + isoReport);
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

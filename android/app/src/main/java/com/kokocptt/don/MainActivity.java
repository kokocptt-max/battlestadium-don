package com.kokocptt.don;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Typeface;
import android.view.Gravity;
import android.widget.LinearLayout;
import android.widget.TextView;

public final class MainActivity extends Activity {
    static {
        System.loadLibrary("don_android_smoke");
    }

    private static native String nativeStatus();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setGravity(Gravity.CENTER);
        root.setPadding(32, 24, 32, 24);
        root.setBackgroundColor(0xFF101820);

        TextView title = new TextView(this);
        title.setText("BATTLE STADIUM D.O.N");
        title.setTextColor(0xFFFFFFFF);
        title.setTextSize(26);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        title.setGravity(Gravity.CENTER);

        TextView status = new TextView(this);
        status.setText(nativeStatus());
        status.setTextColor(0xFFB8D8E8);
        status.setTextSize(16);
        status.setGravity(Gravity.CENTER);
        status.setPadding(0, 24, 0, 0);

        TextView note = new TextView(this);
        note.setText("Android ARM64 foundation test only. Game runtime, graphics, audio and gameplay are not integrated yet.");
        note.setTextColor(0xFFFFD18A);
        note.setTextSize(14);
        note.setGravity(Gravity.CENTER);
        note.setPadding(0, 24, 0, 0);

        root.addView(title);
        root.addView(status);
        root.addView(note);
        setContentView(root);
    }
}

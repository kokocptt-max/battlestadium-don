package com.kokocptt.don;

import android.app.NativeActivity;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.FrameLayout;

/** NativeActivity wrapper that draws Android touch controls above the native surface. */
public final class RuntimeActivity extends NativeActivity {
    static { System.loadLibrary("don_android"); }

    private native void nativeRuntimeStart();
    private native void nativeRuntimeStop();
    private native void nativeRuntimeInput(float x, float y, int buttons);

    private RuntimeControls controls;

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        hideImmersive();
        View content = findViewById(android.R.id.content);
        if (content instanceof ViewGroup) {
            controls = new RuntimeControls();
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.MATCH_PARENT, Gravity.TOP | Gravity.START);
            ((ViewGroup) content).addView(controls, lp);
            controls.bringToFront();
        }
    }

    private void hideImmersive() {
        getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                | View.SYSTEM_UI_FLAG_FULLSCREEN
                | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
    }

    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) hideImmersive();
    }

    @Override protected void onResume() {
        super.onResume();
        nativeRuntimeStart();
        hideImmersive();
    }

    @Override protected void onPause() {
        nativeRuntimeInput(0f, 0f, 0);
        nativeRuntimeStop();
        super.onPause();
    }

    private final class RuntimeControls extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float ax, ay;
        private int mask;
        private final float density = getResources().getDisplayMetrics().density;

        RuntimeControls() {
            super(RuntimeActivity.this);
            setLayerType(View.LAYER_TYPE_HARDWARE, null);
            setClickable(true);
        }
        private float unit() { return Math.min(getWidth(), getHeight()) * 0.105f; }
        private void circle(Canvas c, float x, float y, float r, int color, boolean stroke) {
            p.setColor(color);
            p.setStyle(stroke ? Paint.Style.STROKE : Paint.Style.FILL);
            p.setStrokeWidth(2f * density);
            c.drawCircle(x, y, r, p);
            p.setStyle(Paint.Style.FILL);
        }
        private void button(Canvas c, float x, float y, float r, String label, int bit) {
            circle(c, x, y, r, (mask & bit) != 0 ? 0xDDE5A34D : 0x88647E99, false);
            circle(c, x, y, r, 0xDDE7EDF4, true);
            p.setColor(Color.WHITE); p.setTextAlign(Paint.Align.CENTER);
            p.setTypeface(android.graphics.Typeface.DEFAULT_BOLD); p.setTextSize(r * .8f);
            c.drawText(label, x, y + r * .28f, p);
        }
        @Override protected void onDraw(Canvas c) {
            super.onDraw(c);
            float w=getWidth(), h=getHeight(), b=unit(), x=w*.17f, y=h*.76f;
            circle(c,x,y,b*1.45f,0x553D536B,false);
            circle(c,x,y,b*1.45f,0xCCB8D4EF,true);
            circle(c,x+ax*b,y+ay*b,b*.62f,0xBB7898B8,false);
            button(c,w*.86f,h*.72f,b*.62f,"A",1);
            button(c,w*.75f,h*.82f,b*.62f,"B",2);
            button(c,w*.75f,h*.62f,b*.62f,"X",4);
            button(c,w*.64f,h*.72f,b*.62f,"Y",8);
        }
        private boolean inside(float x,float y,float cx,float cy,float r) {
            float dx=x-cx,dy=y-cy; return dx*dx+dy*dy<=r*r;
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int action=e.getActionMasked();
            if(action==MotionEvent.ACTION_CANCEL || action==MotionEvent.ACTION_UP) {
                ax=ay=0; mask=0; nativeRuntimeInput(0,0,0); invalidate(); return true;
            }
            float w=Math.max(1,getWidth()),h=Math.max(1,getHeight()),b=unit();
            float jx=w*.17f,jy=h*.76f,nx=0,ny=0; int buttons=0;
            for(int i=0;i<e.getPointerCount();i++) {
                if(action==MotionEvent.ACTION_POINTER_UP && i==e.getActionIndex()) continue;
                float x=e.getX(i),y=e.getY(i);
                if(x<w*.43f) {
                    float dx=(x-jx)/(b*1.45f),dy=(y-jy)/(b*1.45f);
                    float len=(float)Math.sqrt(dx*dx+dy*dy);
                    if(len>1){dx/=len;dy/=len;}
                    nx=Math.max(-1,Math.min(1,dx)); ny=Math.max(-1,Math.min(1,dy));
                } else {
                    if(inside(x,y,w*.86f,h*.72f,b*.8f)) buttons|=1;
                    if(inside(x,y,w*.75f,h*.82f,b*.8f)) buttons|=2;
                    if(inside(x,y,w*.75f,h*.62f,b*.8f)) buttons|=4;
                    if(inside(x,y,w*.64f,h*.72f,b*.8f)) buttons|=8;
                }
            }
            ax=nx;ay=ny;mask=buttons;nativeRuntimeInput(ax,ay,mask);invalidate();return true;
        }
    }
}

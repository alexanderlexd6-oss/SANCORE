package com.gtasapc.recomp;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Editor de los controles tactiles: arrastra un boton para moverlo, toca +/- para cambiar su tamano. */
public class EditControlsActivity extends Activity {
    private TouchOverlay overlay;
    private TextView mode;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);
        ImageView bg = new ImageView(this);
        bg.setImageResource(R.drawable.menu_bg_wide);
        bg.setScaleType(ImageView.ScaleType.CENTER_CROP);
        bg.setAlpha(0.35f);
        root.addView(bg, new FrameLayout.LayoutParams(-1, -1));
        overlay = new TouchOverlay(this, true);
        root.addView(overlay, new FrameLayout.LayoutParams(-1, -1));

        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.CENTER);
        mode = chip(L.t(this, "ON FOOT"), v -> { overlay.setVehicle(!overlay.isVehicle()); mode.setText(L.t(this, overlay.isVehicle() ? "IN VEHICLE" : "ON FOOT")); });
        bar.addView(mode, lp());
        bar.addView(chip("−", v -> overlay.scalePicked(0.9f)), lp());
        bar.addView(chip("+", v -> overlay.scalePicked(1.1f)), lp());
        bar.addView(chip("+ " + L.t(this, "ADD"), v -> addDialog()), lp());
        bar.addView(chip(L.t(this, "REMOVE"), v -> overlay.removePicked()), lp());
        bar.addView(chip(L.t(this, "RESET"), v -> overlay.resetLayout()), lp());
        bar.addView(chip(L.t(this, "DONE"), v -> { overlay.saveLayout(); finish(); }), lp());
        // the handle: drag it to put the bar somewhere else (so it does not cover the buttons being edited)
        TextView handle = chip("\u2725", null);
        final float[] last = new float[2];
        handle.setOnTouchListener((v, ev) -> {
            if (ev.getActionMasked() == android.view.MotionEvent.ACTION_DOWN) { last[0] = ev.getRawX(); last[1] = ev.getRawY(); }
            else if (ev.getActionMasked() == android.view.MotionEvent.ACTION_MOVE) {
                bar.setTranslationX(bar.getTranslationX() + ev.getRawX() - last[0]); bar.setTranslationY(bar.getTranslationY() + ev.getRawY() - last[1]);
                last[0] = ev.getRawX(); last[1] = ev.getRawY();
            }
            return true;
        });
        bar.addView(handle, 0, lp());
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.CENTER_HORIZONTAL);
        bp.topMargin = (int) dp(10);
        root.addView(bar, bp);

        TextView help = new TextView(this);
        help.setText(L.t(this, "Drag a button to move it. Tap it and use  -  /  +  to resize, or REMOVE. ADD brings back any button in this mode. The stick can be moved and resized, not removed."));
        help.setTextColor(Color.WHITE); help.setTextSize(12); help.setShadowLayer(4, 0, 2, Color.BLACK);
        help.setGravity(Gravity.CENTER);
        FrameLayout.LayoutParams hp = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        hp.bottomMargin = (int) dp(8);
        root.addView(help, hp);
        setContentView(root);
        immersive();
    }

    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f); if (f) immersive(); }

    @SuppressWarnings("deprecation")
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    private void addDialog() {
        final java.util.List<TouchOverlay.Btn> l = overlay.hiddenButtons();
        if (l.isEmpty()) { android.widget.Toast.makeText(this, L.t(this, "Nothing to add"), android.widget.Toast.LENGTH_SHORT).show(); return; }
        String[] names = new String[l.size()];
        for (int i = 0; i < names.length; i++) names[i] = L.t(this, "btn_" + l.get(i).id);
        new android.app.AlertDialog.Builder(this).setTitle(L.t(this, "Add a button")).setItems(names, (d, i) -> overlay.addButton(l.get(i))).show();
    }

    private float dp(float v) { return v * getResources().getDisplayMetrics().density; }

    private LinearLayout.LayoutParams lp() {
        LinearLayout.LayoutParams l = new LinearLayout.LayoutParams(-2, (int) dp(38));
        l.setMargins((int) dp(5), 0, (int) dp(5), 0);
        return l;
    }

    private TextView chip(String s, View.OnClickListener c) {
        TextView t = new TextView(this);
        t.setText(s); t.setTextColor(Color.WHITE); t.setTextSize(12.5f); t.setGravity(Gravity.CENTER);
        t.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD));
        t.setPadding((int) dp(11), 0, (int) dp(11), 0);
        GradientDrawable g = new GradientDrawable(); g.setColor(Color.argb(220, 62, 42, 24)); g.setStroke((int) dp(2), Color.argb(200, 255, 255, 255)); g.setCornerRadius(dp(6));
        t.setBackground(g); if (c != null) t.setOnClickListener(c);
        return t;
    }
}

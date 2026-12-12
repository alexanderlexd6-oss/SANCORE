package com.gtasapc.recomp;

import android.content.Context;
import android.content.Intent;
import android.graphics.Color;
import android.graphics.Typeface;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.system.Os;
import android.view.View;
import android.view.WindowManager;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * Starts the engine (gtasa-pc-matching's Linux port, libmain.so) through SDL's activity: finds the game's folder, tells the engine
 * where it is and where to log, and puts the touch controls on top of the game's surface.
 */
public class GameActivity extends SDLActivity {
    static final String LOG_DIR = "/storage/emulated/0/GTASA-recomp-logs";

    public static native void nativePadButton(int button, boolean down);
    public static native void nativePadAxis(int axis, int value);
    public static native boolean nativeMenuActive();
    public static native boolean nativePadInit();
    public static native int nativeFrames(); // frames the game has run (for the FPS counter)
    public static native void nativeOpenStats(); // the pause menu's stats page
    public static native void nativeLook(int dx, int dy); // the camera drag, as mouse movement
    public static native int nativeUiMode(); // 0 game, 1 menu, 2 cutscene
    public static native void nativeAutoAim(int on);
    public static native void nativePickupSwap();
    public static native void nativeCleoKey(int vk, boolean down); // a PC key for the CLEO scripts
    public static native void nativePhoneAction(int what); // 1 answer (go to the ringing booth), 2 hang up
    public static native int nativeCleoDigits(); // the CLEO menu asks for 1-6
    public static native int nativePhone(); // 1 a phone rings, 2 in a call, 4 a conversation
    public static native int nativeHasGun(); // 1 with a gun in hand
    public static native int nativeVeh(); // in a vehicle: 1 in one, 2 bike, 4 nitro, 8 gun in hand
    public static native int[] nativeAchv();
    public static native int[] nativeEquip(); // weapon in hand, nearest vehicle model + type, driven vehicle model + type
    public static native void nativeMissionTune();
    public static native void nativePause(int on); // freeze / unfreeze the game behind the pause panel
    public static native void nativeApplyGfx(int fps, int drawMilli, int vsync, int autoOpt, int quality); // live graphics settings
    public static native void nativeSave(int slot); // asks the game thread to save (slot = file number - 1)
    public static native int nativeSaveResult(); // -1 pending, 0 saved, 1 mission, 2 cutscene, 3 vehicle, 4 moving, 5 not playing, 6 failed

    @Override protected String[] getLibraries() {
        return new String[] { "SDL2", "openal", "main" };
    }

    /** A phone that can take 1080p at 60 fps: plenty of memory and cores (a rough measure; the launcher's options override it). */
    static boolean isStrongDevice(Context c) {
        try {
            android.app.ActivityManager.MemoryInfo mi = new android.app.ActivityManager.MemoryInfo();
            ((android.app.ActivityManager) c.getSystemService(ACTIVITY_SERVICE)).getMemoryInfo(mi);
            return mi.totalMem >= 7_000_000_000L && Runtime.getRuntime().availableProcessors() >= 8;
        } catch (Exception e) { return false; }
    }

    /** The launcher's graphics choices as the engine takes them: {fps limit, draw distance (thousandths, 0 by quality), swap interval, optimisation, quality}. */
    static int[] gfx(Context c) {
        android.content.SharedPreferences sp = c.getSharedPreferences("recomp", MODE_PRIVATE);
        int fl = sp.getInt("fpsl", 2);   // 30, 45, 60, 90, 120, automatic
        int fps = fl >= 5 ? (isStrongDevice(c) ? 60 : 45) : new int[] { 30, 45, 60, 90, 120 }[fl];
        float refresh = 60f;
        try { refresh = ((WindowManager) c.getSystemService(WINDOW_SERVICE)).getDefaultDisplay().getRefreshRate(); } catch (Exception e) { }
        // the swap waits for the display's refresh, so a limit above it needs the sync off to be reached
        int vs = sp.getInt("vsync", 1) != 0 && fps <= refresh + 1 ? 1 : 0;
        int draw = new int[] { 0, 925, 1000, 1200, 1400, 1600, 1800 }[Math.min(sp.getInt("drawd", 0), 6)];
        return new int[] { fps, draw, vs, sp.getInt("autoopt", 1), sp.getInt("gq", 3) };
    }

    @Override protected void onCreate(Bundle savedInstanceState) {
        log("=== GTA SA (motor gtasa-pc-matching) iniciado ===");
        File dir = findGameDir();
        if (dir == null) {
            log("no se encontro la carpeta del juego (gta_sa.exe) en el almacenamiento");
            Toast.makeText(this, "No encuentro la carpeta del juego (gta_sa.exe)", Toast.LENGTH_LONG).show();
            super.onCreate(savedInstanceState);
            finish();
            return;
        }
        log("carpeta del juego: " + dir);
        File user = new File(getExternalFilesDir(null), "user");
        user.mkdirs();
        try {
            Os.setenv("GTASA_DATA", dir.getAbsolutePath(), true);
            Os.setenv("GTASA_USER_DIR", user.getAbsolutePath(), true);
            Os.setenv("GTASA_LOG", LOG_DIR + "/run.log", true);
            android.content.SharedPreferences sp = getSharedPreferences("recomp", MODE_PRIVATE);
            Os.setenv("GTASA_PORT_SELECT", "skip", true);
            int slot = getIntent().getIntExtra("slot", 0);
            if (slot > 0) Os.setenv("GTASA_PORT_LOAD_SLOT", String.valueOf(slot), true);
            if (sp.getInt("trace", 1) != 0) Os.setenv("GTASA_PORT_TRACE", "1", true);
            // Screen and graphics (the launcher's GRAPHICS tab); every default is the one the factory ships
            boolean strong = isStrongDevice(this);
            int[] gv = gfx(this);
            int resq = sp.getInt("resq", 0);   // 0 automatic, 1 720p, 2 1080p
            Os.setenv("GTASA_PORT_RES_H", String.valueOf(resq == 1 ? 720 : resq == 2 ? 1080 : (strong ? 1080 : 720)), true);
            Os.setenv("GTASA_PORT_NATIVE", sp.getInt("autoadapt", 1) != 0 ? "1" : "0", true);
            Os.setenv("GTASA_PORT_SCALE", sp.getInt("scalem", 0) != 0 ? "1" : "0", true);
            Os.setenv("GTASA_PORT_ASPECT", sp.getInt("aspfix", 1) != 0 ? "1" : "0", true);
            String cut = sp.getInt("cutfull", 1) != 0 ? "1" : "0";
            Os.setenv("GTASA_PORT_CUTSCENE_FULL", cut, true);
            Os.setenv("GTASA_PORT_MOVIE_FULL", cut, true);
            Os.setenv("GTASA_PORT_VSYNC", String.valueOf(gv[2]), true);
            Os.setenv("GTASA_PORT_MAXFPS", String.valueOf(gv[0]), true);
            if (gv[1] > 0) Os.setenv("GTASA_PORT_DRAWDIST", String.valueOf(gv[1]), true);
            Os.setenv("GTASA_PORT_QUALITY", String.valueOf(sp.getInt("gq", 3)), true);
            Os.setenv("GTASA_PORT_AUTOAIM", sp.getInt("autoaim", 0) != 0 ? "1" : "0", true);
            Os.setenv("GTASA_PORT_AUTOOPT", sp.getInt("autoopt", 1) != 0 ? "1" : "0", true);
            Os.setenv("GTASA_PORT_LANG", L.lang(this) == 1 ? "4" : "0", true); // the game's text: Spanish or English
            if (cleoPresent()) Os.setenv("GTASA_PORT_CLEO", "1", true);
            String coop = getIntent().getStringExtra("coop"); // the launcher's Multiplayer: "host" or "join"
            if (coop != null) {
                File cd = new File(getExternalFilesDir(null), "coop"); cd.mkdirs();
                Os.setenv("GTASA_COOP", coop, true);
                Os.setenv("GTASA_COOP_ADDR", getIntent().getStringExtra("coopaddr") == null ? "" : getIntent().getStringExtra("coopaddr"), true);
                Os.setenv("GTASA_COOP_PORT", "7788", true);
                Os.setenv("GTASA_COOP_MAX", String.valueOf(Math.max(2, Math.min(16, getIntent().getIntExtra("coopmax", 2)))), true);
                String cn = getIntent().getStringExtra("coopname");
                Os.setenv("GTASA_COOP_NAME", cn == null || cn.isEmpty() ? "CJ" : cn, true);
                Os.setenv("GTASA_COOP_DIR", cd.getAbsolutePath(), true);
            }
            if (sp.getInt("hidemission", 0) != 0) Os.setenv("GTASA_PORT_HIDEMISSION", "1", true);
            if (sp.getInt("fxaa", 0) != 0) Os.setenv("GTASA_PORT_FXAA", "1", true);
            int msaa = sp.getInt("msaa", 0);
            if (msaa > 0) Os.setenv("GTASA_PORT_MSAA", msaa == 1 ? "2" : "4", true);
            Os.setenv("HOME", user.getAbsolutePath(), true);
            writeFile(LOG_DIR + "/last_game_dir.txt", dir.getAbsolutePath());
        } catch (Exception e) {
            log("no pude preparar el entorno: " + e);
        }
        if (getSharedPreferences("recomp", MODE_PRIVATE).getInt("keepon", 1) != 0)
            getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (android.os.Build.VERSION.SDK_INT >= 28)
            getWindow().getAttributes().layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        super.onCreate(savedInstanceState);
        if (mLayout != null) {
            TouchOverlay overlay = new TouchOverlay(this);
            mLayout.addView(overlay);
            achvLoop();
        }
        log("motor lanzado (SDL); los mensajes del juego estan en run.log");
    }

    // ---------------------------------------------------------------- the pause panel: Save Game / Settings / Exit, the map, the frozen game blurred
    private FrameLayout panel;
    private int sel = -1;
    private int curSlot; // save file number (1..8) used by Save Game

    private String T(String s) { return L.t(this, s); }
    private float dp(float v) { return v * getResources().getDisplayMetrics().density; }

    void togglePanel() { runOnUiThread(() -> { if (panel != null) closePanel(); else openPanel(); }); }

    @Override public void onBackPressed() { if (panel != null) closePanel(); else openPanel(); }

    private void closePanel() {
        if (panel == null) return;
        mLayout.removeView(panel); panel = null; mapShown = false;
        try { nativePause(0); } catch (UnsatisfiedLinkError e) { }
    }

    private void openPanel() {
        if (panel != null || mLayout == null) return;
        try { nativePause(1); } catch (UnsatisfiedLinkError e) { }
        confirmShown = false;
        panel = new FrameLayout(this);
        panel.setBackgroundColor(0xFF101010);
        panel.setClickable(true);
        mLayout.addView(panel, new FrameLayout.LayoutParams(-1, -1));
        final FrameLayout mine = panel;
        // the game's last frame, blurred (grabbed small and drawn big)
        try {
            final android.view.SurfaceView sv = mSurface;
            int w = Math.max(16, sv.getWidth() / 24), h = Math.max(9, sv.getHeight() / 24);
            final android.graphics.Bitmap bmp = android.graphics.Bitmap.createBitmap(w, h, android.graphics.Bitmap.Config.ARGB_8888);
            android.view.PixelCopy.request(sv, bmp, r -> {
                if (r == android.view.PixelCopy.SUCCESS && panel == mine) {
                    android.widget.ImageView iv = new android.widget.ImageView(this);
                    iv.setTag("blur"); iv.setImageBitmap(bmp); iv.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
                    iv.setColorFilter(0xFF909090, android.graphics.PorterDuff.Mode.MULTIPLY);
                    mine.addView(iv, 0, new FrameLayout.LayoutParams(-1, -1));
                }
            }, new android.os.Handler(android.os.Looper.getMainLooper()));
        } catch (Throwable t) { log("blur: " + t); }
        buildPanel(false);
    }

    private TextView msg;
    private boolean confirmShown, mapShown;

    private String lastGame() { return MenuActivity.lastGameTime(this); }

    private void buildPanel(boolean confirm) {
        // keep the blurred picture (child 0 if present), rebuild the rest
        for (int i = panel.getChildCount() - 1; i >= 0; i--)
            if (!"blur".equals(panel.getChildAt(i).getTag())) panel.removeViewAt(i);
        int W = mLayout.getWidth(), H = mLayout.getHeight();
        int leftW = (int) (W * 0.36f);
        // the green panel on the left (the logo above the items), the game blurred on the right, or the map
        final View bg = new View(this) {
            final android.graphics.Paint pt = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(android.graphics.Canvas c) {
                float w = getWidth(), h = getHeight();
                pt.setShader(new android.graphics.LinearGradient(0, 0, 0, h, 0xFFC9D8A8, 0xFF9BAF7C, android.graphics.Shader.TileMode.CLAMP));
                c.drawRect(0, 0, w, h, pt); pt.setShader(null);
                pt.setColor(0x2A2F5A28);                       // the darker blocks behind the letters
                c.drawRect(w * 0.30f, h * 0.30f, w * 0.96f, h, pt);
                c.drawRect(0, h * 0.52f, w * 0.52f, h, pt);
                pt.setColor(0x33305A2C); c.drawRect(0, h * 0.94f, w, h, pt);
            }
        };
        panel.addView(bg, new FrameLayout.LayoutParams(leftW, -1, Gravity.START));
        if (mapShown) {
            android.widget.ImageView map = new android.widget.ImageView(this);
            map.setImageResource(R.drawable.mapa); map.setScaleType(android.widget.ImageView.ScaleType.CENTER_CROP);
            panel.addView(map, new FrameLayout.LayoutParams(W - leftW, -1, Gravity.END));
        }
        android.widget.ImageView logo = new android.widget.ImageView(this);
        logo.setImageResource(R.drawable.logo_sa); logo.setAdjustViewBounds(true); logo.setScaleType(android.widget.ImageView.ScaleType.FIT_CENTER);
        FrameLayout.LayoutParams lgp = new FrameLayout.LayoutParams((int) (leftW * 0.66f), (int) (H * 0.40f), Gravity.TOP | Gravity.START);
        lgp.leftMargin = (int) (leftW * 0.17f); lgp.topMargin = (int) (H * 0.07f);
        panel.addView(logo, lgp);
        View outside = new View(this);
        outside.setOnClickListener(x -> closePanel());
        panel.addView(outside, new FrameLayout.LayoutParams(W - leftW, -1, Gravity.END));
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL); col.setGravity(Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM); col.setPadding(0, 0, 0, (int) (H * 0.08f));
        FrameLayout.LayoutParams cp = new FrameLayout.LayoutParams(leftW, -1, Gravity.START);
        panel.addView(col, cp);
        if (!confirm) {
            String lg = lastGame();
            if (!lg.isEmpty()) { // how long the newest save has been played
                TextView t = new TextView(this);
                t.setText(lg); t.setTextColor(Color.WHITE); t.setTextSize(14); t.setGravity(Gravity.CENTER);
                t.setShadowLayer(5, 0, 2, Color.BLACK); t.setPadding(0, 0, 0, (int) dp(8));
                col.addView(t);
            }
            col.addView(item(T("Continue"), () -> closePanel()));
            col.addView(item(T("Map"), () -> { mapShown = !mapShown; confirmShown = true; buildPanel(false); }));
            col.addView(item(T("Save Game"), () -> doSave()));
            col.addView(item(T("Stats"), () -> { closePanel(); try { nativeOpenStats(); } catch (UnsatisfiedLinkError e) { } }));
            col.addView(item(T("Settings"), () -> {
                Intent in = new Intent(this, MenuActivity.class);
                in.putExtra("settingsOnly", true);
                startActivity(in);
            }));
            col.addView(item(T("Exit"), () -> buildPanel(true)));
        } else {
            TextView q = new TextView(this);
            q.setText(T("Are you sure you want to exit?")); q.setTextColor(Color.WHITE); q.setTextSize(20);
            q.setGravity(Gravity.CENTER); q.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
            q.setShadowLayer(6, 0, 2, Color.BLACK); q.setPadding((int) dp(16), 0, (int) dp(16), (int) dp(16));
            col.addView(q);
            col.addView(item(T("Accept"), () -> {
                finishAndRemoveTask();
                new android.os.Handler(android.os.Looper.getMainLooper()).postDelayed(() -> android.os.Process.killProcess(android.os.Process.myPid()), 400);
            }));
            col.addView(item(T("No"), () -> buildPanel(false)));
        }
        if (!confirmShown) { // the panel and its rows come in like the launcher's
            bg.setTranslationX(-leftW); bg.animate().translationX(0).setDuration(320).setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f)).start();
        }
        confirmShown = true;
        for (int i = 0; i < col.getChildCount(); i++) {
            View c = col.getChildAt(i);
            c.setAlpha(0f); c.setTranslationX(-dp(70));
            c.animate().alpha(1f).translationX(0).setStartDelay(150 + i * 90L).setDuration(380)
                .setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f)).start();
        }
        msg = new TextView(this);
        msg.setTextColor(Color.WHITE); msg.setTextSize(15); msg.setGravity(Gravity.CENTER);
        msg.setShadowLayer(6, 0, 2, Color.BLACK); msg.setPadding((int) dp(12), (int) dp(14), (int) dp(12), 0);
        col.addView(msg);
    }

    /** A menu row: the white slanted bar slides in while touched, as the launcher's. */
    private View item(String label, Runnable action) {
        final String text = label;
        final float[] prog = { 0f };
        final View v = new View(this) {
            final android.graphics.Paint p = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
            @Override protected void onDraw(android.graphics.Canvas c) {
                float w = getWidth(), h = getHeight(), sk = h * 0.2f;
                p.setTextAlign(android.graphics.Paint.Align.CENTER);
                p.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
                if (prog[0] > 0f) {
                    float bw = w * prog[0];
                    android.graphics.Path pa = new android.graphics.Path();
                    pa.moveTo(sk, 0); pa.lineTo(bw, 0); pa.lineTo(bw - sk, h); pa.lineTo(0, h); pa.close();
                    p.clearShadowLayer(); p.setColor(0xFF5E9A3C); p.setAlpha((int) (255 * Math.min(1f, prog[0] * 1.6f))); c.save(); c.translate(0, h * 0.07f); c.drawPath(pa, p); c.restore();
                    p.setColor(Color.WHITE); p.setAlpha((int) (255 * Math.min(1f, prog[0] * 1.6f))); c.drawPath(pa, p); p.setAlpha(255);
                }
                boolean dark = prog[0] > 0.55f;
                p.setColor(dark ? Color.BLACK : Color.WHITE);
                if (dark) p.clearShadowLayer(); else p.setShadowLayer(4, 0, 2, 0xC8000000);
                p.setTextSize(h * 0.5f);
                c.drawText(text, w / 2, h / 2 + h * 0.18f, p);
            }
        };
        final Runnable[] animTo = new Runnable[1];
        v.setClickable(true);
        v.setOnTouchListener((x, ev) -> {
            int a = ev.getActionMasked();
            if (a == android.view.MotionEvent.ACTION_DOWN || a == android.view.MotionEvent.ACTION_UP || a == android.view.MotionEvent.ACTION_CANCEL) {
                boolean on = a == android.view.MotionEvent.ACTION_DOWN;
                android.animation.ValueAnimator va = android.animation.ValueAnimator.ofFloat(prog[0], on ? 1f : 0f);
                va.setDuration(on ? 200 : 160);
                va.addUpdateListener(u -> { prog[0] = (Float) u.getAnimatedValue(); v.invalidate(); });
                va.start();
                if (a == android.view.MotionEvent.ACTION_UP) v.postDelayed(action, 120);
            }
            return true;
        });
        v.setLayoutParams(new LinearLayout.LayoutParams((int) (mLayout.getWidth() * 0.30f), (int) dp(46)));
        return v;
    }

    private void say(String s) { if (msg != null) msg.setText(s); }

    /** Save Game: the file the game was loaded from, else the first empty one, else the oldest. */
    private void doSave() {
        if (curSlot <= 0) {
            curSlot = getIntent().getIntExtra("slot", 0);
            if (curSlot <= 0) {
                File dir = new File(getExternalFilesDir(null), "user");
                long oldest = Long.MAX_VALUE; int pick = 1;
                for (int i = 1; i <= 8; i++) {
                    File f = new File(dir, "GTASAsf" + i + ".b");
                    if (!f.isFile() || f.length() < 1000) { pick = i; oldest = -1; break; }
                    if (f.lastModified() < oldest) { oldest = f.lastModified(); pick = i; }
                }
                curSlot = pick;
            }
        }
        say(T("Saving..."));
        try { nativeSave(curSlot - 1); } catch (UnsatisfiedLinkError e) { say(T("The save failed")); return; }
        final long t0 = System.currentTimeMillis();
        final android.os.Handler hd = new android.os.Handler(android.os.Looper.getMainLooper());
        hd.postDelayed(new Runnable() { @Override public void run() {
            if (panel == null) return;
            int r = -1;
            try { r = nativeSaveResult(); } catch (UnsatisfiedLinkError e) { r = 6; }
            if (r < 0 && System.currentTimeMillis() - t0 < 8000) { hd.postDelayed(this, 100); return; }
            String[] m = { "Game saved", "You can't save during a mission", "You can't save during a cutscene", "You can't save inside a vehicle",
                "Stand still on foot to save", "You can't save right now", "The save failed" };
            say(T(m[r < 0 || r > 6 ? 6 : r]));
            if (r == 0) { Achievements.A n = Achievements.unlock(GameActivity.this, "saved"); if (n != null) announce(n); }
        } }, 100);
    }

    // ---- achievements: the engine's numbers every 2 seconds; a banner and the "Mission Complete" tune when one unlocks
    private void achvLoop() {
        final android.os.Handler hd = new android.os.Handler(android.os.Looper.getMainLooper());
        hd.postDelayed(new Runnable() { @Override public void run() {
            try {
                int m = nativeUiMode();
                if (m == 0 || m == 4 || m == 5) {
                    for (Achievements.A a : Achievements.check(GameActivity.this, nativeAchv())) announce(a);
                }
            } catch (Throwable e) { }
            hd.postDelayed(this, 2000);
        } }, 5000);
    }

    private final java.util.ArrayList<Achievements.A> achvQueue = new java.util.ArrayList<>();
    private boolean achvShowing;
    void announce(Achievements.A a) { achvQueue.add(a); if (!achvShowing) nextBanner(); }
    private void nextBanner() {
        if (achvQueue.isEmpty() || mLayout == null) { achvShowing = false; return; }
        achvShowing = true;
        Achievements.A a = achvQueue.remove(0);
        try { nativeMissionTune(); } catch (Throwable e) { }
        final android.widget.TextView t = new android.widget.TextView(this);
        t.setText("\u2605  " + T("Achievement unlocked") + "\n" + a.name(this) + " \u2014 " + a.desc(this));
        t.setTextColor(0xFFFFFFFF); t.setTextSize(15); t.setGravity(Gravity.CENTER); t.setTypeface(null, android.graphics.Typeface.BOLD);
        int p = (int) (getResources().getDisplayMetrics().density * 12);
        t.setPadding(p * 2, p, p * 2, p);
        android.graphics.drawable.GradientDrawable g = new android.graphics.drawable.GradientDrawable();
        g.setColor(0xDD101010); g.setStroke(3, 0xFFE8B923); g.setCornerRadius(p * 2f);
        t.setBackground(g); t.setAlpha(0f);
        android.widget.RelativeLayout.LayoutParams lp = new android.widget.RelativeLayout.LayoutParams(-2, -2);
        lp.addRule(android.widget.RelativeLayout.ALIGN_PARENT_TOP); lp.addRule(android.widget.RelativeLayout.CENTER_HORIZONTAL);
        lp.topMargin = (int) (getResources().getDisplayMetrics().density * 24);
        mLayout.addView(t, lp);
        t.animate().alpha(1f).setDuration(300).withEndAction(() -> t.animate().alpha(0f).setStartDelay(3200).setDuration(500).withEndAction(() -> {
            mLayout.removeView(t); nextBanner();
        }).start()).start();
    }

    @Override protected void onResume() {
        super.onResume();
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    // ---- the game's folder: the last one used, or the first folder (2 levels down) of the storage with a gta_sa.exe
    static File findGameDir() {
        try {
            File saved = new File(LOG_DIR + "/last_game_dir.txt");
            if (saved.isFile()) {
                java.io.BufferedReader r = new java.io.BufferedReader(new java.io.FileReader(saved));
                String line = r.readLine();
                r.close();
                if (line != null && isGameDir(new File(line.trim())))
                    return new File(line.trim());
            }
        } catch (Exception e) {
            // searched below
        }
        return walk(new File("/storage/emulated/0"), 2);
    }

    /** The game folder has a cleo/ folder with scripts: the CLEO button is shown. */
    static boolean cleoPresent() {
        File g = findGameDir();
        if (g == null) return false;
        File[] l = g.listFiles();
        if (l == null) return false;
        for (File d : l) {
            if (!d.isDirectory() || !d.getName().equalsIgnoreCase("cleo")) continue;
            File[] s = d.listFiles();
            if (s != null) for (File f : s) {
                String n = f.getName().toLowerCase(Locale.ROOT);
                if (n.endsWith(".cs") || n.endsWith(".cs3") || n.endsWith(".cs4")) return true;
            }
        }
        return false;
    }

    static File findGameDirOrNull() { File d = findGameDir(); return d != null ? d : new File("/nonexistent"); }

    static boolean isGameDir(File dir) {
        File[] files = dir.listFiles();
        if (files == null)
            return false;
        for (File f : files)
            if (f.getName().equalsIgnoreCase("gta_sa.exe"))
                return true;
        return false;
    }

    static File walk(File dir, int depth) {
        if (isGameDir(dir))
            return dir;
        if (depth == 0)
            return null;
        File[] files = dir.listFiles();
        if (files == null)
            return null;
        for (File f : files) {
            String n = f.getName().toLowerCase(Locale.ROOT);
            if (!f.isDirectory() || n.startsWith("android") || n.startsWith("."))
                continue;
            File found = walk(f, depth - 1);
            if (found != null)
                return found;
        }
        return null;
    }

    // ---- recomp.log: what this side does
    static void log(String line) {
        String text = "[" + new SimpleDateFormat("HH:mm:ss", Locale.US).format(new Date()) + "] " + line + "\n";
        try {
            new File(LOG_DIR).mkdirs();
            FileOutputStream out = new FileOutputStream(LOG_DIR + "/recomp.log", true);
            out.write(text.getBytes("UTF-8"));
            out.close();
        } catch (Exception e) {
            // no storage permission: nothing to write to
        }
    }

    static void writeFile(String path, String text) {
        try {
            FileOutputStream out = new FileOutputStream(path, false);
            out.write(text.getBytes("UTF-8"));
            out.close();
        } catch (Exception e) {
            // as above
        }
    }
}

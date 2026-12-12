package com.gtasapc.recomp;

import android.animation.ValueAnimator;
import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Matrix;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.ScaleGestureDetector;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.LinearInterpolator;
import android.widget.FrameLayout;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.io.File;

/** Pantallas previas al juego: advertencia -> menu (arte de CJ animado) -> mapa. */
public class MenuActivity extends Activity {
    private static final int ST_NONE = 0, ST_WARNING = 1, ST_MENU = 2, ST_MAP = 3, ST_ACH = 4, ST_MP = 5;
    private int state = ST_NONE;
    private FrameLayout root;
    private ValueAnimator bgAnim;
    private boolean askedPermission;
    private boolean settingsOnly;  // opened from the game's pause panel: only the settings, and back returns to the game

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        settingsOnly = getIntent().getBooleanExtra("settingsOnly", false);
        if (settingsOnly) inSettings = true;
        root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);
        setContentView(root);
        immersive();
    }

    @Override protected void onResume() {
        super.onResume();
        immersive();
        boolean ok = Build.VERSION.SDK_INT < 30 || Environment.isExternalStorageManager();
        if (!ok) {
            if (!askedPermission) {
                askedPermission = true;
                Toast.makeText(this, "Concede 'acceso a todos los archivos' para leer tu GTA San Andreas", Toast.LENGTH_LONG).show();
                try {
                    startActivity(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, Uri.parse("package:" + getPackageName())));
                } catch (Exception e) {
                    startActivity(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION));
                }
            }
            return;
        }
        askedPermission = false;
        if (state == ST_NONE) { if (settingsOnly || accepted()) showMenu(); else showWarning(); }
        else if (state == ST_MENU) showMenu();   // de vuelta del juego: Continue aparece si ya hay un save
        else if (bgAnim != null && bgAnim.isPaused()) bgAnim.resume();
    }

    @Override protected void onPause() {
        super.onPause();
        stopMusic();
        if (bgAnim != null && bgAnim.isRunning()) bgAnim.pause();
    }

    @Override public void onWindowFocusChanged(boolean f) { super.onWindowFocusChanged(f); if (f) immersive(); }

    @SuppressWarnings("deprecation")
    private void immersive() {
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    @Override public void onBackPressed() {
        if (settingsOnly) backToGame();
        else if (state == ST_MP) { if (mpOverlay != null) mpCloseOverlay(); else mpBack(); }
        else if (state == ST_MAP || state == ST_ACH) { root.setBackgroundColor(Color.BLACK); showMenu(); }
        else if (state == ST_MENU && inSettings) { inSettings = false; buildUi(); }
        else if (state == ST_MENU) finish();
        else super.onBackPressed();
    }

    // ---------------------------------------------------------------- the launcher's music: one of the game's radio streams
    private android.media.MediaPlayer music;
    private String playing = "";

    private File streamsDir() {
        File g = GameActivity.findGameDir();
        if (g == null) return null;
        File[] l = g.listFiles();
        if (l != null) for (File a : l) if (a.isDirectory() && a.getName().equalsIgnoreCase("audio")) {
            File[] m = a.listFiles();
            if (m != null) for (File s : m) if (s.isDirectory() && s.getName().equalsIgnoreCase("streams")) return s;
        }
        return null;
    }

    /** "off", "random" and each station file (the big ones: not the ads, the ambience or the beats). */
    private java.util.List<String> musicChoices() {
        java.util.ArrayList<String> c = new java.util.ArrayList<>();
        c.add("off"); c.add("random");
        File d = streamsDir();
        File[] l = d == null ? null : d.listFiles();
        java.util.ArrayList<String> names = new java.util.ArrayList<>();
        if (l != null) for (File f : l) {
            String n = f.getName().toUpperCase(java.util.Locale.ROOT);
            if (f.isFile() && f.length() > 3_000_000 && !n.startsWith("ADVERTS") && !n.startsWith("AMBIENCE") && !n.startsWith("BEATS")) names.add(f.getName());
        }
        java.util.Collections.sort(names);
        c.addAll(names);
        return c;
    }

    private String musicLabel() {
        String m = prefs().getString("music", "off");
        if (m.equals("off")) return T("Off");
        if (m.equals("random")) return T("Random radio");
        return T("Radio") + " " + m;
    }

    private static File ci(File dir, String name) {
        File[] l = dir == null ? null : dir.listFiles();
        if (l != null) for (File f : l) if (f.getName().equalsIgnoreCase(name)) return f;
        return null;
    }

    private static final byte[] XKEY = new byte[16];
    static {
        int[] t = { 0xea, 0x3b, 0xc6, 0xa2, 0x9e, 0xad, 0x12, 0xf4, 0x40, 0xb9, 0xdd, 0x28, 0x91, 0xe5, 0xf1, 0xfe };
        for (int i = 0; i < 16; i++) XKEY[i] = (byte) (t[i] ^ i);
    }

    /** One track of a radio pack: the game's streams are XOR-encrypted by the file position, so they are decrypted as they are read. */
    @android.annotation.SuppressLint("NewApi")
    static class XorSource extends android.media.MediaDataSource {
        private final java.io.RandomAccessFile f; private final long start, len;
        XorSource(File file, long start, long len) throws java.io.IOException {
            f = new java.io.RandomAccessFile(file, "r"); this.start = start; this.len = Math.max(0, Math.min(len, f.length() - start));
        }
        @Override public synchronized int readAt(long pos, byte[] buf, int off, int size) throws java.io.IOException {
            if (pos >= len) return -1;
            int n = (int) Math.min(size, len - pos);
            f.seek(start + pos);
            int r = f.read(buf, off, n);
            for (int i = 0; i < r; i++) buf[off + i] ^= XKEY[(int) ((start + pos + i) & 15)];
            return r;
        }
        @Override public long getSize() { return len; }
        @Override public void close() throws java.io.IOException { f.close(); }
    }

    private static int le32(byte[] b, int o) { return (b[o] & 255) | (b[o + 1] & 255) << 8 | (b[o + 2] & 255) << 16 | (b[o + 3] & 255) << 24; }

    private static byte[] readAll(File f) throws java.io.IOException {
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(f, "r")) { byte[] b = new byte[(int) r.length()]; r.readFully(b); return b; }
    }

    private void startMusic() {
        stopMusic();
        String m = prefs().getString("music", "off");
        if (m.equals("off")) return;
        java.util.List<String> c = musicChoices();
        if (m.equals("random")) {
            if (c.size() <= 2) return;
            m = c.get(2 + new java.util.Random().nextInt(c.size() - 2));
        }
        try {
            File streams = streamsDir();
            File g = GameActivity.findGameDir();
            File cfg = ci(ci(g, "audio"), "CONFIG");
            File packFile = ci(streams, m);
            File paks = ci(cfg, "STRMPAKS.DAT"), lookup = ci(cfg, "TRAKLKUP.DAT");
            if (packFile == null || paks == null || lookup == null) { GameActivity.log("launcher music: missing " + m + " / STRMPAKS.DAT / TRAKLKUP.DAT"); return; }
            byte[] pk = readAll(paks), tk = readAll(lookup);
            int pack = -1;
            for (int i = 0; i + 16 <= pk.length; i += 16) {
                int e = 0; while (e < 9 && pk[i + e] != 0) e++;
                if (new String(pk, i, e).equalsIgnoreCase(m)) { pack = i / 16; break; }
            }
            if (pack < 0) { GameActivity.log("launcher music: " + m + " is not in STRMPAKS.DAT"); return; }
            java.util.ArrayList<int[]> tracks = new java.util.ArrayList<>();
            for (int i = 0; i + 12 <= tk.length; i += 12)
                if ((tk[i] & 255) == pack && le32(tk, i + 8) > 200000) tracks.add(new int[] { le32(tk, i + 4), le32(tk, i + 8) });
            if (tracks.isEmpty()) { GameActivity.log("launcher music: no tracks for " + m); return; }
            int[] t = tracks.get(new java.util.Random().nextInt(tracks.size()));
            final android.media.MediaPlayer mp = new android.media.MediaPlayer();
            mp.setDataSource(new XorSource(packFile, (t[0] & 0xffffffffL) + 8068, t[1] & 0xffffffffL)); // the track's header is 8068 bytes
            float v = new float[] { 0.25f, 0.55f, 1f }[pi("musicvol", 1)];
            mp.setVolume(v, v);
            mp.setOnPreparedListener(p -> p.start());
            mp.setOnCompletionListener(p -> { if (music == p) startMusic(); }); // the next track of the radio
            mp.setOnErrorListener((p, w, x) -> { GameActivity.log("launcher music: error " + w + "/" + x); return true; });
            mp.prepareAsync();
            music = mp; playing = m;
            GameActivity.log("launcher music: " + m + " track at " + t[0] + " (" + t[1] + " bytes)");
        } catch (Throwable ex) {
            GameActivity.log("launcher music: " + ex);
            music = null;
        }
    }

    private void stopMusic() {
        if (music != null) {
            try { music.stop(); } catch (Exception ex) { }
            try { music.release(); } catch (Exception ex) { }
            music = null;
        }
    }

    @Override protected void onDestroy() { stopMusic(); mpCloseLobby(); mpStopFinder(); super.onDestroy(); }

    private void backToGame() {
        Intent in = new Intent(this, GameActivity.class);
        in.addFlags(Intent.FLAG_ACTIVITY_REORDER_TO_FRONT | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        startActivity(in);
        finish();
    }

    private String T(String en) { return L.t(this, en); }

    private boolean accepted() { return getSharedPreferences("recomp", MODE_PRIVATE).getBoolean("aviso_aceptado", false); }

    private float dp(float v) { return v * getResources().getDisplayMetrics().density; }
    private float sp(float v) { return v * getResources().getDisplayMetrics().scaledDensity; }

    private TextView text(String s, float size, int color, boolean bold, int gravity) {
        TextView t = new TextView(this);
        t.setText(s); t.setTextSize(size); t.setTextColor(color); t.setGravity(gravity);
        t.setTypeface(Typeface.create(bold ? "sans-serif-black" : "sans-serif", Typeface.NORMAL));
        return t;
    }

    private void clear() {
        if (bgAnim != null) { bgAnim.cancel(); bgAnim = null; }
        root.removeAllViews();
    }

    // ------------------------------------------------------------------------------------ advertencia
    private void showWarning() {
        clear(); state = ST_WARNING;
        ScrollView sv = new ScrollView(this);
        sv.setFillViewport(true);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setGravity(Gravity.CENTER_HORIZONTAL);
        int pad = (int) dp(24);
        col.setPadding(pad, (int) dp(8), pad, (int) dp(12));
        int red = Color.rgb(222, 20, 20);
        col.addView(text("ADVERTENCIA", 34, red, true, Gravity.CENTER));
        col.addView(text("SANCORE", 26, Color.WHITE, true, Gravity.CENTER));
        col.addView(rule());
        col.addView(text("Bienvenido a SANCORE.", 16, Color.WHITE, false, Gravity.CENTER));
        col.addView(text("SANCORE es una adaptación independiente en desarrollo, cuyo objetivo es permitir ejecutar y disfrutar la versión de PC de Grand Theft Auto: San Andreas en dispositivos Android.", 14, Color.WHITE, false, Gravity.CENTER));
        col.addView(text("LO QUE DEBES SABER", 18, red, true, Gravity.CENTER));
        String[] items = {
            "SANCORE NO incluye el juego original Grand Theft Auto: San Andreas.",
            "SANCORE no incluye archivos originales del juego, como ejecutables, modelos, texturas, sonidos o música.",
            "El usuario debe proporcionar sus propios archivos del juego, obtenidos legalmente.",
            "No incluye todos los mods de PC ni garantiza su compatibilidad.",
            "No garantiza el funcionamiento en todos los dispositivos Android.",
            "Las funciones, controles y características pueden cambiar durante el desarrollo." };
        for (String it : items) col.addView(text("-  " + it, 13, Color.WHITE, false, Gravity.START));
        col.addView(text("SOBRE EL PROYECTO", 18, red, true, Gravity.CENTER));
        col.addView(text("Las imágenes, menús y características mostradas pueden ser ilustrativas y no representar funciones terminadas.", 13, Color.WHITE, false, Gravity.CENTER));
        col.addView(text("SANCORE es un proyecto independiente y no está afiliado, patrocinado ni respaldado por Rockstar Games o Take-Two Interactive. Grand Theft Auto y sus elementos originales pertenecen a sus respectivos propietarios.", 12, Color.LTGRAY, false, Gravity.CENTER));
        col.addView(rule());
        col.addView(text("Al continuar, confirmas que has leído este aviso y comprendes que se trata de un proyecto en desarrollo.", 13, Color.WHITE, true, Gravity.CENTER));
        col.addView(text("Gracias por apoyar el proyecto.", 14, red, true, Gravity.CENTER));
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL); row.setGravity(Gravity.CENTER);
        TextView ok = button("ACEPTO Y CONTINUAR", Color.WHITE, Color.WHITE);
        TextView no = button("SALIR", Color.GRAY, Color.GRAY);
        ok.setOnClickListener(v -> { getSharedPreferences("recomp", MODE_PRIVATE).edit().putBoolean("aviso_aceptado", true).apply(); showMenu(); });
        no.setOnClickListener(v -> finish());
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams((int) dp(240), (int) dp(46));
        lp.setMargins((int) dp(10), (int) dp(14), (int) dp(10), 0);
        row.addView(ok, lp); row.addView(no, new LinearLayout.LayoutParams(lp));
        col.addView(row);
        for (int i = 0; i < col.getChildCount(); i++) {
            View c = col.getChildAt(i);
            if (c instanceof TextView) ((TextView) c).setPadding(0, (int) dp(3), 0, (int) dp(3));
        }
        sv.addView(col, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        root.addView(sv, new FrameLayout.LayoutParams(-1, -1));
    }

    private View rule() {
        View v = new View(this); v.setBackgroundColor(Color.WHITE);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, (int) dp(2));
        lp.setMargins(0, (int) dp(6), 0, (int) dp(6)); v.setLayoutParams(lp);
        return v;
    }

    private TextView button(String s, int fg, int stroke) {
        TextView t = text(s, 15, fg, true, Gravity.CENTER);
        GradientDrawable g = new GradientDrawable(); g.setColor(Color.BLACK); g.setStroke((int) dp(3), stroke);
        t.setBackground(g); t.setClickable(true);
        return t;
    }

    // ------------------------------------------------------------------------------------ menu
    // Disenio de 1344x756 (la maqueta): todo se coloca en esas coordenadas y se escala con el fondo.
    private String[] main = { "Story Mode", "Settings", "Exit" };   // "Continue" is added when there is a save
    private int continueSlot;                                  // the newest save's file number (GTASAsf<n>.b), 0 if none
    private boolean animIn;                                    // the items come in with the menu's entrance
    private static final String[] TABS = { "CONTROLS", "GAME", "DISPLAY", "GRAPHICS", "AUDIO", "SAVES", "OPTIONS" };
    private static float[] tabX(int i) { float w = (946f - 6 * 4f) / 7f; return new float[] { 354 + i * (w + 4), 354 + i * (w + 4) + w }; }
    private static final String[] RES_NAMES = { "Auto", "640x480", "800x600", "1280x720", "1600x720" };
    private static final String[] OPACITY = { "40%", "60%", "80%", "100%" };
    private static final String[] SENS = { "Low", "Medium", "High" };
    private static final String[] ONOFF = { "Off", "On" };
    private static final String[] MUSICVOL = { "Low", "Medium", "High" };
    private static final String[] MSAA = { "Off", "2x", "4x" };
    private static final String[] CSIZE = { "Small", "Normal", "Large", "Extra Large" };
    private static final String[] RESQ = { "Automatic", "720p", "1080p" };
    private static final String[] AUTOMAN = { "Automatic", "Manual" };
    private static final String[] FPSL = { "30", "45", "60", "90", "120", "Automatic" };
    private static final String[] DRAWD = { "By quality", "Very short", "Short", "Medium", "Long", "Very long", "Maximum" };
    private static final String[] GQ = { "Low", "Medium", "High", "Automatic" };
    private static final String[] FPSCAP = { "Game default", "30", "45", "60", "Unlimited" };

    private float K, OX, OY;
    private int selected = 0, tab = 0;
    private boolean inSettings;
    private FrameLayout ui;
    private MenuItem[] mainItems = new MenuItem[4];

    private float X(float v) { return OX + v * K; }
    private float Y(float v) { return OY + v * K; }

    private SharedPreferences prefs() { return getSharedPreferences("recomp", MODE_PRIVATE); }

    /** Una fila de texto con el fondo blanco inclinado de la maqueta; la barra entra deslizandose al seleccionarla. */
    class MenuItem extends View {
        final String label; boolean sel; float prog;
        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        MenuItem(String l) { super(MenuActivity.this); label = l; p.setTypeface(Typeface.create("sans-serif-medium", Typeface.BOLD)); p.setTextAlign(Paint.Align.CENTER); }
        void setSel(boolean on, boolean animate) {
            sel = on;
            if (!animate) { prog = on ? 1f : 0f; invalidate(); return; }
            ValueAnimator va = ValueAnimator.ofFloat(prog, on ? 1f : 0f);
            va.setDuration(on ? 220 : 140);
            va.setInterpolator(new android.view.animation.DecelerateInterpolator());
            va.addUpdateListener(a -> { prog = (Float) a.getAnimatedValue(); invalidate(); });
            va.start();
        }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), sk = 10 * K;
            if (prog > 0f) {
                float bw = w * prog;
                Path pa = new Path(); pa.moveTo(sk, 0); pa.lineTo(bw, 0); pa.lineTo(bw - sk, h); pa.lineTo(0, h); pa.close();
                p.setColor(Color.WHITE); p.setAlpha((int) (255 * Math.min(1f, prog * 1.6f))); c.drawPath(pa, p); p.setAlpha(255);
            }
            p.setTextSize(25 * K);
            int dark = prog > 0.55f ? 1 : 0;
            p.setColor(dark == 1 ? Color.BLACK : Color.WHITE);
            if (dark == 0) p.setShadowLayer(4, 0, 2, Color.argb(200, 0, 0, 0)); else p.clearShadowLayer();
            c.drawText(label, w / 2, h / 2 + 8.5f * K, p);
        }
    }

    /** El save mas reciente (GTASAsf1..8.b en la carpeta de usuario del motor): su numero, o 0 si no hay. */
    private int newestSave() {
        File dir = new File(getExternalFilesDir(null), "user");
        int best = 0; long when = 0;
        for (int i = 1; i <= 8; i++) {
            File f = new File(dir, "GTASAsf" + i + ".b");
            if (f.isFile() && f.length() > 1000 && f.lastModified() >= when) { when = f.lastModified(); best = i; }
        }
        return best;
    }

    /** Saves that show up in GTASA-saves or in the game's own "GTA San Andreas User Files" are copied in when the game does not have them yet. */
    private void autoImport() {
        try {
            File user = userDir(); user.mkdirs();
            File[] from = { backupDir(), new File(GameActivity.findGameDirOrNull(), "GTA San Andreas User Files") };
            for (File dir : from) {
                File[] l = dir.listFiles();
                if (l == null) continue;
                for (File f : l) {
                    File to = new File(user, f.getName());
                    if (!isSave(f) || to.exists() || prefs().getStringSet("mpdel", new java.util.HashSet<String>()).contains(f.getName())) continue;
                    try (java.io.InputStream in = new java.io.FileInputStream(f); java.io.OutputStream out = new java.io.FileOutputStream(to)) {
                        byte[] buf = new byte[65536]; int r;
                        while ((r = in.read(buf)) > 0) out.write(buf, 0, r);
                    }
                }
            }
        } catch (Exception e) { /* nothing to import */ }
    }

    /** The play time kept in a save (the game's clock, at 0x94 of its first block, after the 5-byte tag), as "12 h 34 min"; "" if unreadable. */
    static String playTime(Context c, File save) {
        try (java.io.RandomAccessFile r = new java.io.RandomAccessFile(save, "r")) {
            byte[] b = new byte[4];
            r.seek(5 + 0x94); r.readFully(b);
            long ms = (b[0] & 255L) | (b[1] & 255L) << 8 | (b[2] & 255L) << 16 | (b[3] & 255L) << 24;
            long min = ms / 60000;
            if (min <= 0 || min > 100000) return "";
            return L.t(c, "Last game") + ": " + (min / 60) + " h " + (min % 60) + " min";
        } catch (Exception e) { return ""; }
    }

    static String lastGameTime(Context c) {
        File dir = new File(c.getExternalFilesDir(null), "user");
        File best = null;
        for (int i = 1; i <= 8; i++) {
            File f = new File(dir, "GTASAsf" + i + ".b");
            if (f.isFile() && f.length() > 1000 && (best == null || f.lastModified() >= best.lastModified())) best = f;
        }
        return best == null ? "" : playTime(c, best);
    }

    private void showMenu() {
        clear(); state = ST_MENU;
        autoImport();
        if (!settingsOnly) startMusic();
        continueSlot = newestSave();
        main = continueSlot > 0 ? new String[] { "Continue", "Story Mode", "Multiplayer", "Achievements", "Settings", "Exit" } : new String[] { "Story Mode", "Multiplayer", "Achievements", "Settings", "Exit" };
        mainItems = new MenuItem[main.length];
        if (selected >= main.length) selected = 0;
        animIn = true;
        final ImageView bg = new ImageView(this);
        bg.setImageResource(R.drawable.menu_bg_wide);
        bg.setScaleType(ImageView.ScaleType.CENTER_CROP);
        root.addView(bg, new FrameLayout.LayoutParams(-1, -1));
        ui = new FrameLayout(this);
        root.addView(ui, new FrameLayout.LayoutParams(-1, -1));
        root.post(() -> {
            float W = root.getWidth(), H = root.getHeight();
            if (W == 0) return;
            K = Math.max(W / 2064f, H / 756f); OX = (W - 1344f * K) / 2f; OY = (H - 756f * K) / 2f;
            buildUi();
        });
        bg.setAlpha(0f); bg.animate().alpha(1f).setDuration(700).start();
        // el fondo respira despacio, como el menu de la Definitive Edition
        bgAnim = ValueAnimator.ofFloat(0f, 1f);
        bgAnim.setDuration(16000); bgAnim.setRepeatMode(ValueAnimator.REVERSE); bgAnim.setRepeatCount(ValueAnimator.INFINITE);
        bgAnim.setInterpolator(new android.view.animation.AccelerateDecelerateInterpolator());
        bgAnim.addUpdateListener(a -> {
            float t = (Float) a.getAnimatedValue();
            bg.setScaleX(1.0f + 0.06f * t); bg.setScaleY(1.0f + 0.06f * t);
            bg.setTranslationX(-root.getWidth() * 0.012f * t); bg.setTranslationY(-root.getHeight() * 0.008f * t);
        });
        bgAnim.start();
    }

    private void buildUi() {
        ui.removeAllViews();
        boolean enter = animIn; animIn = false;
        for (int i = 0; i < main.length; i++) {
            if (settingsOnly) break;
            final int idx = i;
            MenuItem t = new MenuItem(T(main[i]));
            t.setSel(i == selected, false);
            t.setOnTouchListener((v, ev) -> {
                if (ev.getAction() == MotionEvent.ACTION_DOWN) { select(idx); }
                if (ev.getAction() == MotionEvent.ACTION_UP) { activate(idx); }
                return true;
            });
            mainItems[i] = t;
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams((int) (200 * K), (int) (36 * K));
            lp.leftMargin = (int) X(72); lp.topMargin = (int) (Y(680 - (main.length - 1 - i) * 45) - 18 * K);
            ui.addView(t, lp);
            if (enter) { // entran de uno en uno desde la izquierda
                t.setAlpha(0f); t.setTranslationX(-70 * K);
                t.animate().alpha(1f).translationX(0).setStartDelay(350 + i * 90L).setDuration(380)
                    .setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f)).start();
            }
        }
        String pt = (!settingsOnly && continueSlot > 0) ? lastGameTime(this) : "";
        if (!pt.isEmpty()) { // above the first row: how long the newest save has been played
            TextView t = cell(pt, 15, Color.WHITE, Gravity.START, true);
            t.setShadowLayer(4, 0, 2, Color.BLACK);
            place(t, 72, 680 - (main.length - 1) * 45 - 44, 400, 680 - (main.length - 1) * 45 - 20);
            if (enter) slideIn(t, -40, 0, 300);
        }
        if (inSettings) buildSettings();
    }

    private void select(int idx) {
        for (int i = 0; i < mainItems.length; i++)
            if (mainItems[i] != null && mainItems[i].sel != (i == idx)) mainItems[i].setSel(i == idx, true);
        selected = idx;
    }

    /** Entrada suave de un elemento del panel: aparece deslizandose. */
    private void slideIn(View v, float dx, float dy, long delay) {
        v.setAlpha(0f); v.setTranslationX(dx * K); v.setTranslationY(dy * K);
        v.animate().alpha(1f).translationX(0).translationY(0).setStartDelay(delay).setDuration(320)
            .setInterpolator(new android.view.animation.DecelerateInterpolator(1.5f)).start();
    }

    private TextView cell(String s, float size, int color, int gravity, boolean bold) {
        TextView t = new TextView(this);
        t.setText(s); t.setTextColor(color); t.setGravity(gravity | Gravity.CENTER_VERTICAL);
        t.setTextSize(android.util.TypedValue.COMPLEX_UNIT_PX, size * K);
        t.setTypeface(Typeface.create("sans-serif-medium", bold ? Typeface.BOLD : Typeface.NORMAL));
        t.setIncludeFontPadding(false);
        return t;
    }

    private void place(View v, float x0, float y0, float x1, float y1) {
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams((int) ((x1 - x0) * K), (int) ((y1 - y0) * K));
        lp.leftMargin = (int) X(x0); lp.topMargin = (int) Y(y0);
        ui.addView(v, lp);
    }

    private static final int TAN = Color.rgb(200, 188, 150);

    private boolean settingsFresh;  // the panel has just opened: tabs and rows slide in

    private void buildSettings() {
        boolean fresh = settingsFresh; settingsFresh = false;
        for (int i = 0; i < TABS.length; i++) {
            final int ti = i;
            TextView t = cell(T(TABS[i]), 13.5f, i == tab ? Color.BLACK : TAN, Gravity.CENTER, true);
            t.setBackgroundColor(i == tab ? Color.WHITE : Color.argb(235, 62, 42, 24));
            t.setOnClickListener(v -> { tab = ti; buildUi(); });
            place(t, tabX(i)[0], 30, tabX(i)[1], 70);
            if (fresh) slideIn(t, 0, -40, 120 + i * 60L);
        }
        final String[][] rows = rowsFor(tab);
        for (int i = 0; i < rows.length; i++) {
            final int ri = i;
            float y0 = 78 + i * 47.7f, y1 = y0 + 47.7f;
            FrameLayout row = new FrameLayout(this);
            row.setBackgroundColor(i % 2 == 0 ? Color.argb(205, 78, 56, 30) : Color.argb(215, 38, 27, 16));
            TextView l = cell(T(rows[i][0]), 13.5f, TAN, Gravity.START, true);
            l.setPadding((int) (19 * K), 0, 0, 0);
            row.addView(l, new FrameLayout.LayoutParams(-1, -1));
            if (rows[i].length > 1 && rows[i][1] != null) {
                boolean cyc = rows[i].length > 2;
                TextView v = cell(cyc ? "< " + T(rows[i][1]) + " >" : T(rows[i][1]), 13.5f, Color.WHITE, Gravity.END, true);
                v.setPadding(0, 0, (int) (19 * K), 0);
                row.addView(v, new FrameLayout.LayoutParams(-1, -1));
            }
            row.setOnClickListener(v -> rowTapped(tab, ri));
            place(row, 354, y0, 762, y1);
            slideIn(row, 60, 0, (fresh ? 380 : 0) + i * 45L);
        }
    }

    private int pi(String k, int d) { return prefs().getInt(k, d); }

    /** Filas de cada pestana: {nombre, valor, "ciclo"} (con 3er elemento = se cambia tocando la fila). */
    private String[][] rowsFor(int t) {
        switch (t) {
            case 0: return new String[][] {
                { "Controls Opacity", OPACITY[pi("opacity", 1)], "c" },
                { "Controls Size", CSIZE[pi("csize", 1)], "c" },
                { "Camera Sensitivity", SENS[pi("camsens", 1)], "c" },
                { "Edit Layout (move / resize buttons)", "Open" },
                { "Restore Defaults", null } };
            case 1: return new String[][] {
                { "Keep Screen On", ONOFF[pi("keepon", 1)], "c" },
                { "Hide Mission Icons", ONOFF[pi("hidemission", 0)], "c" },
                { "Game Folder", shortDir() },
                { "Language", L.lang(this) == 1 ? "Español" : "English", "c" },
                { "Subtitles / HUD", "In-game menu" },
                { "Auto Aim", ONOFF[pi("autoaim", 0)], "c" } };
            case 2: return new String[][] {
                { "Show FPS", ONOFF[pi("showfps", 0)], "c" },
                { "Show Temperature (battery)", ONOFF[pi("showtemp", 0)], "c" },
                { "Show RAM", ONOFF[pi("showram", 0)], "c" },
                { "Show Phone Model", ONOFF[pi("showdev", 0)], "c" },
                { "FXAA", ONOFF[pi("fxaa", 0)], "c" },
                { "Anti-Aliasing (MSAA)", MSAA[pi("msaa", 0)], "c" },
                { "Restore Defaults", null } };
            case 3: return new String[][] {
                { "Resolution", RESQ[pi("resq", 0)], "c" },
                { "Image scaling", AUTOMAN[pi("scalem", 0)], "c" },
                { "Fullscreen cutscenes", ONOFF[pi("cutfull", 1)], "c" },
                { "Aspect ratio correction", ONOFF[pi("aspfix", 1)], "c" },
                { "Automatic screen adaptation", ONOFF[pi("autoadapt", 1)], "c" },
                { "FPS Limit", FPSL[pi("fpsl", 2)], "c" },
                { "Vertical sync", ONOFF[pi("vsync", 1)], "c" },
                { "Graphics quality", GQ[pi("gq", 3)], "c" },
                { "Draw distance", DRAWD[pi("drawd", 0)], "c" },
                { "Automatic optimization", ONOFF[pi("autoopt", 1)], "c" },
                { "Restore Defaults", null } };
            case 4: return new String[][] {
                { "Launcher Music", musicLabel(), "c" },
                { "Launcher Music Volume", MUSICVOL[pi("musicvol", 1)], "c" },
                { "Volume, Radio, Effects", "In-game menu" } };
            case 5: return new String[][] {
                { "Saved Games in the game", String.valueOf(countSaves(userDir())) },
                { "Saved Games in GTASA-saves", String.valueOf(countSaves(backupDir())) },
                { "Export Saves  (game  >  GTASA-saves)", "Export" },
                { "Import Saves  (GTASA-saves  >  game)", "Import" } };
            default: return new String[][] {
                { "Debug Log", ONOFF[pi("trace", 1)], "c" },
                { "Logs Folder", "GTASA-recomp-logs" },
                { "Restore Defaults", null } };
        }
    }

    private File userDir() { return new File(getExternalFilesDir(null), "user"); }
    private File backupDir() { return new File(Environment.getExternalStorageDirectory(), "GTASA-saves"); }

    private static boolean isSave(File f) { return f.isFile() && f.getName().matches("(?i)GTASAsf[0-9]+\\.b"); }

    private int countSaves(File dir) {
        File[] l = dir.listFiles(); int n = 0;
        if (l != null) for (File f : l) if (isSave(f)) n++;
        return n;
    }

    /** Copia los GTASAsf*.b de una carpeta a otra; devuelve cuantos. */
    private int copySaves(File from, File to) {
        File[] l = from.listFiles(); int n = 0;
        if (l == null) return 0;
        to.mkdirs();
        for (File f : l) {
            if (!isSave(f)) continue;
            try (java.io.InputStream in = new java.io.FileInputStream(f); java.io.OutputStream out = new java.io.FileOutputStream(new File(to, f.getName()))) {
                byte[] buf = new byte[65536]; int r;
                while ((r = in.read(buf)) > 0) out.write(buf, 0, r);
                n++;
            } catch (Exception e) {
                Toast.makeText(this, "No pude copiar " + f.getName() + ": " + e.getMessage(), Toast.LENGTH_LONG).show();
            }
        }
        return n;
    }

    private String shortDir() {
        File d = GameActivity.findGameDir();
        return d == null ? "Not found" : d.getName();
    }

    private void rowTapped(int t, int r) {
        SharedPreferences.Editor e = prefs().edit();
        String key = null; int n = 0; int def = 0;
        if (t == 0 && r == 0) { key = "opacity"; n = 4; def = 1; }
        else if (t == 0 && r == 1) { key = "csize"; n = 4; def = 1; }
        else if (t == 0 && r == 2) { key = "camsens"; n = 3; def = 1; }
        else if (t == 0 && r == 3) { startActivity(new Intent(this, EditControlsActivity.class)); return; }
        else if (t == 1 && r == 0) { key = "keepon"; n = 2; def = 1; }
        else if (t == 1 && r == 1) { key = "hidemission"; n = 2; def = 0; }
        else if (t == 1 && r == 2) { pickGameFolder(); return; }
        else if (t == 1 && r == 3) {
            e.putInt("lang", 1 - L.lang(this)).apply();
            if (settingsOnly) Toast.makeText(this, T("Restart the game to apply"), Toast.LENGTH_SHORT).show();
            buildUi(); return;
        }
        else if (t == 4 && r == 0) { // the next radio of the game for the launcher's music
            java.util.List<String> c = musicChoices();
            int i = c.indexOf(prefs().getString("music", "off"));
            e.putString("music", c.get((i + 1) % c.size())).apply();
            startMusic(); buildUi(); return;
        }
        else if (t == 4 && r == 1) { key = "musicvol"; n = 3; def = 1; }
        else if (t == 1 && r == 5) { key = "autoaim"; n = 2; def = 0; }
        else if (t == 2 && r == 0) { key = "showfps"; n = 2; def = 0; }
        else if (t == 2 && r == 1) { key = "showtemp"; n = 2; def = 0; }
        else if (t == 2 && r == 2) { key = "showram"; n = 2; def = 0; }
        else if (t == 2 && r == 3) { key = "showdev"; n = 2; def = 0; }
        else if (t == 2 && r == 4) { key = "fxaa"; n = 2; def = 0; }
        else if (t == 2 && r == 5) { key = "msaa"; n = 3; def = 0; }
        else if (t == 3 && r == 0) { key = "resq"; n = 3; def = 0; }
        else if (t == 3 && r == 1) { key = "scalem"; n = 2; def = 0; }
        else if (t == 3 && r == 2) { key = "cutfull"; n = 2; def = 1; }
        else if (t == 3 && r == 3) { key = "aspfix"; n = 2; def = 1; }
        else if (t == 3 && r == 4) { key = "autoadapt"; n = 2; def = 1; }
        else if (t == 3 && r == 5) { key = "fpsl"; n = 6; def = 2; }
        else if (t == 3 && r == 6) { key = "vsync"; n = 2; def = 1; }
        else if (t == 3 && r == 7) { key = "gq"; n = 4; def = 3; }
        else if (t == 3 && r == 8) { key = "drawd"; n = 7; def = 0; }
        else if (t == 3 && r == 10) { key = "autoopt"; n = 2; def = 1; }
        else if (t == 5 && r == 2) {
            int c = copySaves(userDir(), backupDir());
            Toast.makeText(this, c > 0 ? c + (L.lang(this) == 1 ? " partida(s) exportadas a GTASA-saves" : " save(s) exported to GTASA-saves") : (L.lang(this) == 1 ? "No hay partidas guardadas en el juego" : "No saved games in the game"), Toast.LENGTH_LONG).show();
            buildUi(); return;
        }
        else if (t == 5 && r == 3) {
            int c = copySaves(backupDir(), userDir());
            Toast.makeText(this, c > 0 ? c + (L.lang(this) == 1 ? " partida(s) importadas. Ya puedes usar Continuar" : " save(s) imported. You can use Continue now") : (L.lang(this) == 1 ? "Pon tus GTASAsf1.b ... en la carpeta GTASA-saves del almacenamiento" : "Put your GTASAsf1.b ... in the GTASA-saves folder of the storage"), Toast.LENGTH_LONG).show();
            buildUi(); return;
        }
        else if (t == 6 && r == 0) { key = "trace"; n = 2; def = 1; }
        else if ((t == 0 && r == 4) || (t == 2 && r == 6) || (t == 3 && r == 10) || (t == 6 && r == 2)) {
            for (String k : new java.util.ArrayList<>(prefs().getAll().keySet()))
                if (k.startsWith("c_") || java.util.Arrays.asList("opacity", "csize", "camsens", "keepon", "res", "fpscap", "resq", "scalem", "cutfull", "aspfix", "autoadapt", "fpsl", "vsync", "gq", "autoopt", "autoaim", "drawd", "showfps", "showtemp", "showram", "showdev", "fxaa", "msaa", "trace", "hidemission", "music", "musicvol").contains(k)) e.remove(k);
            e.apply();
            Toast.makeText(this, T("Restored"), Toast.LENGTH_SHORT).show(); buildUi(); return;
        }
        if (key != null) {
            e.putInt(key, (prefs().getInt(key, def) + 1) % n).apply();
            if (key.equals("musicvol") && music != null) { float v = new float[] { 0.25f, 0.55f, 1f }[pi("musicvol", 1)]; music.setVolume(v, v); }
            if (settingsOnly) {
                // the graphics that can change with the game running do so now; the rest wait for a restart
                if (java.util.Arrays.asList("fpsl", "vsync", "gq", "drawd", "autoopt").contains(key)) {
                    int[] g = GameActivity.gfx(this);
                    try { GameActivity.nativeApplyGfx(g[0], g[1], g[2], g[3], g[4]); } catch (UnsatisfiedLinkError ex) { }
                    Toast.makeText(this, T("Applied"), Toast.LENGTH_SHORT).show();
                } else if (key.equals("autoaim")) {
                    try { GameActivity.nativeAutoAim(pi("autoaim", 0)); } catch (UnsatisfiedLinkError ex) { }
                    Toast.makeText(this, T("Applied"), Toast.LENGTH_SHORT).show();
                } else Toast.makeText(this, T("Restart the game to apply"), Toast.LENGTH_SHORT).show();
            }
            buildUi();
        }
    }

    private void activate(int idx) {
        select(idx);
        switch (main[idx]) {
            case "Continue": inSettings = false; startGame(continueSlot); break;
            case "Story Mode": inSettings = false; buildUi(); startGame(0); break;
            case "Multiplayer": showMultiplayer(); break;
            case "Achievements": showAchievements(); break;
            case "Settings": if (!inSettings) { inSettings = true; settingsFresh = true; buildUi(); } break;
            case "Exit": finish(); break;
        }
    }

    /** The folder with gta_sa.exe is picked by hand when it is not found by itself. */
    private void pickGameFolder() {
        toast(T("Pick the folder with gta_sa.exe"));
        try {
            startActivityForResult(new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE), 78);
        } catch (Exception e) { toast(T("Could not open the folder picker")); }
    }

    private void gameFolderPicked(android.net.Uri uri) {
        try {
            String id = android.provider.DocumentsContract.getTreeDocumentId(uri); // "primary:Download/GTA..." or "1234-ABCD:GTA"
            int c = id.indexOf(':');
            String vol = c < 0 ? id : id.substring(0, c), rel = c < 0 ? "" : id.substring(c + 1);
            File base = new File(vol.equals("primary") ? "/storage/emulated/0" : "/storage/" + vol, rel);
            File g = GameActivity.walk(base, 2);
            if (g == null) { toast(T("gta_sa.exe is not in that folder")); return; }
            new File(GameActivity.LOG_DIR).mkdirs();
            try (java.io.FileWriter w = new java.io.FileWriter(GameActivity.LOG_DIR + "/last_game_dir.txt")) { w.write(g.getAbsolutePath()); }
            toast(T("Game folder set") + ": " + g.getName());
            buildUi();
        } catch (Exception e) { toast(T("Could not use that folder")); }
    }

    private void startGame(int slot) {
        if (GameActivity.findGameDir() == null) { pickGameFolder(); return; }
        stopMusic();
        Intent in = new Intent(this, GameActivity.class);
        if (slot > 0) in.putExtra("slot", slot);
        startActivity(in);
    }

    // ------------------------------------------------------------------------------------ multijugador
    // Phones with this app on the same Wi-Fi or hotspot. New game -> room settings -> lobby (with an invite code);
    // Load game -> pick a save -> lobby; Join -> type a code; Games -> public rooms found on the network.
    private MenuItem[] mpItems;
    private int mpSel;
    private int mpScreen;                       // 0 main, 1 room settings, 2 load, 3 lobby, 4 public games
    private MpNet.Host mpHost;
    private MpNet.Client mpClient;
    private MpNet.Finder mpFinder;
    private boolean mpIsHost;
    private int mpSlot, mpMaxNow = 4, mpLoadSel, mpCfgSlot;
    private String mpCode = "";
    private java.util.List<MpNet.Player> mpPlayers = new java.util.ArrayList<>();
    private LinearLayout mpList;
    private TextView mpListHead;
    private FrameLayout mpOverlay;
    private static final int GOLD = Color.rgb(236, 190, 70);
    private static final int[] AVC = { Color.rgb(112, 72, 160), Color.rgb(190, 50, 50), Color.rgb(120, 130, 60), Color.rgb(50, 110, 170) };

    private void showMultiplayer() {
        clear(); state = ST_MP; mpScreen = 0;
        root.setBackgroundColor(Color.BLACK);
        final ImageView bg = new ImageView(this);
        bg.setImageResource(R.drawable.menu_bg_mp);
        bg.setScaleType(ImageView.ScaleType.CENTER_CROP);
        root.addView(bg, new FrameLayout.LayoutParams(-1, -1));
        ui = new FrameLayout(this);
        root.addView(ui, new FrameLayout.LayoutParams(-1, -1));
        root.post(() -> {
            float W = root.getWidth(), H = root.getHeight();
            if (W == 0) return;
            K = Math.max(W / 2064f, H / 756f); OX = (W - 1344f * K) / 2f; OY = (H - 756f * K) / 2f;
            buildMultiplayer();
        });
        bg.setAlpha(0f); bg.animate().alpha(1f).setDuration(700).start();
        bgAnim = ValueAnimator.ofFloat(0f, 1f);
        bgAnim.setDuration(16000); bgAnim.setRepeatMode(ValueAnimator.REVERSE); bgAnim.setRepeatCount(ValueAnimator.INFINITE);
        bgAnim.setInterpolator(new android.view.animation.AccelerateDecelerateInterpolator());
        bgAnim.addUpdateListener(an -> {
            float t = (Float) an.getAnimatedValue();
            bg.setScaleX(1.0f + 0.06f * t); bg.setScaleY(1.0f + 0.06f * t);
            bg.setTranslationX(-root.getWidth() * 0.012f * t); bg.setTranslationY(-root.getHeight() * 0.008f * t);
        });
        bgAnim.start();
    }

    private android.content.SharedPreferences mpPrefs() { return getSharedPreferences("recomp", MODE_PRIVATE); }
    private String TB(String en) { String es = L.es(en); return es.equals(en) ? en : es + " / " + en; }
    private String mpName() { String n = mpPrefs().getString("mpname", ""); return n.isEmpty() ? "CJ" : n; }

    private GradientDrawable mpBox(int fill, int stroke, float r) {
        GradientDrawable g = new GradientDrawable(); g.setColor(fill); g.setStroke(Math.max(1, (int) (2 * K)), stroke); g.setCornerRadius(r * K);
        return g;
    }

    private void toast(String s) { android.widget.Toast.makeText(this, s, android.widget.Toast.LENGTH_LONG).show(); }

    /** A button of the multiplayer screens. */
    private TextView mpBtn(String s, int kind, float size, final Runnable r) {   // kind 0 dark, 1 gold, 2 red outline
        int col = kind == 1 ? Color.rgb(40, 28, 6) : Color.WHITE;
        TextView t = cell(s, size, col, Gravity.CENTER, true);
        t.setBackground(kind == 1 ? mpBox(GOLD, Color.rgb(255, 224, 140), 8)
            : kind == 2 ? mpBox(Color.argb(210, 60, 20, 20), Color.rgb(170, 50, 50), 8)
            : mpBox(Color.argb(225, 48, 36, 22), Color.rgb(214, 170, 90), 8));
        if (r != null) t.setOnClickListener(v -> r.run());
        return t;
    }

    private FrameLayout mpPanel(float x0, float y0, float x1, float y1) {
        FrameLayout p = new FrameLayout(this);
        p.setBackground(mpBox(Color.argb(215, 20, 15, 10), Color.argb(255, 120, 92, 45), 12));
        place(p, x0, y0, x1, y1);
        return p;
    }

    private TextView mpAt(FrameLayout p, String s, float size, int color, int gravity, boolean bold, float x, float y, float w, float h) {
        TextView t = cell(s, size, color, gravity, bold);
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams((int) (w * K), (int) (h * K));
        lp.leftMargin = (int) (x * K); lp.topMargin = (int) (y * K);
        p.addView(t, lp);
        return t;
    }

    private View mpAvatar(String name, int idx, float size) {
        byte[] pb = MpNet.photos.get(name);
        android.graphics.Bitmap bm = null;
        try {
            if (pb != null) bm = android.graphics.BitmapFactory.decodeByteArray(pb, 0, pb.length);
            if ((name.equals(mpName()) || (mpOverlay != null && name.equals(mpTmpName))) && photoFile().isFile() && (bm == null || mpOverlay != null))
                bm = android.graphics.BitmapFactory.decodeFile(photoFile().getPath());
        } catch (Exception e) { bm = null; }
        if (bm != null) {
            ImageView iv = new ImageView(this);
            iv.setImageBitmap(circle(bm));
            GradientDrawable g = new GradientDrawable(); g.setShape(GradientDrawable.OVAL); g.setColor(Color.TRANSPARENT);
            g.setStroke(Math.max(1, (int) (2 * K)), GOLD);
            iv.setBackground(g); iv.setScaleType(ImageView.ScaleType.FIT_XY);
            return iv;
        }
        TextView t = cell(name.isEmpty() ? "C" : name.substring(0, 1).toUpperCase(), size * 0.5f, Color.WHITE, Gravity.CENTER, true);
        GradientDrawable g = new GradientDrawable(); g.setShape(GradientDrawable.OVAL); g.setColor(AVC[Math.abs(idx) % AVC.length]);
        g.setStroke(Math.max(1, (int) (2 * K)), GOLD);
        t.setBackground(g);
        return t;
    }

    private int avatarOf(String name) { return name.equals(mpName()) ? mpPrefs().getInt("mpavatar", 0) : name.hashCode(); }

    /** The frame every multiplayer screen shares: back button, title under the logo and the player's name panel. */
    private void mpFrame(String title, String sub, String badge, int badgeColor) {
        ui.removeAllViews(); mpList = null; mpListHead = null; mpOverlay = null;
        TextView back = mpBtn("←  " + T(mpScreen == 0 ? "TO MENU" : "BACK"), 0, 15, this::mpBack);
        place(back, 53, 55, 183, 88); slideIn(back, -30, 0, 100);
        if (title != null) {
            TextView t = cell(title, 25, Color.WHITE, Gravity.CENTER, true);
            t.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
            t.setShadowLayer(7 * K, 0, 0, Color.BLACK);
            place(t, 20, 440, 335, 520); slideIn(t, -40, 0, 150);
            if (sub != null) {
                TextView s = cell(sub, 17, Color.rgb(255, 214, 140), Gravity.CENTER, true);
                s.setShadowLayer(6 * K, 0, 0, Color.BLACK);
                place(s, 20, 522, 335, 575); slideIn(s, -40, 0, 200);
            }
        }
        mpNamePanel(badge, badgeColor);
    }

    private void mpNamePanel(String badge, int badgeColor) {
        FrameLayout panel = new FrameLayout(this);
        panel.setBackground(mpBox(Color.argb(230, 48, 36, 22), Color.rgb(214, 170, 90), 10));
        mpAt(panel, TB("PLAYER NAME"), 12, Color.rgb(210, 200, 185), Gravity.START, false, 20, 10, 200, 22);
        TextView b = mpAt(panel, badge, 10, badgeColor, Gravity.END, true, 190, 10, 185, 22);
        b.setBackground(null);
        TextView nm = mpAt(panel, mpName(), 20, Color.WHITE, Gravity.START, true, 16, 42, 250, 44);
        nm.setPadding((int) (14 * K), 0, (int) (14 * K), 0);
        nm.setBackground(mpBox(Color.argb(255, 30, 24, 17), Color.argb(255, 90, 76, 55), 6));
        FrameLayout.LayoutParams l = (FrameLayout.LayoutParams) nm.getLayoutParams(); l.width = (int) (360 * K);
        mpAt(panel, T("CONFIRM") + "  ✎", 12, Color.rgb(215, 205, 190), Gravity.END, true, 210, 42, 160, 44);
        panel.setOnClickListener(v -> mpEditProfile());
        place(panel, 900, 52, 1292, 157);
        slideIn(panel, 40, 0, 150);
    }

    static final class SaveInfo { String mission = ""; int level = -1; long date; int money = Integer.MIN_VALUE; int minutes; }

    private static int le16(byte[] b, int o) { return (b[o] & 255) | (b[o + 1] & 255) << 8; }

    /** What a save file says about itself: the last mission's name, the area, the play time, when it was saved, and the money. */
    private SaveInfo readSave(File f) {
        SaveInfo si = new SaveInfo(); si.date = f.lastModified();
        try {
            byte[] b = new byte[(int) Math.min(f.length(), 1 << 20)];
            try (java.io.FileInputStream in = new java.io.FileInputStream(f)) { int n = 0, r; while (n < b.length && (r = in.read(b, n, b.length - n)) > 0) n += r; }
            int o = 5;                                   // after the first "BLOCK"
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < 100; i++) { int c = b[o + 4 + i] & 255; if (c == 0) break; if (c >= 32 && c < 127) sb.append((char) c); }
            si.mission = sb.toString().trim();
            si.level = le32(b, o + 0x6c);
            long ms = le32(b, o + 0x94) & 0xFFFFFFFFL; si.minutes = (int) (ms / 60000);
            int y = le16(b, o + 0x11e), mo = le16(b, o + 0x120), d = le16(b, o + 0x124), h = le16(b, o + 0x126), mi = le16(b, o + 0x128);
            if (y >= 2000 && y <= 2100 && mo >= 1 && mo <= 12 && d >= 1 && d <= 31 && h < 24 && mi < 60)
                si.date = new java.util.GregorianCalendar(y, mo - 1, d, h, mi).getTimeInMillis();
            int cnt = 0;
            for (int i = 0; i + 13 <= b.length; i++) {
                if (b[i] == 'B' && b[i + 1] == 'L' && b[i + 2] == 'O' && b[i + 3] == 'C' && b[i + 4] == 'K' && ++cnt == 16) {  // the player-info block
                    int sz = le32(b, i + 5), sc = le32(b, i + 9);
                    if (sz >= 16 && sz <= 256 && Math.abs((long) sc) < 1000000000L) si.money = sc;
                    break;
                }
            }
        } catch (Exception e) { }
        return si;
    }

    // ------------------------------------------------------------ profile photo
    private Runnable mpPhotoDone;

    private File photoFile() { return new File(getFilesDir(), "avatar.jpg"); }

    private android.graphics.Bitmap circle(android.graphics.Bitmap b) {
        int sz = Math.min(b.getWidth(), b.getHeight());
        android.graphics.Bitmap o = android.graphics.Bitmap.createBitmap(sz, sz, android.graphics.Bitmap.Config.ARGB_8888);
        Canvas c = new Canvas(o); Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        c.drawCircle(sz / 2f, sz / 2f, sz / 2f, p);
        p.setXfermode(new android.graphics.PorterDuffXfermode(android.graphics.PorterDuff.Mode.SRC_IN));
        c.drawBitmap(b, (sz - b.getWidth()) / 2f, (sz - b.getHeight()) / 2f, p);
        return o;
    }

    /** The small copy of the photo that goes to the other phones (72 px JPEG), or null. */
    private byte[] mpPhotoBytes() {
        try {
            android.graphics.Bitmap b = android.graphics.BitmapFactory.decodeFile(photoFile().getPath());
            if (b == null) return null;
            android.graphics.Bitmap s = android.graphics.Bitmap.createScaledBitmap(b, 72, 72, true);
            java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream();
            s.compress(android.graphics.Bitmap.CompressFormat.JPEG, 70, o);
            return o.toByteArray();
        } catch (Exception e) { return null; }
    }

    private void mpPickPhoto(Runnable done) {
        mpPhotoDone = done;
        try {
            Intent in = new Intent(Intent.ACTION_GET_CONTENT); in.setType("image/*");
            startActivityForResult(in, 77);
        } catch (Exception e) { toast(T("Could not use that picture")); }
    }

    @Override protected void onActivityResult(int req, int res, Intent data) {
        super.onActivityResult(req, res, data);
        if (req == 78 && res == RESULT_OK && data != null && data.getData() != null) { gameFolderPicked(data.getData()); return; }
        if (req != 77 || res != RESULT_OK || data == null || data.getData() == null) return;
        try {
            android.graphics.BitmapFactory.Options op = new android.graphics.BitmapFactory.Options(); op.inJustDecodeBounds = true;
            try (java.io.InputStream in = getContentResolver().openInputStream(data.getData())) { android.graphics.BitmapFactory.decodeStream(in, null, op); }
            int ss = 1; while (op.outWidth / ss > 1024 && op.outHeight / ss > 1024) ss *= 2;
            op = new android.graphics.BitmapFactory.Options(); op.inSampleSize = ss;
            android.graphics.Bitmap b;
            try (java.io.InputStream in = getContentResolver().openInputStream(data.getData())) { b = android.graphics.BitmapFactory.decodeStream(in, null, op); }
            if (b == null) throw new Exception("bad");
            int sz = Math.min(b.getWidth(), b.getHeight());
            android.graphics.Bitmap sq = android.graphics.Bitmap.createBitmap(b, (b.getWidth() - sz) / 2, (b.getHeight() - sz) / 2, sz, sz);
            android.graphics.Bitmap out = android.graphics.Bitmap.createScaledBitmap(sq, 256, 256, true);
            try (java.io.FileOutputStream fo = new java.io.FileOutputStream(photoFile())) { out.compress(android.graphics.Bitmap.CompressFormat.JPEG, 88, fo); }
            toast(T("Photo saved"));
            if (mpPhotoDone != null) mpPhotoDone.run();
        } catch (Exception e) { toast(T("Could not use that picture")); }
    }

    // ------------------------------------------------------------ main
    private void buildMultiplayer() {
        mpScreen = 0;
        mpFrame(null, null, "●  " + T("LOCAL NETWORK"), Color.rgb(110, 210, 130));
        final String[] names = { "New Game", "Load Game", "Join", "Games" };
        mpItems = new MenuItem[names.length];
        for (int i = 0; i < names.length; i++) {
            final int idx = i;
            MenuItem t = new MenuItem(T(names[i]));
            t.setSel(i == mpSel, false);
            t.setOnTouchListener((v, ev) -> {
                if (ev.getAction() == MotionEvent.ACTION_DOWN) {
                    for (int k = 0; k < mpItems.length; k++) if (mpItems[k].sel != (k == idx)) mpItems[k].setSel(k == idx, true);
                    mpSel = idx;
                }
                if (ev.getAction() == MotionEvent.ACTION_UP) mpActivate(idx);
                return true;
            });
            mpItems[i] = t;
            FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams((int) (200 * K), (int) (36 * K));
            lp.leftMargin = (int) X(72); lp.topMargin = (int) (Y(466 + i * 46.3f) - 18 * K);
            ui.addView(t, lp);
            t.setAlpha(0f); t.setTranslationX(-70 * K);
            t.animate().alpha(1f).translationX(0).setStartDelay(350 + i * 90L).setDuration(380)
                .setInterpolator(new android.view.animation.DecelerateInterpolator(1.6f)).start();
        }
    }

    private void mpActivate(int idx) {
        switch (idx) {
            case 0: mpCfgSlot = 0; mpBuildConfig(); break;
            case 1: mpBuildLoad(); break;
            case 2: mpAskCode(); break;
            case 3: mpBuildGames(); break;
        }
    }

    private void mpBack() {
        if (mpScreen == 1 && mpCfgSlot > 0) { mpBuildLoad(); return; }
        if (mpScreen == 0) { root.setBackgroundColor(Color.BLACK); showMenu(); return; }
        mpCloseLobby(); mpStopFinder();
        root.removeCallbacks(mpTick);
        buildMultiplayer();
    }

    private void mpCloseLobby() {
        if (mpHost != null) { final MpNet.Host h = mpHost; mpHost = null; new Thread(h::close).start(); }
        if (mpClient != null) { mpClient.leave(); mpClient = null; }
    }

    private void mpStopFinder() { if (mpFinder != null) { mpFinder.stop(); mpFinder = null; } }

    // ------------------------------------------------------------ edit profile
    private int mpTmpAvatar;
    private String mpTmpName;

    private void mpEditProfile() {
        if (mpOverlay != null) return;
        mpTmpAvatar = mpPrefs().getInt("mpavatar", 0); mpTmpName = mpName();
        final FrameLayout ov = new FrameLayout(this);
        ov.setBackgroundColor(Color.argb(150, 0, 0, 0));
        ov.setClickable(true);
        ui.addView(ov, new FrameLayout.LayoutParams(-1, -1));
        mpOverlay = ov;
        final FrameLayout save = ui; // place() adds to ui; the overlay holds its own children
        final FrameLayout pan = new FrameLayout(this);
        pan.setBackground(mpBox(Color.argb(240, 22, 17, 12), Color.argb(255, 140, 105, 50), 12));
        FrameLayout.LayoutParams plp = new FrameLayout.LayoutParams((int) (625 * K), (int) (450 * K));
        plp.leftMargin = (int) X(665); plp.topMargin = (int) Y(200);
        ov.addView(pan, plp);
        mpAt(pan, TB("EDIT PROFILE"), 20, GOLD, Gravity.START, true, 26, 14, 400, 34);
        TextView x = mpAt(pan, "✕", 20, Color.rgb(200, 190, 175), Gravity.CENTER, false, 570, 14, 40, 34);
        x.setOnClickListener(v -> mpCloseOverlay());
        mpAt(pan, T("Profile picture"), 19, Color.WHITE, Gravity.START, true, 26, 70, 220, 30);
        mpAt(pan, T("Change name"), 19, Color.WHITE, Gravity.START, true, 241, 70, 340, 30);
        final FrameLayout big = new FrameLayout(this);
        FrameLayout.LayoutParams blp = new FrameLayout.LayoutParams((int) (130 * K), (int) (130 * K)); blp.leftMargin = (int) (36 * K); blp.topMargin = (int) (108 * K);
        pan.addView(big, blp);
        final Runnable showAvatar = () -> { big.removeAllViews(); big.addView(mpAvatar(mpTmpName, mpTmpAvatar, 130), new FrameLayout.LayoutParams(-1, -1)); };
        showAvatar.run();
        TextView ph = mpBtn("\uD83D\uDCF7  " + TB("CHANGE PHOTO"), 1, 12, () -> mpPickPhoto(showAvatar));
        addAt(pan, ph, 16, 246, 170, 38);
        mpAt(pan, TB("SELECT AVATAR"), 12, Color.rgb(190, 180, 165), Gravity.START, false, 26, 292, 200, 22);
        for (int i = 0; i < AVC.length; i++) {
            final int k = i;
            View a = mpAvatar("", k, 46);
            FrameLayout.LayoutParams alp = new FrameLayout.LayoutParams((int) (46 * K), (int) (46 * K)); alp.leftMargin = (int) ((26 + i * 54) * K); alp.topMargin = (int) (318 * K);
            a.setOnClickListener(v -> { mpTmpAvatar = k; showAvatar.run(); });
            if (a instanceof TextView) ((TextView) a).setText(mpTmpName.isEmpty() ? "C" : mpTmpName.substring(0, 1).toUpperCase());
            pan.addView(a, alp);
        }
        mpAt(pan, TB("NICKNAME"), 12, Color.rgb(190, 180, 165), Gravity.START, false, 241, 112, 340, 22);
        final TextView field = mpAt(pan, mpTmpName, 22, Color.WHITE, Gravity.START, true, 241, 138, 360, 52);
        field.setPadding((int) (16 * K), 0, (int) (16 * K), 0);
        field.setBackground(mpBox(Color.argb(255, 30, 24, 17), GOLD, 8));
        mpAt(pan, T("Max. 16 characters"), 12, Color.rgb(160, 150, 135), Gravity.START, false, 241, 196, 340, 22);
        final Runnable ask = () -> askText(T("Player name"), mpTmpName, "CJ", android.text.InputType.TYPE_CLASS_TEXT, 16, val -> {
            if (!val.isEmpty()) { mpTmpName = val; field.setText(val); showAvatar.run(); }
        });
        field.setOnClickListener(v -> ask.run());
        TextView kb = mpBtn("⌨  " + TB("OPEN KEYBOARD"), 0, 14, ask);
        FrameLayout.LayoutParams klp = new FrameLayout.LayoutParams((int) (360 * K), (int) (44 * K)); klp.leftMargin = (int) (241 * K); klp.topMargin = (int) (372 * K);
        pan.addView(kb, klp);
        TextView cancel = mpBtn("✕  " + T("CANCEL"), 2, 16, this::mpCloseOverlay);
        FrameLayout.LayoutParams c1 = new FrameLayout.LayoutParams((int) (305 * K), (int) (34 * K)); c1.leftMargin = (int) X(662); c1.topMargin = (int) Y(668);
        ov.addView(cancel, c1);
        TextView ok = mpBtn("✓  " + TB("SAVE CHANGES"), 1, 16, () -> {
            mpPrefs().edit().putString("mpname", mpTmpName).putInt("mpavatar", mpTmpAvatar).apply();
            mpCloseOverlay();
            mpRedrawCurrent();
        });
        FrameLayout.LayoutParams c2 = new FrameLayout.LayoutParams((int) (305 * K), (int) (34 * K)); c2.leftMargin = (int) X(985); c2.topMargin = (int) Y(668);
        ov.addView(ok, c2);
        ov.setAlpha(0f); ov.animate().alpha(1f).setDuration(200).start();
    }

    private void mpCloseOverlay() { if (mpOverlay != null) { ui.removeView(mpOverlay); mpOverlay = null; } }

    private void mpRedrawCurrent() {
        switch (mpScreen) {
            case 0: buildMultiplayer(); break;
            case 1: mpBuildConfig(); break;
            case 2: mpBuildLoad(); break;
            case 4: mpBuildGames(); break;
            default: break;   // the lobby keeps its room; the name shows next time
        }
    }

    // ------------------------------------------------------------ room settings
    private void mpBuildConfig() {
        mpScreen = 1;
        mpFrame(TB("LOBBY"), T("STORY + MULTIPLAYER") + (mpCfgSlot > 0 ? "\nSLOT " + mpCfgSlot : ""), "●  " + T("HOST"), Color.rgb(110, 210, 130));
        FrameLayout p = mpPanel(665, 200, 1290, 650);
        mpAt(p, "⚙  " + TB("LOBBY SETTINGS"), 20, GOLD, Gravity.START, true, 26, 14, 560, 34);
        // 1: the mode (the only one there is)
        mpRowLabel(p, TB("GAME MODE"), 62);
        TextView mode = mpAt(p, T("STORY MODE + MULTIPLAYER") + "\n" + T("Campaign / Co-op"), 14, Color.WHITE, Gravity.CENTER, true, 270, 62, 335, 46);
        mode.setBackground(mpBox(Color.argb(255, 40, 32, 22), Color.argb(255, 90, 76, 55), 6));
        mpAt(p, "\u25C0", 12, GOLD, Gravity.CENTER, false, 274, 62, 24, 46);
        mpAt(p, "\u25B6", 12, GOLD, Gravity.CENTER, false, 576, 62, 24, 46);
        // 2: public / private
        mpRowLabel(p, TB("SERVER TYPE"), 122);
        final boolean pub = mpPrefs().getBoolean("mppub", true);
        mpPill(p, T("PUBLIC"), pub, 350, 122, 120, () -> { mpPrefs().edit().putBoolean("mppub", true).apply(); mpBuildConfig(); });
        mpPill(p, T("PRIVATE"), !pub, 480, 122, 125, () -> { mpPrefs().edit().putBoolean("mppub", false).apply(); mpBuildConfig(); });
        // friendly fire (kept for the room; combat is not synced yet)
        mpRowLabel(p, TB("FRIENDLY FIRE"), 182);
        final boolean ff = mpPrefs().getBoolean("mpff", true);
        mpPill(p, T("YES"), ff, 350, 182, 120, () -> { mpPrefs().edit().putBoolean("mpff", true).apply(); mpBuildConfig(); });
        mpPill(p, T("NO"), !ff, 480, 182, 125, () -> { mpPrefs().edit().putBoolean("mpff", false).apply(); mpBuildConfig(); });
        // 3: player limit
        mpRowLabel(p, TB("PLAYER LIMIT"), 242);
        final int mx = Math.max(2, Math.min(16, mpPrefs().getInt("mpmax", 4)));
        TextView lt = mpBtn("◀", 0, 16, () -> { mpPrefs().edit().putInt("mpmax", Math.max(2, mx - 1)).apply(); mpBuildConfig(); });
        TextView rt = mpBtn("▶", 0, 16, () -> { mpPrefs().edit().putInt("mpmax", Math.min(16, mx + 1)).apply(); mpBuildConfig(); });
        addAt(p, lt, 350, 242, 50, 46);
        TextView val = mpAt(p, mx + " " + T("PLAYERS"), 17, Color.WHITE, Gravity.CENTER, true, 405, 242, 150, 46);
        addAt(p, rt, 560, 242, 50, 46);
        TextView hint = mpAt(p, T(pub ? "Public: shown in Games to the phones on the same network, and joinable with the code."
            : "Private: only the phones that have the code can join."), 13, Color.rgb(190, 180, 165), Gravity.START | Gravity.TOP, false, 26, 310, 570, 50);
        hint.setSingleLine(false);
        mpAt(p, T("Everyone needs this app on the same Wi-Fi or hotspot."), 13, Color.rgb(190, 180, 165), Gravity.START | Gravity.TOP, false, 26, 364, 570, 40).setSingleLine(false);
        TextView cancel = mpBtn("✕  " + T("CANCEL"), 2, 16, this::mpBack);
        place(cancel, 662, 668, 967, 702);
        TextView create = mpBtn("✓  " + T("CREATE SERVER"), 1, 16, () -> mpOpenLobbyHost(mpCfgSlot));
        place(create, 985, 668, 1290, 702);
        slideIn(p, 0, 30, 150);
    }

    private void addAt(FrameLayout p, View v, float x, float y, float w, float h) {
        FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams((int) (w * K), (int) (h * K)); lp.leftMargin = (int) (x * K); lp.topMargin = (int) (y * K);
        p.addView(v, lp);
    }

    private void mpRowLabel(FrameLayout p, String s, float y) {
        TextView t = mpAt(p, s, 13, Color.rgb(225, 215, 200), Gravity.START, false, 22, y, 240, 46);
        t.setPadding((int) (14 * K), 0, 0, 0);
        t.setBackground(mpBox(Color.argb(120, 30, 24, 17), Color.argb(255, 70, 58, 42), 8));
        FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) t.getLayoutParams(); lp.width = (int) (580 * K);
    }

    private void mpPill(FrameLayout p, String s, boolean on, float x, float y, float w, Runnable r) {
        TextView t = cell(s, 14, on ? GOLD : Color.rgb(170, 160, 145), Gravity.CENTER, true);
        t.setBackground(mpBox(on ? Color.argb(255, 70, 52, 20) : Color.argb(255, 36, 30, 22), on ? GOLD : Color.argb(255, 70, 58, 42), 6));
        t.setOnClickListener(v -> r.run());
        addAt(p, t, x, y, w, 46);
    }

    // ------------------------------------------------------------ load a save, then the lobby
    private int mpSelected = -1;

    private void mpBuildLoad() {
        mpScreen = 2;
        mpFrame(T("LOAD GAME"), null, "●  " + T("LOCAL NETWORK"), Color.rgb(110, 210, 130));
        FrameLayout p = mpPanel(665, 200, 1290, 650);
        final File dir = new File(getExternalFilesDir(null), "user");
        final java.util.ArrayList<Integer> slots = new java.util.ArrayList<>();
        for (int i = 1; i <= 8; i++) { File f = new File(dir, "GTASAsf" + i + ".b"); if (f.isFile() && f.length() > 1000) slots.add(i); }
        if (slots.isEmpty()) {
            mpAt(p, T("There is no saved game"), 18, Color.rgb(200, 190, 175), Gravity.CENTER, true, 20, 180, 585, 60);
            mpSelected = -1;
        } else {
            if (!slots.contains(mpSelected)) mpSelected = newestSave();
            android.widget.ScrollView sv = new android.widget.ScrollView(this);
            sv.setVerticalScrollBarEnabled(false);
            LinearLayout col = new LinearLayout(this); col.setOrientation(LinearLayout.VERTICAL);
            sv.addView(col, new FrameLayout.LayoutParams(-1, -2));
            java.text.DateFormat df = java.text.DateFormat.getDateTimeInstance(java.text.DateFormat.SHORT, java.text.DateFormat.SHORT);
            for (final int sl : slots) {
                File f = new File(dir, "GTASAsf" + sl + ".b");
                boolean on = sl == mpSelected;
                FrameLayout row = new FrameLayout(this);
                row.setBackground(mpBox(Color.argb(on ? 255 : 180, on ? 38 : 28, on ? 30 : 23, on ? 20 : 17), on ? GOLD : Color.argb(255, 70, 58, 42), 8));
                SaveInfo si = readSave(f);
                String ttl = "SLOT " + sl + " - " + (si.mission.isEmpty() ? T("Saved game") : si.mission.toUpperCase());
                mpAt(row, ttl, 17, Color.WHITE, Gravity.START, true, 18, 6, 400, 32);
                String[] lv = { T("Countryside"), "Los Santos", "San Fierro", "Las Venturas" };
                String zone = si.level >= 0 && si.level < lv.length ? lv[si.level] : "";
                String sub = (zone.isEmpty() ? "" : zone + "  •  ") + (si.minutes > 0 ? T("Play time") + ": " + (si.minutes / 60) + " h " + (si.minutes % 60) + " min" : "");
                mpAt(row, sub, 13, Color.rgb(220, 205, 160), Gravity.START, false, 18, 42, 330, 28);
                mpAt(row, T("Date") + ": " + df.format(new java.util.Date(si.date)), 12, Color.rgb(200, 190, 175), Gravity.END, false, 290, 6, 270, 30);
                if (si.money != Integer.MIN_VALUE) mpAt(row, T("Money") + ": $" + String.format(java.util.Locale.US, "%,d", si.money), 13, Color.rgb(140, 215, 140), Gravity.END, true, 300, 42, 260, 28);
                row.setOnClickListener(v -> { mpSelected = sl; mpBuildLoad(); });
                LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, (int) (76 * K)); lp.bottomMargin = (int) (10 * K);
                col.addView(row, lp);
            }
            FrameLayout.LayoutParams slp = new FrameLayout.LayoutParams((int) (585 * K), (int) (410 * K)); slp.leftMargin = (int) (20 * K); slp.topMargin = (int) (20 * K);
            p.addView(sv, slp);
        }
        TextView cancel = mpBtn("✕  " + T("CANCEL"), 2, 16, this::mpBack);
        place(cancel, 662, 668, 967, 702);
        if (mpSelected > 0) {
            TextView ok = mpBtn("✓  " + T("LOAD"), 1, 16, () -> { mpCfgSlot = mpSelected; mpBuildConfig(); });
            place(ok, 985, 668, 1290, 702);
        }
        slideIn(p, 0, 30, 150);
    }

    // ------------------------------------------------------------ the lobby
    private void mpOpenLobbyHost(int slot) {
        String ip = MpNet.bestAddress();
        if (ip == null) { toast(T("Connect to a Wi-Fi or turn on the hotspot first")); return; }
        mpCloseLobby();
        MpNet.Host h = new MpNet.Host(mpName(), mpPrefs().getInt("mpmax", 4), mpPrefs().getBoolean("mppub", true), ip, mpPhotoBytes(), mpLs);
        String err = h.start();
        if (err != null) { toast(T("Could not open the room") + ": " + err); return; }
        mpHost = h; mpIsHost = true; mpSlot = slot; mpCode = h.code; mpMaxNow = h.max;
        mpPlayers = h.players();
        mpBuildLobby();
    }

    private void mpOpenLobbyClient(String ip, String code) {
        mpCloseLobby();
        mpClient = new MpNet.Client(mpLs);
        mpIsHost = false; mpCode = code; mpPlayers = new java.util.ArrayList<>(); mpMaxNow = 2;
        mpClient.join(ip, mpName(), mpPhotoBytes());
        mpBuildLobby();
    }

    private final MpNet.Listener mpLs = new MpNet.Listener() {
        @Override public void onPlayers(final java.util.List<MpNet.Player> l, final int max) {
            runOnUiThread(() -> { mpPlayers = l; mpMaxNow = max; mpFillList(); });
        }
        @Override public void onStart(final String addr) {
            runOnUiThread(() -> { if (mpScreen == 3 && !mpIsHost && mpClient != null) { mpClient = null; mpLaunch(false, newestSave(), addr); } });
        }
        @Override public void onClosed(final String why) {
            runOnUiThread(() -> {
                if (mpScreen != 3 || mpIsHost || mpClient == null) return;
                mpClient = null;
                toast(T(why.equals("full") ? "The room is full" : why.equals("closed") ? "The host closed the room" : "Could not connect to the room"));
                mpBack();
            });
        }
    };

    private void mpBuildLobby() {
        mpScreen = 3;
        mpFrame(TB("LOBBY"), null, mpIsHost ? "●  " + T("HOST") : "●  " + T("CONNECTED"), Color.rgb(110, 210, 130));
        // the invite code (top), tap = copy
        FrameLayout cp = new FrameLayout(this);
        cp.setBackground(mpBox(Color.argb(230, 48, 36, 22), Color.rgb(214, 170, 90), 10));
        mpAt(cp, TB("INVITE CODE"), 12, Color.rgb(210, 200, 185), Gravity.START, false, 20, 10, 300, 22);
        TextView code = mpAt(cp, T("CODE") + ": #" + mpCode, 22, GOLD, Gravity.START, true, 16, 42, 260, 44);
        code.setPadding((int) (10 * K), 0, 0, 0);
        mpAt(cp, "⎘", 22, Color.rgb(215, 205, 190), Gravity.CENTER, false, 285, 42, 40, 44);
        cp.setOnClickListener(v -> {
            try { ((android.content.ClipboardManager) getSystemService(CLIPBOARD_SERVICE)).setPrimaryClip(android.content.ClipData.newPlainText("code", "#" + mpCode)); } catch (Exception e) { }
            toast(T("Code copied"));
        });
        place(cp, 551, 52, 885, 157); slideIn(cp, 0, -20, 200);
        FrameLayout p = mpPanel(665, 200, 1290, 650);
        mpListHead = mpAt(p, "", 15, GOLD, Gravity.START, true, 20, 12, 585, 30);
        android.widget.ScrollView sv = new android.widget.ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        mpList = new LinearLayout(this); mpList.setOrientation(LinearLayout.VERTICAL);
        sv.addView(mpList, new FrameLayout.LayoutParams(-1, -2));
        FrameLayout.LayoutParams slp = new FrameLayout.LayoutParams((int) (585 * K), (int) (390 * K)); slp.leftMargin = (int) (20 * K); slp.topMargin = (int) (50 * K);
        p.addView(sv, slp);
        TextView cancel = mpBtn("✕  " + T("CANCEL"), 2, 16, this::mpBack);
        place(cancel, 662, 668, 967, 702);
        if (mpIsHost) {
            TextView go = mpBtn("▶  " + T("START GAME"), 1, 16, () -> {
                final MpNet.Host h = mpHost; if (h == null) return;
                mpHost = null;
                new Thread(() -> { h.startGame(); runOnUiThread(() -> mpLaunch(true, mpSlot, "")); }).start();
            });
            place(go, 985, 668, 1290, 702);
        } else {
            TextView w = mpBtn(T("WAITING FOR THE HOST") + "…", 0, 14, null);
            w.setAlpha(0.7f);
            place(w, 985, 668, 1290, 702);
        }
        mpFillList();
        slideIn(p, 0, 30, 150);
    }

    private void mpFillList() {
        if (mpScreen != 3 || mpList == null) return;
        mpList.removeAllViews();
        mpListHead.setText(TB("PLAYERS CONNECTED") + (mpPlayers.isEmpty() ? "  …" : "  (" + mpPlayers.size() + "/" + mpMaxNow + ")"));
        if (mpPlayers.isEmpty()) {
            TextView c = cell(T("Connecting") + "…", 16, Color.rgb(200, 190, 175), Gravity.CENTER, true);
            mpList.addView(c, new LinearLayout.LayoutParams(-1, (int) (60 * K)));
            return;
        }
        for (MpNet.Player pl : mpPlayers) {
            FrameLayout row = new FrameLayout(this);
            row.setBackground(mpBox(Color.argb(180, 28, 23, 17), Color.argb(255, 70, 58, 42), 8));
            View av = mpAvatar(pl.name, avatarOf(pl.name), 30);
            FrameLayout.LayoutParams alp = new FrameLayout.LayoutParams((int) (30 * K), (int) (30 * K)); alp.leftMargin = (int) (10 * K); alp.topMargin = (int) (8 * K);
            row.addView(av, alp);
            mpAt(row, pl.name + (pl.host ? "   ·  " + T("Host") : ""), 16, Color.WHITE, Gravity.START, true, 52, 0, 280, 46);
            mpAt(row, pl.host ? "" : "Ping: " + (pl.ping > 0 ? pl.ping + "ms" : "…"), 13, Color.rgb(200, 190, 175), Gravity.END, false, 300, 0, 140, 46);
            TextView st = mpAt(row, TB("READY"), 11, Color.rgb(110, 210, 130), Gravity.CENTER, true, 460, 10, 110, 26);
            st.setBackground(mpBox(Color.argb(120, 30, 70, 40), Color.argb(255, 40, 110, 60), 5));
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, (int) (46 * K)); lp.bottomMargin = (int) (6 * K);
            mpList.addView(row, lp);
        }
    }

    /** Into the game, straight away: no menu in between. */
    private void mpLaunch(boolean host, int slot, String addr) {
        stopMusic(); mpStopFinder();
        Intent in = new Intent(this, GameActivity.class);
        if (slot > 0) in.putExtra("slot", slot);
        in.putExtra("coop", host ? "host" : "join");
        in.putExtra("coopaddr", addr);
        in.putExtra("coopname", mpName());
        in.putExtra("coopmax", mpMaxNow);
        startActivity(in);
        mpScreen = 0; mpHost = null; mpClient = null;
        root.postDelayed(this::buildMultiplayer, 600);
    }

    // ------------------------------------------------------------ join with a code
    private void mpAskCode() {
        askText(T("Invite code"), "", "SA-XXXX-XXXX", android.text.InputType.TYPE_CLASS_TEXT | android.text.InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS, 20, v -> {
            String ip = MpNet.decodeCode(v);
            if (ip == null) { toast(T("That code is not valid")); return; }
            mpOpenLobbyClient(ip, v.toUpperCase(java.util.Locale.ROOT).replace("#", ""));
        });
    }

    // ------------------------------------------------------------ public games
    private final Runnable mpTick = new Runnable() {
        @Override public void run() {
            if (mpScreen != 4 || mpFinder == null || mpList == null) return;
            mpFillGames();
            root.postDelayed(this, 1000);
        }
    };

    private void mpBuildGames() {
        mpScreen = 4;
        mpFrame(T("PUBLIC GAMES"), null, "●  " + T("LOCAL NETWORK"), Color.rgb(110, 210, 130));
        FrameLayout p = mpPanel(665, 200, 1290, 650);
        mpAt(p, TB("PUBLIC ROOMS ON YOUR NETWORK"), 15, GOLD, Gravity.START, true, 20, 12, 585, 30);
        android.widget.ScrollView sv = new android.widget.ScrollView(this);
        sv.setVerticalScrollBarEnabled(false);
        mpList = new LinearLayout(this); mpList.setOrientation(LinearLayout.VERTICAL);
        sv.addView(mpList, new FrameLayout.LayoutParams(-1, -2));
        FrameLayout.LayoutParams slp = new FrameLayout.LayoutParams((int) (585 * K), (int) (390 * K)); slp.leftMargin = (int) (20 * K); slp.topMargin = (int) (50 * K);
        p.addView(sv, slp);
        TextView cancel = mpBtn("✕  " + T("CANCEL"), 2, 16, this::mpBack);
        place(cancel, 662, 668, 967, 702);
        TextView code = mpBtn(T("JOIN WITH CODE"), 1, 16, this::mpAskCode);
        place(code, 985, 668, 1290, 702);
        mpStopFinder();
        mpFinder = new MpNet.Finder(); mpFinder.start(this);
        mpFillGames();
        root.removeCallbacks(mpTick); root.postDelayed(mpTick, 1000);
        slideIn(p, 0, 30, 150);
    }

    private void mpFillGames() {
        if (mpList == null || mpFinder == null) return;
        mpList.removeAllViews();
        java.util.List<MpNet.Room> rooms = mpFinder.list();
        if (rooms.isEmpty()) {
            TextView c = cell(T("Looking for public rooms. They must be on the same Wi-Fi or hotspot."), 15, Color.rgb(200, 190, 175), Gravity.CENTER, false);
            c.setPadding((int) (20 * K), 0, (int) (20 * K), 0);
            mpList.addView(c, new LinearLayout.LayoutParams(-1, (int) (120 * K)));
            return;
        }
        for (final MpNet.Room r : rooms) {
            FrameLayout row = new FrameLayout(this);
            row.setBackground(mpBox(Color.argb(180, 28, 23, 17), Color.argb(255, 120, 92, 45), 8));
            View av = mpAvatar(r.name, r.name.hashCode(), 34);
            FrameLayout.LayoutParams alp = new FrameLayout.LayoutParams((int) (34 * K), (int) (34 * K)); alp.leftMargin = (int) (10 * K); alp.topMargin = (int) (12 * K);
            row.addView(av, alp);
            mpAt(row, r.name, 17, Color.WHITE, Gravity.START, true, 58, 4, 300, 28);
            mpAt(row, "#" + r.code + "   ·   " + r.players + "/" + r.max, 12, Color.rgb(200, 190, 175), Gravity.START, false, 58, 30, 300, 22);
            TextView j = mpAt(row, T("JOIN"), 13, Color.rgb(40, 28, 6), Gravity.CENTER, true, 450, 11, 110, 28);
            j.setBackground(mpBox(GOLD, Color.rgb(255, 224, 140), 6));
            row.setOnClickListener(v -> { root.removeCallbacks(mpTick); mpStopFinder(); mpOpenLobbyClient(r.ip, r.code); });
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, (int) (56 * K)); lp.bottomMargin = (int) (8 * K);
            mpList.addView(row, lp);
        }
    }

    private interface TextDone { void done(String v); }

    private void askText(String title, String cur, String hint, int inputType, int max, final TextDone cb) {
        final android.widget.EditText et = new android.widget.EditText(this);
        et.setSingleLine(true); et.setInputType(inputType); et.setText(cur); et.setSelection(cur.length()); et.setHint(hint);
        et.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI | android.view.inputmethod.EditorInfo.IME_ACTION_DONE);
        et.setFilters(new android.text.InputFilter[] { new android.text.InputFilter.LengthFilter(max) });
        final android.app.AlertDialog dlg = new android.app.AlertDialog.Builder(this).setTitle(title).setView(et)
            .setPositiveButton("OK", (d, w) -> cb.done(et.getText().toString().trim()))
            .setNegativeButton(L.lang(this) == 1 ? "Cancelar" : "Cancel", null).create();
        dlg.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_VISIBLE);
        dlg.show();
        et.requestFocus();
    }

    // ------------------------------------------------------------------------------------ logros
    private void showAchievements() {
        clear(); state = ST_ACH;
        root.setBackgroundColor(Color.rgb(14, 14, 14));
        java.util.Set<String> have = Achievements.unlocked(this);
        android.widget.ScrollView sv = new android.widget.ScrollView(this);
        android.widget.LinearLayout col = new android.widget.LinearLayout(this);
        col.setOrientation(android.widget.LinearLayout.VERTICAL);
        int pad = (int) dp(16);
        col.setPadding((int) dp(90), pad, (int) dp(90), pad);
        sv.addView(col, new FrameLayout.LayoutParams(-1, -2));
        int n = 0; for (Achievements.A a : Achievements.ALL) if (have.contains(a.id)) n++;
        TextView title = text(T("Achievements") + "   " + n + " / " + Achievements.ALL.length, 24, Color.WHITE, true, Gravity.START);
        title.setPadding(0, (int) dp(6), 0, (int) dp(10));
        col.addView(title);
        for (int pass = 0; pass < 2; pass++) {
            boolean un = pass == 0;
            TextView head = text(T(un ? "Unlocked" : "Locked"), 16, Color.rgb(232, 185, 35), true, Gravity.START);
            head.setPadding(0, (int) dp(10), 0, (int) dp(4));
            col.addView(head);
            for (Achievements.A a : Achievements.ALL) {
                if (have.contains(a.id) != un) continue;
                android.widget.LinearLayout row = new android.widget.LinearLayout(this);
                row.setOrientation(android.widget.LinearLayout.VERTICAL);
                row.setPadding((int) dp(12), (int) dp(8), (int) dp(12), (int) dp(8));
                GradientDrawable g = new GradientDrawable(); g.setColor(un ? Color.argb(255, 38, 34, 18) : Color.argb(255, 28, 28, 28)); g.setCornerRadius(dp(6));
                if (un) g.setStroke((int) dp(1), Color.rgb(232, 185, 35));
                row.setBackground(g);
                row.addView(text((un ? "\u2605  " : "\u25CB  ") + a.name(this), 16, un ? Color.WHITE : Color.rgb(150, 150, 150), true, Gravity.START));
                row.addView(text(a.desc(this), 13, un ? Color.rgb(210, 210, 210) : Color.rgb(120, 120, 120), false, Gravity.START));
                android.widget.LinearLayout.LayoutParams lp = new android.widget.LinearLayout.LayoutParams(-1, -2);
                lp.bottomMargin = (int) dp(6);
                col.addView(row, lp);
            }
        }
        root.addView(sv, new FrameLayout.LayoutParams(-1, -1));
        TextView back = text("‹  " + (L.lang(this) == 1 ? "menú" : "menu"), 18, Color.BLACK, true, Gravity.CENTER);
        back.setPadding((int) dp(18), (int) dp(8), (int) dp(18), (int) dp(8));
        GradientDrawable bg = new GradientDrawable(); bg.setColor(Color.argb(230, 255, 255, 255)); bg.setCornerRadius(dp(6)); back.setBackground(bg);
        back.setOnClickListener(v -> { root.setBackgroundColor(Color.BLACK); showMenu(); });
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.START);
        bp.leftMargin = (int) dp(16); bp.topMargin = (int) dp(12);
        root.addView(back, bp);
    }

    // ------------------------------------------------------------------------------------ mapa
    private void showMap() {
        clear(); state = ST_MAP;
        root.setBackgroundColor(Color.rgb(200, 198, 190));
        ZoomView z = new ZoomView(this);
        z.setImageResource(R.drawable.mapa);
        root.addView(z, new FrameLayout.LayoutParams(-1, -1));
        TextView back = text("‹  menú", 18, Color.BLACK, true, Gravity.CENTER);
        back.setPadding((int) dp(18), (int) dp(8), (int) dp(18), (int) dp(8));
        GradientDrawable g = new GradientDrawable(); g.setColor(Color.argb(210, 255, 255, 255)); g.setCornerRadius(dp(6)); back.setBackground(g);
        back.setOnClickListener(v -> { root.setBackgroundColor(Color.BLACK); showMenu(); });
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.START);
        bp.leftMargin = (int) dp(16); bp.topMargin = (int) dp(12);
        root.addView(back, bp);
    }

    /** ImageView con zoom (pellizco) y desplazamiento. */
    static class ZoomView extends ImageView {
        private final Matrix m = new Matrix();
        private final ScaleGestureDetector sd;
        private float lastX, lastY; private int pid = -1;
        private float minScale = 1f;
        ZoomView(android.content.Context c) {
            super(c);
            setScaleType(ScaleType.MATRIX);
            sd = new ScaleGestureDetector(c, new ScaleGestureDetector.SimpleOnScaleGestureListener() {
                @Override public boolean onScale(ScaleGestureDetector d) {
                    float cur = scale(), f = d.getScaleFactor();
                    float t = Math.max(minScale, Math.min(cur * f, minScale * 8)) / cur;
                    m.postScale(t, t, d.getFocusX(), d.getFocusY()); fix(); setImageMatrix(m); return true;
                }
            });
        }
        private float scale() { float[] v = new float[9]; m.getValues(v); return v[Matrix.MSCALE_X]; }
        @Override protected void onSizeChanged(int w, int h, int ow, int oh) {
            super.onSizeChanged(w, h, ow, oh);
            if (getDrawable() == null || w == 0) return;
            float dw = getDrawable().getIntrinsicWidth(), dh = getDrawable().getIntrinsicHeight();
            minScale = Math.min(w / dw, h / dh);
            m.reset(); m.postScale(minScale, minScale); m.postTranslate((w - dw * minScale) / 2, (h - dh * minScale) / 2);
            setImageMatrix(m);
        }
        private void fix() {
            if (getDrawable() == null) return;
            RectF r = new RectF(0, 0, getDrawable().getIntrinsicWidth(), getDrawable().getIntrinsicHeight());
            m.mapRect(r);
            float dx = 0, dy = 0, w = getWidth(), h = getHeight();
            if (r.width() <= w) dx = (w - r.width()) / 2 - r.left; else if (r.left > 0) dx = -r.left; else if (r.right < w) dx = w - r.right;
            if (r.height() <= h) dy = (h - r.height()) / 2 - r.top; else if (r.top > 0) dy = -r.top; else if (r.bottom < h) dy = h - r.bottom;
            m.postTranslate(dx, dy);
        }
        @Override public boolean onTouchEvent(MotionEvent e) {
            sd.onTouchEvent(e);
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN: lastX = e.getX(); lastY = e.getY(); pid = e.getPointerId(0); break;
                case MotionEvent.ACTION_MOVE:
                    if (!sd.isInProgress() && e.getPointerCount() == 1) {
                        m.postTranslate(e.getX() - lastX, e.getY() - lastY); fix(); setImageMatrix(m);
                    }
                    lastX = e.getX(); lastY = e.getY(); break;
                case MotionEvent.ACTION_POINTER_UP: case MotionEvent.ACTION_UP:
                    int i = e.getActionIndex() == 0 ? 1 : 0;
                    if (e.getPointerCount() > 1) { lastX = e.getX(i); lastY = e.getY(i); }
                    break;
                default: break;
            }
            return true;
        }
    }
}

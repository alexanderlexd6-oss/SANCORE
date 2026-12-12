package com.gtasapc.recomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/**
 * Touch controls drawn over the game. Feeds the engine's virtual pad (GameActivity.nativePad*).
 * Button / axis ids are SDL_CONTROLLER_BUTTON_* / SDL_CONTROLLER_AXIS_*.
 */
public class TouchOverlay extends View {
    // SDL_GameControllerButton
    static final int B_A = 0, B_B = 1, B_X = 2, B_Y = 3, B_BACK = 4, B_START = 6, B_LSTICK = 7, B_RSTICK = 8,
        B_LSHOULDER = 9, B_RSHOULDER = 10, B_UP = 11, B_DOWN = 12, B_LEFT = 13, B_RIGHT = 14;
    // SDL_GameControllerAxis
    static final int KEY_STATS = -3; // CJ's button: the pause menu on its stats page
    static final int KEY_PHONE = -5; // answer / hang up
    static final int KEY_CLEO = -4; // the CLEO menu: Ctrl+C, and the panel of keys
    static final int KEY_ESC = -2; // the pause: Escape, as on PC
    static final int A_LX = 0, A_LY = 1, A_RX = 2, A_RY = 3, A_TL = 4, A_TR = 5;

    static boolean pickNear; // a weapon lies close by: the swap button
    static boolean cleoPresent; // scripts in the game's cleo folder: the CLEO button exists
    static int phoneMask; // from the engine (edit mode shows all)
    private Bitmap weaponBmp, nearBmp;
    static int vehMask; // from the engine: 2 bike, 4 nitro, 8 gun in hand
    static boolean editMode;

    static final class Btn {
        String id, label; boolean flip; long pressT;
        int res, sdl, set = 3; float cx, cy, r, scale = 1f; Bitmap bmp, bmp2, bmp3; boolean down; int pointer = -1; // set: 1 on foot, 2 in a vehicle, 3 both
        // per mode (0 on foot, 1 in a vehicle): where it is, its size and whether it is there; cx/cy/scale are the current mode's
        final float[] px = new float[2], py = new float[2], ps = { 1f, 1f }; final boolean[] vis = new boolean[2];
        void load(int m) { cx = px[m]; cy = py[m]; scale = ps[m]; }
        void store(int m) { px[m] = cx; py[m] = cy; ps[m] = scale; }
        final float dcx, dcy, dr;  // the defaults
        Btn(String id, int res, int sdl, float cx, float cy, float r, int set) { this.id = id; this.res = res; this.sdl = sdl; this.cx = dcx = cx; this.cy = dcy = cy; this.r = dr = r; this.set = set; vis[0] = (set & 1) != 0; vis[1] = (set & 2) != 0; }
        Btn flip() { flip = true; return this; }
        boolean needNear; // only with a vehicle close by
        int vehNeed; // 1 nitro (not on bikes), 2 shot forward (bikes), 3 side shots (any vehicle with a gun)
        Btn veh(int n) { vehNeed = n; return this; }
        int phoneNeed; // 1 the tick: a phone rings / a conversation; 2 the cross: in a call / a conversation
        Btn phone(int n) { phoneNeed = n; return this; }
        boolean needPick;
        Btn pick() { needPick = true; return this; }
        boolean shown(boolean veh, boolean near) {
            if (needPick && !editMode && !pickNear) return false;
            if (sdl == KEY_CLEO && !cleoPresent) return false;
            if ((id.equals("stprev") || id.equals("stnext")) && veh && !editMode && (vehMask & (2 | 64 | 128)) != 0) return false; // bikes, quads and bicycles have no radio
            if (vehNeed != 0 && !editMode) {
                boolean bike = (vehMask & 2) != 0, nitro = (vehMask & 4) != 0, gun = (vehMask & 8) != 0;
                if (vehNeed == 1 && (bike || !nitro)) return false;
                boolean quad = (vehMask & 64) != 0;
                if (vehNeed == 2 && !((bike || quad) && gun)) return false;
                if (vehNeed == 4 && (vehMask & 16) == 0) return false;
                if (vehNeed == 5 && (vehMask & 32) == 0) return false;
                if (vehNeed == 3 && !gun) return false;
            }
            return vis[veh ? 1 : 0] && (!needNear || near)
                && (phoneNeed == 0 || ((phoneNeed == 1 || phoneNeed == 2) && (phoneMask & 4) != 0) || (phoneNeed == 3 && (phoneMask & 27) != 0));
        }
        Btn near() { needNear = true; return this; }
    }

    private final Btn[] btns;
    private Bitmap quadL, quadR, quadF, bmxL, bmxR, bmxHop, jetMsl, heliMsl, jetBul, heliBul;
    private float lookRx, lookRy;
    private boolean cleoDigits; // the menu is asking for a digit
    private boolean cleoNav; // the panel of keys for the CLEO menu
    private Btn[] nav;
    private Btn[] menuNav; // the CLEO menu's own keys: arrows, OK and Back (bottom right)
    private void layoutMenuNav() {
        if (menuNav == null) {
            menuNav = new Btn[] { navCell("mo", "\u2713", 1000 + 0x20), navCell("mb", "X", 1000 + 0x0D),
                navCell("ml", "\u25C0", 1000 + 0x25), navCell("mr", "\u25B6", 1000 + 0x27) };
            menuNav[0].bmp = BitmapFactory.decodeResource(getContext().getResources(), R.drawable.btn_ok);
            menuNav[1].bmp = BitmapFactory.decodeResource(getContext().getResources(), R.drawable.btn_x);
        }
        float s = h * 0.11f;
        Btn ok = menuNav[0], bk = menuNav[1];
        for (int i = 2; i < 4; i++) { Btn a = menuNav[i]; a.cx = (w * 0.93f - s * (i == 2 ? 1.35f : 0f)) / w; a.cy = (h * 0.86f - s * 1.2f) / h; a.r = s * 0.36f / h / sizeMul; }
        bk.cx = (w * 0.93f) / w; bk.cy = (h * 0.86f) / h; bk.r = s * 0.5f / h / sizeMul;   // back: Enter
        if (vendNear && !menuMode()) { ok.cx = 0.62f; ok.cy = 0.42f; ok.r = s * 0.55f / h / sizeMul; } // the machine: the check at the centre right
        else { ok.cx = (w * 0.93f - s * 1.35f) / w; ok.cy = (h * 0.86f) / h; ok.r = s * 0.5f / h / sizeMul; } // select: Space
    }
    private boolean vendNear;      // a vending machine within reach: the check button
    private long menuHoldUntil;    // a menu that flickers off for a frame keeps its buttons a moment
    private void drawMenuNav(Canvas cv) {
        layoutMenuNav();
        for (int i = 0; i < menuNav.length; i++) {
            Btn b = menuNav[i];
            if (vendNear && !menuMode() && i != 0) continue;   // the machine: the check only
            float r = br(b) * (b.down ? 1.1f : 1f), x = bx(b), y = by(b);
            if (i >= 2) { // the arrows: only the CLEO menu has them
                if (!cleoNav) continue;
                paint.setStyle(Paint.Style.FILL);
                paint.setColor(b.down ? 0xEEFFFFFF : 0x99000000);
                cv.drawRoundRect(x - r, y - r, x + r, y + r, r * 0.3f, r * 0.3f, paint);
                ring.setColor(0xCCFFFFFF); ring.setStrokeWidth(3);
                cv.drawRoundRect(x - r, y - r, x + r, y + r, r * 0.3f, r * 0.3f, ring);
                txt.setColor(b.down ? 0xFF000000 : 0xFFFFFFFF); txt.setTextSize(r * 1.1f);
                cv.drawText(b.label, x, y + r * 0.38f, txt);
                txt.setColor(0xFFFFFFFF); ring.setColor(0x88FFFFFF); ring.setStrokeWidth(4);
                continue;
            }
            paint.setAlpha(b.down ? 255 : Math.max(baseAlpha, 200));
            cv.drawBitmap(b.bmp, null, new android.graphics.RectF(x - r, y - r, x + r, y + r), paint);
        }
        paint.setAlpha(255);
    }
    private int lastMode;
    // the CLEO menu, or the game's own menus that take the controls (shops, machines): only the stick, check and X
    private boolean menuMode() { return (cleoNav && !cleoDigits) || lastMode == 7 || lastMode == 8; }
    // what stays on screen while a menu or a scene has the controls: the CLEO / pause keys and the phone's buttons
    private boolean allowedLocked(Btn b) { return b.phoneNeed != 0 || (lastMode != 6 && (b.sdl == KEY_CLEO || b.sdl == KEY_ESC || b.sdl == KEY_STATS)); }
    private void closeCleo(boolean cancel) {
        cleoNav = false;
        if (cancel) { // cancels the script's menu (the game's enter/exit button)
            try { GameActivity.nativePadButton(B_Y, true); } catch (UnsatisfiedLinkError err) { }
            postDelayed(() -> { try { GameActivity.nativePadButton(B_Y, false); } catch (UnsatisfiedLinkError err) { } }, 200);
        }
        cleoArrows(0, 0);
    }
    private static Btn navCell(String id, String label, int sdl) { Btn b = new Btn(id, 0, sdl, 0, 0, 0.05f, 3); b.label = label; return b; }
    private void layoutNav() {
        // only the digits (the "1-6" prompts), in a row in the middle of the bottom
        float ds = h * 0.085f, cx = w * 0.47f, cy = h * 0.90f;
        for (int i = 0; i < nav.length; i++) {
            Btn b = nav[i];
            b.cx = (cx + (i - 2.5f) * ds * 1.1f) / w; b.cy = cy / h; b.r = ds * 0.5f / h / sizeMul;
        }
    }
    private void drawNav(Canvas cv) {
        layoutNav();
        for (Btn b : nav) {
            float r = br(b), x = bx(b), y = by(b);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(b.down ? 0xEEFFFFFF : 0x99000000);
            cv.drawRoundRect(x - r, y - r, x + r, y + r, r * 0.3f, r * 0.3f, paint);
            ring.setColor(0xCCFFFFFF); ring.setStrokeWidth(3);
            cv.drawRoundRect(x - r, y - r, x + r, y + r, r * 0.3f, r * 0.3f, ring);
            txt.setColor(b.down ? 0xFF000000 : 0xFFFFFFFF); txt.setTextSize(r * 0.95f);
            cv.drawText(b.label, x, y + r * 0.33f, txt);
        }
        txt.setColor(0xFFFFFFFF); ring.setColor(0x88FFFFFF); ring.setStrokeWidth(4);
    }
    private int baseAlpha = 150;
    private float camMul = 1f;
    private boolean padReady;
    private float skipX, skipY, skipW, skipH;
    private boolean skipDown;
    private final Paint txt = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG | Paint.ANTI_ALIAS_FLAG);
    private final Paint ring = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int skipPointer = -1;
    private int stickPointer = -1, camPointer = -1;
    private float stickCx, stickCy, stickR, camLastX, camLastY;
    private float knobX, knobY;
    private int w, h;

    private final boolean edit;           // the layout editor: nothing is sent to the game, the buttons are dragged
    private final android.content.SharedPreferences sp;
    private float stickX = 0.14f, stickY = 0.70f, stickScale = 1f;
    private boolean showFps, showTemp, showRam, showDev;
    private String hud = "";
    private long hudAt; private int hudFrames;
    private float sizeMul = 1f;
    private Btn picked; private boolean pickedStick;

    public TouchOverlay(Context c) { this(c, false); }

    public TouchOverlay(Context c, boolean edit) {
        super(c);
        this.edit = edit;
        phoneMask = edit ? 7 : 0; editMode = edit;
        cleoPresent = GameActivity.cleoPresent();
        sp = c.getSharedPreferences("recomp", Context.MODE_PRIVATE);
        // positions as fractions of the screen (x, y, radius relative to the height)
        btns = new Btn[] {
            // on foot
            new Btn("run",     R.drawable.btn_run,         B_A,         0.90f, 0.78f, 0.115f, 1),
            new Btn("jump",    R.drawable.btn_jump,        B_X,         0.79f, 0.88f, 0.095f, 1),
            new Btn("fist",    R.drawable.btn_fist,        B_B,         0.79f, 0.64f, 0.095f, 1),
            new Btn("exit",    R.drawable.btn_exit,        B_Y,         0.69f, 0.76f, 0.085f, 1).near(), // only close to a vehicle
            new Btn("aim",     R.drawable.btn_aim,         B_RSHOULDER, 0.90f, 0.52f, 0.085f, 1),
            new Btn("pick",    R.drawable.btn_swap,        -8,          0.78f, 0.40f, 0.08f, 1).pick(), // a weapon on the ground: take it in place of the one in hand
            new Btn("crouch",  R.drawable.btn_crouch,      B_LSTICK,    0.69f, 0.55f, 0.07f, 1),
            new Btn("stats",   R.drawable.btn_stats,       KEY_STATS,   0.70f, 0.08f, 0.06f, 1),
            new Btn("weapon",  R.drawable.btn_weap_sw,     -1,          0.94f, 0.33f, 0.07f, 1), // next weapon
            // in a vehicle
            new Btn("gas",     R.drawable.btn_pedal_gas,   B_A,         0.90f, 0.74f, 0.125f, 2),
            new Btn("brake",   R.drawable.btn_pedal_brake, B_X,         0.76f, 0.82f, 0.105f, 2),
            new Btn("hbrake",  R.drawable.btn_handbrake_p, B_RSHOULDER, 0.90f, 0.46f, 0.085f, 2),
            new Btn("nos",     R.drawable.btn_nos,         B_B,         0.77f, 0.57f, 0.085f, 2).veh(1), // only when the vehicle has nitro
            new Btn("dbf",     R.drawable.btn_db_bike_f,   B_B,         0.77f, 0.57f, 0.085f, 2).veh(2), // bikes: shoot forward (in the nitro's place)
            new Btn("dbl",     R.drawable.btn_db_car_l,    -6,          0.50f, 0.80f, 0.085f, 2).veh(3), // drive-by left
            new Btn("dbr",     R.drawable.btn_db_car_r,    -7,          0.50f, 0.58f, 0.085f, 2).veh(3), // drive-by right
            new Btn("msl",     R.drawable.btn_jet_msl,     B_B,         0.77f, 0.57f, 0.085f, 2).veh(4), // missiles (Hunter, Hydra)
            new Btn("bul",     R.drawable.btn_jet_bul,     B_LSHOULDER, 0.77f, 0.40f, 0.085f, 2).veh(5), // guns (Hunter, Hydra, Rustler, Seasparrow)
            new Btn("exitcar", R.drawable.btn_exit,        B_Y,         0.63f, 0.62f, 0.075f, 2),
            new Btn("horn",    R.drawable.btn_horn,        B_LSTICK,    0.10f, 0.40f, 0.07f, 2),
            new Btn("stprev",  R.drawable.btn_next,        B_DOWN,      0.14f, 0.08f, 0.06f, 2).flip(), // the radio: previous station
            new Btn("stnext",  R.drawable.btn_next,        B_UP,        0.22f, 0.08f, 0.06f, 2),        // next station
            // both
            new Btn("camera",  R.drawable.btn_camera,      B_BACK,      0.30f, 0.08f, 0.06f, 3),
            new Btn("yes",     R.drawable.btn_cj_yes,      B_RIGHT,     0.40f, 0.08f, 0.06f, 3).phone(1),
            new Btn("no",      R.drawable.btn_cj_no,      B_LEFT,      0.48f, 0.08f, 0.06f, 3).phone(2),
            new Btn("pause",   R.drawable.btn_pause,       KEY_ESC,     0.62f, 0.08f, 0.06f, 3),
            new Btn("phone",   R.drawable.btn_phone,       KEY_PHONE,   0.34f, 0.22f, 0.07f, 3).phone(3), // rings: answer; in a call: hang up
            new Btn("cleo",    R.drawable.btn_cleo,        KEY_CLEO,    0.55f, 0.08f, 0.06f, 3), // only with CLEO scripts
        };
        nav = new Btn[] { navCell("n1", "1", 1000 + 0x31), navCell("n2", "2", 1000 + 0x32), navCell("n3", "3", 1000 + 0x33), navCell("n4", "4", 1000 + 0x34),
            navCell("n5", "5", 1000 + 0x35), navCell("n6", "6", 1000 + 0x36) };
        sizeMul = new float[] { 0.8f, 1f, 1.2f, 1.4f }[Math.max(0, Math.min(3, sp.getInt("csize", 1)))];
        showFps = sp.getInt("showfps", 0) != 0; showTemp = sp.getInt("showtemp", 0) != 0; showRam = sp.getInt("showram", 0) != 0; showDev = sp.getInt("showdev", 0) != 0;
        for (Btn b : btns) {
            for (int m = 0; m < 2; m++) {
                b.px[m] = sp.getFloat("c_" + b.id + "_x" + m, sp.getFloat("c_" + b.id + "_x", b.dcx));
                b.py[m] = sp.getFloat("c_" + b.id + "_y" + m, sp.getFloat("c_" + b.id + "_y", b.dcy));
                b.ps[m] = sp.getFloat("c_" + b.id + "_s" + m, sp.getFloat("c_" + b.id + "_s", 1f));
                b.vis[m] = sp.getBoolean("c_" + b.id + "_v" + m, b.vis[m]);
            }
            b.load(0);
        }
        stickX = sp.getFloat("c_stick_x", 0.14f); stickY = sp.getFloat("c_stick_y", 0.70f); stickScale = sp.getFloat("c_stick_s", 1f);
        baseAlpha = new int[] { 100, 150, 205, 255 }[Math.max(0, Math.min(3, sp.getInt("opacity", 1)))];
        camMul = new float[] { 0.6f, 1f, 1.6f }[Math.max(0, Math.min(2, sp.getInt("camsens", 1)))];
        android.content.res.Resources rs = c.getResources();
        quadL = BitmapFactory.decodeResource(rs, R.drawable.btn_quad_l); quadR = BitmapFactory.decodeResource(rs, R.drawable.btn_quad_r);
        quadF = BitmapFactory.decodeResource(rs, R.drawable.btn_quad_f); bmxL = BitmapFactory.decodeResource(rs, R.drawable.btn_bmx_l);
        bmxR = BitmapFactory.decodeResource(rs, R.drawable.btn_bmx_r); bmxHop = BitmapFactory.decodeResource(rs, R.drawable.btn_bmx_hop);
        jetMsl = BitmapFactory.decodeResource(rs, R.drawable.btn_jet_msl); heliMsl = BitmapFactory.decodeResource(rs, R.drawable.btn_heli_msl);
        jetBul = BitmapFactory.decodeResource(rs, R.drawable.btn_jet_bul); heliBul = BitmapFactory.decodeResource(rs, R.drawable.btn_heli_bul);
        for (Btn b : btns) if (b.res != 0) {
            Bitmap bm = BitmapFactory.decodeResource(c.getResources(), b.res);
            if (b.flip) bm = Bitmap.createBitmap(bm, 0, 0, bm.getWidth(), bm.getHeight(), flipMatrix(), true);
            b.bmp = bm;
            if (b.id.equals("dbl")) b.bmp3 = BitmapFactory.decodeResource(c.getResources(), R.drawable.btn_db_bike_l);
            if (b.id.equals("dbr")) b.bmp3 = BitmapFactory.decodeResource(c.getResources(), R.drawable.btn_db_bike_r);
            if (b.id.equals("fist")) b.bmp2 = BitmapFactory.decodeResource(c.getResources(), R.drawable.btn_shoot); // with a gun in hand
        }
        txt.setColor(0xFFFFFFFF); txt.setTextAlign(Paint.Align.CENTER); txt.setFakeBoldText(true);
        ring.setStyle(Paint.Style.STROKE);
        ring.setStrokeWidth(4);
        ring.setColor(0x88FFFFFF);
        setLayoutParams(new android.widget.RelativeLayout.LayoutParams(-1, -1));
    }

    @Override protected void onSizeChanged(int nw, int nh, int ow, int oh) {
        w = nw; h = nh;
        skipW = h * 0.34f; skipH = h * 0.12f; skipX = w * 0.5f - skipW / 2; skipY = h * 0.02f;
        txt.setTextSize(skipH * 0.5f);
        layoutStick();
        knobX = stickCx; knobY = stickCy;
    }

    private static android.graphics.Matrix flipMatrix() { android.graphics.Matrix m = new android.graphics.Matrix(); m.postScale(-1f, 1f); return m; }

    private void layoutStick() {
        stickCx = w * stickX; stickCy = h * stickY; stickR = h * 0.18f * stickScale * sizeMul;
        knobX = stickCx; knobY = stickCy;
    }

    private float bx(Btn b) { return b.cx * w; }
    private float by(Btn b) { return b.cy * h; }
    private float br(Btn b) { return b.r * b.scale * sizeMul * h; }

    @Override protected void onDraw(Canvas cv) {
        if (edit) { drawEdit(cv); return; }
        if (!padReady) { try { padReady = GameActivity.nativePadInit(); } catch (UnsatisfiedLinkError err) { } }
        int m = mode();
        long nowT = android.os.SystemClock.uptimeMillis();
        if (m == 7) menuHoldUntil = nowT + 600;
        else if (menuHoldUntil > nowT && (m == 0 || m == 4 || m == 5)) m = 7;
        if (m == 2 && lastMode != 2) lastTouch = android.os.SystemClock.uptimeMillis();
        lastMode = m;
        if (m != 1 && m != 3) drawHud(cv);
        boolean anyDown = false;
        for (Btn bd : btns) if (bd.down) { anyDown = true; break; }
        postInvalidateDelayed(anyDown ? 16 : (m == 0 ? 300 : 150));
        if (m == 1 || m == 3) return;
        if (m == 2) { drawSkip(cv); return; }
        try { phoneMask = GameActivity.nativePhone(); } catch (UnsatisfiedLinkError err) { phoneMask = 0; }
        boolean sceneOnly = m == 6 && !cleoNav; // a scene without control: only the phone's buttons
        if (!sceneOnly) {
            cv.drawCircle(stickCx, stickCy, stickR, ring);
            paint.setAlpha(150);
            cv.drawCircle(knobX, knobY, stickR * 0.4f, ring);
        }
        boolean nv = (m == 4), nn = (m == 5);
        if (nv != veh) { switchMode(nv); releaseAll(); }
        if (!veh) { try { gun = GameActivity.nativeHasGun() != 0; } catch (UnsatisfiedLinkError err) { gun = false; } }
        else { try { vehMask = GameActivity.nativeVeh(); } catch (UnsatisfiedLinkError err) { vehMask = 0; } }
        bikeIcons = (vehMask & 2) != 0 && veh;
        // the buttons that follow what the player has: the weapon in hand, the vehicle next to him
        weaponBmp = null; nearBmp = null; vendNear = false; pickNear = false;
        if (!veh) {
            try {
                int[] eq = GameActivity.nativeEquip();
                vendNear = eq.length > 5 && eq[5] != 0 && m != 6 && m != 7;
                pickNear = eq.length > 6 && eq[6] != 0 && m != 6 && m != 7;
                weaponBmp = Icons.get(getContext(), Icons.weapon(eq[0]));
                if (nn && eq[1] > 0) nearBmp = Icons.get(getContext(), Icons.vehicle(eq[1], eq[2]));
            } catch (UnsatisfiedLinkError err) { }
        }
        near = nn;
        if ((m == 7 || m == 8 || vendNear) && !cleoNav) drawMenuNav(cv);
        if (cleoNav) {
            try { cleoDigits = GameActivity.nativeCleoDigits() != 0; } catch (UnsatisfiedLinkError err) { cleoDigits = false; }
            if (cleoDigits) drawNav(cv); else drawMenuNav(cv);
        }
        for (Btn b : btns) {
            if (b.bmp == null || !b.shown(veh, near)) continue;
            if ((menuMode() || sceneOnly) && !allowedLocked(b)) continue; // a menu or scene has the controls
            paint.setAlpha(b.down ? 255 : baseAlpha);
            float r = br(b) * (b.down ? 1.1f : 1f);
            Bitmap bb = gun && b.bmp2 != null ? b.bmp2 : b.bmp;
            if (bikeIcons && b.bmp3 != null) bb = b.bmp3; // on a bike the side shots show the biker
            boolean quad = veh && (vehMask & 64) != 0, bmx = veh && (vehMask & 128) != 0, heli = veh && ((vehMask >> 8) - 1) == 3;
            if (quad) { if (b.id.equals("dbl")) bb = quadL; else if (b.id.equals("dbr")) bb = quadR; else if (b.id.equals("dbf")) bb = quadF; }
            if (bmx) { if (b.id.equals("dbl")) bb = bmxL; else if (b.id.equals("dbr")) bb = bmxR; else if (b.id.equals("hbrake")) bb = bmxHop; }
            if (b.id.equals("msl")) bb = heli ? heliMsl : jetMsl;
            if (b.id.equals("bul")) bb = heli ? heliBul : jetBul;
            if (b.id.equals("fist") && weaponBmp != null) bb = weaponBmp;   // the weapon in hand
            if (b.id.equals("exit") && nearBmp != null) bb = nearBmp;       // the vehicle to get into
            float x = bx(b), y = by(b), ang = 0f;
            if (b.down) {
                long t = android.os.SystemClock.uptimeMillis();
                boolean firing = (b.id.equals("fist") && gun) || b.id.equals("dbl") || b.id.equals("dbr") || b.id.equals("dbf")
                    || b.id.equals("msl") || b.id.equals("bul") || b.id.equals("nos");
                if (firing) { // the button trembles with the shots
                    x += (float) Math.sin(t * 0.09) * r * 0.07f; y += (float) Math.cos(t * 0.13) * r * 0.07f;
                    ang = (float) Math.sin(t * 0.07) * 4f;
                } else if (b.id.equals("fist")) { // a punch: the button hits forward and comes back
                    r *= 1f + 0.2f * (float) Math.abs(Math.sin((t - b.pressT) * 0.012));
                    x -= r * 0.05f;
                } else if (b.id.equals("weapon")) { // the weapons turn
                    ang = Math.min(1f, (t - b.pressT) / 260f) * 360f;
                } else if (b.id.equals("jump") || b.id.equals("hbrake")) { // a hop
                    y -= r * 0.12f * (float) Math.abs(Math.sin((t - b.pressT) * 0.01));
                } else if (b.id.equals("run") || b.id.equals("gas")) {
                    x += (float) Math.sin(t * 0.05) * r * 0.025f;
                }
            }
            cv.save();
            if (ang != 0f) cv.rotate(ang, x, y);
            cv.drawBitmap(bb, null, new android.graphics.RectF(x - r, y - r, x + r, y + r), paint);
            cv.restore();
        }
    }

    // FPS and the battery's temperature (what a phone lets an app read), top left
    private void drawHud(Canvas cv) {
        if (!showFps && !showTemp && !showRam && !showDev) return;
        long now = android.os.SystemClock.uptimeMillis();
        if (now - hudAt >= 1000) {
            StringBuilder sb = new StringBuilder();
            if (showFps) {
                int f;
                try { f = GameActivity.nativeFrames(); } catch (UnsatisfiedLinkError err) { f = 0; }
                long dt = Math.max(1, now - hudAt);
                if (hudAt != 0) sb.append(Math.round((f - hudFrames) * 1000f / dt)).append(" FPS");
                hudFrames = f;
            }
            if (showTemp) {
                android.content.Intent bi = getContext().registerReceiver(null, new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
                if (bi != null) {
                    int t = bi.getIntExtra(android.os.BatteryManager.EXTRA_TEMPERATURE, -1);
                    if (t >= 0) { if (sb.length() > 0) sb.append("  "); sb.append(String.format(java.util.Locale.US, "%.1f\u00b0C", t / 10f)); }
                }
            }
            if (showRam) {
                android.app.ActivityManager.MemoryInfo mi = new android.app.ActivityManager.MemoryInfo();
                ((android.app.ActivityManager) getContext().getSystemService(android.content.Context.ACTIVITY_SERVICE)).getMemoryInfo(mi);
                long used = (mi.totalMem - mi.availMem) >> 20;
                if (sb.length() > 0) sb.append("  ");
                sb.append("RAM ").append(used).append('/').append(mi.totalMem >> 20).append(" MB");
            }
            if (showDev) {
                if (sb.length() > 0) sb.append("  ");
                String mf = android.os.Build.MANUFACTURER == null ? "" : android.os.Build.MANUFACTURER;
                sb.append(mf.isEmpty() ? "" : Character.toUpperCase(mf.charAt(0)) + mf.substring(1)).append(' ').append(android.os.Build.MODEL);
            }
            hud = sb.toString(); hudAt = now;
        }
        if (hud.isEmpty()) return;
        txt.setTextAlign(Paint.Align.LEFT); txt.setTextSize(h * 0.04f);
        txt.setShadowLayer(4, 0, 2, 0xFF000000); txt.setColor(0xFFFFFFFF);
        cv.drawText(hud, h * 0.03f, h * 0.06f, txt);
        txt.clearShadowLayer(); txt.setTextAlign(Paint.Align.CENTER);
    }

    // ---- the layout editor (EditControlsActivity)
    private boolean gun, bikeIcons;
    private int curMode;
    private void switchMode(boolean v) {
        for (Btn b : btns) b.store(curMode);
        veh = v; curMode = v ? 1 : 0;
        for (Btn b : btns) b.load(curMode);
    }

    void setVehicle(boolean v) { switchMode(v); picked = null; pickedStick = false; invalidate(); }

    /** Buttons not shown in the mode being edited (to add one). */
    java.util.List<Btn> hiddenButtons() {
        java.util.ArrayList<Btn> l = new java.util.ArrayList<>();
        for (Btn b : btns) if (b.bmp != null && !b.vis[curMode] && (b.set & (1 << curMode)) != 0) l.add(b); // only the ones of this mode
        return l;
    }

    void addButton(Btn b) {
        b.vis[curMode] = true; b.cx = 0.5f; b.cy = 0.5f; picked = b; pickedStick = false; invalidate();
    }

    void removePicked() {
        if (picked != null) { picked.vis[curMode] = false; picked = null; invalidate(); }
    }
    boolean isVehicle() { return veh; }

    void scalePicked(float f) {
        if (pickedStick) stickScale = Math.max(0.4f, Math.min(2.5f, stickScale * f));
        else if (picked != null) picked.scale = Math.max(0.4f, Math.min(2.5f, picked.scale * f));
        layoutStick(); invalidate();
    }

    void resetLayout() {
        for (Btn b : btns) {
            for (int m = 0; m < 2; m++) { b.px[m] = b.dcx; b.py[m] = b.dcy; b.ps[m] = 1f; b.vis[m] = (b.set & (1 << m)) != 0; }
            b.load(curMode);
        }
        picked = null;
        stickX = 0.14f; stickY = 0.70f; stickScale = 1f;
        layoutStick(); invalidate();
    }

    void saveLayout() {
        android.content.SharedPreferences.Editor e = sp.edit();
        for (Btn b : btns) b.store(curMode);
        for (Btn b : btns) for (int m = 0; m < 2; m++)
            e.putFloat("c_" + b.id + "_x" + m, b.px[m]).putFloat("c_" + b.id + "_y" + m, b.py[m]).putFloat("c_" + b.id + "_s" + m, b.ps[m]).putBoolean("c_" + b.id + "_v" + m, b.vis[m]);
        e.putFloat("c_stick_x", stickX).putFloat("c_stick_y", stickY).putFloat("c_stick_s", stickScale);
        e.apply();
    }

    private void drawEdit(Canvas cv) {
        cv.drawCircle(stickCx, stickCy, stickR, ring);
        if (pickedStick) { ring.setColor(0xFFFFCC00); cv.drawCircle(stickCx, stickCy, stickR * 1.05f, ring); ring.setColor(0x88FFFFFF); }
        for (Btn b : btns) {
            if (b.bmp == null || !b.shown(veh, true)) continue;
            paint.setAlpha(210);
            float r = br(b);
            cv.drawBitmap(b.bmp, null, new android.graphics.RectF(bx(b) - r, by(b) - r, bx(b) + r, by(b) + r), paint);
            if (b == picked) { ring.setColor(0xFFFFCC00); cv.drawCircle(bx(b), by(b), r * 1.08f, ring); ring.setColor(0x88FFFFFF); }
        }
    }

    private boolean editTouch(MotionEvent e) {
        float x = e.getX(), y = e.getY();
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN: {
                picked = null; pickedStick = false;
                float best = Float.MAX_VALUE;
                for (Btn b : btns) {
                    if (b.bmp == null || !b.shown(veh, true)) continue;
                    float dx = x - bx(b), dy = y - by(b), d = dx * dx + dy * dy, r = br(b) * 1.2f;
                    if (d <= r * r && d < best) { best = d; picked = b; }
                }
                if (picked == null) {
                    float dx = x - stickCx, dy = y - stickCy;
                    if (dx * dx + dy * dy <= stickR * stickR) pickedStick = true;
                }
                break;
            }
            case MotionEvent.ACTION_MOVE:
                if (picked != null) { picked.cx = Math.max(0.03f, Math.min(0.97f, x / w)); picked.cy = Math.max(0.04f, Math.min(0.96f, y / h)); }
                else if (pickedStick) { stickX = Math.max(0.05f, Math.min(0.95f, x / w)); stickY = Math.max(0.05f, Math.min(0.95f, y / h)); layoutStick(); }
                break;
            default: break;
        }
        invalidate();
        return true;
    }

    private long lastTouch;
    private boolean skipVisible() { return skipDown || android.os.SystemClock.uptimeMillis() - lastTouch < 3500; }
    private void drawSkip(Canvas cv) {
        if (!skipVisible()) { skipW = 0; skipH = 0; return; } // idle in a cutscene: the button hides until the screen is touched
        float bw = h * 0.30f, bh = h * 0.095f, x = w - bw - h * 0.05f, y = h - bh - h * 0.05f;
        skipX = x; skipY = y; skipW = bw; skipH = bh;
        paint.setStyle(Paint.Style.FILL);
        paint.setColor(skipDown ? 0xDDFFFFFF : 0x99000000);
        cv.drawRoundRect(x, y, x + bw, y + bh, bh / 2, bh / 2, paint);
        ring.setColor(0xCCFFFFFF); ring.setStrokeWidth(3);
        cv.drawRoundRect(x, y, x + bw, y + bh, bh / 2, bh / 2, ring);
        int fg = skipDown ? 0xFF000000 : 0xFFFFFFFF;
        // the double arrow of the mobile game's skip
        float ax = x + bh * 0.55f, ay = y + bh / 2, as = bh * 0.22f;
        paint.setColor(fg);
        for (int i = 0; i < 2; i++) {
            android.graphics.Path pa = new android.graphics.Path();
            float o = ax + i * as * 1.25f;
            pa.moveTo(o, ay - as); pa.lineTo(o + as * 1.1f, ay); pa.lineTo(o, ay + as); pa.close();
            cv.drawPath(pa, paint);
        }
        txt.setColor(fg); txt.setTextSize(bh * 0.42f);
        cv.drawText(L.t(getContext(), "SKIP"), x + bw * 0.62f, y + bh * 0.64f, txt);
        txt.setColor(0xFFFFFFFF);
        ring.setColor(0x88FFFFFF); ring.setStrokeWidth(4);
    }

    private Btn hit(float x, float y) {
        if (cleoNav && cleoDigits) for (Btn b : nav) {
            float dx = x - bx(b), dy = y - by(b), r = br(b) * 1.1f;
            if (dx * dx + dy * dy <= r * r) return b;
        }
        if ((menuMode() || vendNear) && menuNav != null) for (Btn b : menuNav) {
            if (vendNear && !menuMode() && b != menuNav[0]) continue;
            if (b.bmp == null && !cleoNav) continue;
            float dx = x - bx(b), dy = y - by(b), r = br(b) * 1.1f;
            if (dx * dx + dy * dy <= r * r) return b;
        }
        for (Btn b : btns) {
            if (!b.shown(veh, near)) continue;
            if ((menuMode() || lastMode == 6) && !allowedLocked(b)) continue;
            float dx = x - bx(b), dy = y - by(b), r = br(b) * 1.15f;
            if (dx * dx + dy * dy <= r * r) return b;
        }
        return null;
    }

    private static int axisVal(float v) {
        int i = (int) (v * 32767f);
        return Math.max(-32768, Math.min(32767, i));
    }

    // while the CLEO menu is up the stick is its arrows and the run button its "select" (Shift)
    private final boolean[] arrow = new boolean[4];
    private void cleoArrows(float dx, float dy) {
        boolean[] want = { cleoNav && dx < -stickR * 0.5f, cleoNav && dy < -stickR * 0.5f, cleoNav && dx > stickR * 0.5f, cleoNav && dy > stickR * 0.5f };
        int[] vk = { 0x25, 0x26, 0x27, 0x28 };
        for (int i = 0; i < 4; i++) if (want[i] != arrow[i]) {
            arrow[i] = want[i];
            try { GameActivity.nativeCleoKey(vk[i], want[i]); } catch (UnsatisfiedLinkError err) { }
        }
    }

    private void setStick(float x, float y) {
        float dx = x - stickCx, dy = y - stickCy;
        float len = (float) Math.hypot(dx, dy);
        if (len > stickR) { dx *= stickR / len; dy *= stickR / len; }
        knobX = stickCx + dx; knobY = stickCy + dy;
        cleoArrows(dx, dy);
        GameActivity.nativePadAxis(A_LX, axisVal(dx / stickR));
        GameActivity.nativePadAxis(A_LY, axisVal(dy / stickR));
    }

    private void releaseStick() {
        cleoArrows(0, 0);
        stickPointer = -1; knobX = stickCx; knobY = stickCy;
        GameActivity.nativePadAxis(A_LX, 0);
        GameActivity.nativePadAxis(A_LY, 0);
    }

    private void press(Btn b, boolean down, int pointer) {
        b.down = down; b.pointer = down ? pointer : -1;
        if (down) b.pressT = android.os.SystemClock.uptimeMillis();
        if (b.sdl == KEY_STATS) {
            if (down) org.libsdl.app.SDLActivity.onNativeKeyDown(android.view.KeyEvent.KEYCODE_ESCAPE);
            else {
                org.libsdl.app.SDLActivity.onNativeKeyUp(android.view.KeyEvent.KEYCODE_ESCAPE);
                try { GameActivity.nativeOpenStats(); } catch (UnsatisfiedLinkError err) { }
            }
        } else if (b.sdl == KEY_CLEO) {
            // Ctrl+C opens the scripts' menu; the panel of keys comes up (or goes) with it
            try {
                GameActivity.nativeCleoKey(0x11, down); GameActivity.nativeCleoKey(0x43, down);
            } catch (UnsatisfiedLinkError err) { }
            if (!down) {
                if (cleoNav) closeCleo(true); else cleoNav = true;
            }
        } else if (b.sdl == 1000 + 0x0D) { // X: back (Enter); an empty menu is closed
            try { GameActivity.nativeCleoKey(0x0D, down); GameActivity.nativePadButton(B_Y, down); } catch (UnsatisfiedLinkError err) { }
        } else if (b.sdl == 1000 + 0x20) { // check: select (Space); the game's controls come back unless the script then asks for a digit
            try { GameActivity.nativeCleoKey(0x20, down); GameActivity.nativePadButton(vendNear && !menuMode() ? B_Y : B_A, down); } catch (UnsatisfiedLinkError err) { }
            if (!down) postDelayed(() -> { if (cleoNav && !cleoDigits) closeCleo(false); }, 900);
        } else if (b.sdl >= 1000) {
            try { GameActivity.nativeCleoKey(b.sdl - 1000, down); } catch (UnsatisfiedLinkError err) { }
        } else if (b.sdl == KEY_ESC) {
            if (down) org.libsdl.app.SDLActivity.onNativeKeyDown(android.view.KeyEvent.KEYCODE_ESCAPE);
            else org.libsdl.app.SDLActivity.onNativeKeyUp(android.view.KeyEvent.KEYCODE_ESCAPE);
        } else if (b.sdl == B_A && cleoNav) { // run = select in the CLEO menu
            GameActivity.nativePadButton(b.sdl, down);
            try { GameActivity.nativeCleoKey(0x10, down); } catch (UnsatisfiedLinkError err) { }
        } else if (b.id.equals("hbrake") && veh && (vehMask & 128) != 0) { // a bicycle's bunny hop is L1, not the handbrake
            GameActivity.nativePadButton(B_LSHOULDER, down);
        } else if (b.sdl == -8) { // take the weapon on the ground
            if (down) try { GameActivity.nativePickupSwap(); } catch (UnsatisfiedLinkError err) { }
        } else if (b.sdl == KEY_PHONE) { // the phone: answers (goes to the booth) or, in a call, hangs up
            if ((phoneMask & 16) != 0 || ((phoneMask & 8) != 0 && (phoneMask & 2) == 0)) GameActivity.nativePadButton(B_LSHOULDER, down); // the mobile phone: the "answer" button
            else if (down) try { GameActivity.nativePhoneAction((phoneMask & 2) != 0 ? 2 : 1); } catch (UnsatisfiedLinkError err) { }
        } else if (b.sdl == -6 || b.sdl == -7) { // drive-by to a side: look that way (L2 / R2) and fire
            GameActivity.nativePadAxis(b.sdl == -6 ? A_TL : A_TR, down ? 32767 : -32768);
            GameActivity.nativePadButton(B_B, down);
        } else if (b.sdl == -1) GameActivity.nativePadAxis(A_TR, down ? 32767 : -32768); // R2: next weapon
        else GameActivity.nativePadButton(b.sdl, down);
    }

    private final Runnable camStop = new Runnable() {
        @Override public void run() {
            camLastX = camX; camLastY = camY;
            try { GameActivity.nativePadAxis(A_RX, 0); GameActivity.nativePadAxis(A_RY, 0); } catch (UnsatisfiedLinkError err) { }
        }
    };
    private float camX, camY;
    private boolean veh, near;
    private boolean passing; // this gesture goes to the game's menu (SDL's mouse), not to the pad

    private int mode() {
        try { return GameActivity.nativeUiMode(); } catch (UnsatisfiedLinkError err) { return 0; }
    }
    private boolean menuUp() { return mode() == 1; }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (edit) return editTouch(e);
        int action = e.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            int mm = mode();
            lastMode = mm;
            passing = mm == 1 || mm == 3 || (mm == 6 && !cleoNav && hit(e.getX(), e.getY()) == null);
            if (passing) { releaseAll(); invalidate(); return false; } // the sibling under us (SDL's surface) gets it
        }
        if (passing) return false;
        if (mode() == 2 || skipPointer >= 0) {
            // cutscene: only the skip button
            float x = e.getX(e.getActionIndex()), y = e.getY(e.getActionIndex());
            int a = e.getActionMasked();
            boolean wasVisible = skipVisible();
            lastTouch = android.os.SystemClock.uptimeMillis();
            if (a == MotionEvent.ACTION_DOWN || a == MotionEvent.ACTION_POINTER_DOWN) {
                if (wasVisible && x >= skipX && x <= skipX + skipW && y >= skipY && y <= skipY + skipH) {
                    skipDown = true; skipPointer = e.getPointerId(e.getActionIndex()); key(true);
                }
            } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_POINTER_UP || a == MotionEvent.ACTION_CANCEL) {
                if (skipPointer >= 0) { skipPointer = -1; skipDown = false; key(false); }
            }
            invalidate();
            return true;
        }
        int idx = e.getActionIndex();
        try {
            switch (action) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN: {
                    int id = e.getPointerId(idx);
                    float x = e.getX(idx), y = e.getY(idx);
                    Btn b = hit(x, y);
                    if (b != null) press(b, true, id);
                    else if (stickPointer < 0 && x < w * 0.36f && y > h * 0.35f) { stickPointer = id; setStick(x, y); }
                    else if (camPointer < 0) { camPointer = id; camLastX = x; camLastY = y; }
                    break;
                }
                case MotionEvent.ACTION_MOVE:
                    for (int i = 0; i < e.getPointerCount(); i++) {
                        int id = e.getPointerId(i);
                        float x = e.getX(i), y = e.getY(i);
                        if (id == stickPointer) setStick(x, y);
                        else if (id == camPointer) {
                            // the drag is the mouse of the game's camera (it takes the mouse before the stick)
                            if (!veh)
                                GameActivity.nativeLook(Math.round((x - camLastX) * camMul * 0.9f), Math.round((y - camLastY) * camMul * 0.9f));
                            // aiming and the vehicle's camera turn with the right stick
                            float k = camMul / (h * 0.05f);
                            GameActivity.nativePadAxis(A_RX, axisVal(camCurve((x - camLastX) * k)));
                            GameActivity.nativePadAxis(A_RY, axisVal(camCurve((y - camLastY) * k)));
                            camLastX = x; camLastY = y;
                            camX = x; camY = y;
                            removeCallbacks(camStop);
                            postDelayed(camStop, 250);
                        }
                    }
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                case MotionEvent.ACTION_CANCEL: {
                    int id = e.getPointerId(idx);
                    if (action == MotionEvent.ACTION_CANCEL) { releaseAll(); break; }
                    if (id == stickPointer) releaseStick();
                    else if (id == camPointer) {
                        camPointer = -1;
                        GameActivity.nativePadAxis(A_RX, 0);
                        GameActivity.nativePadAxis(A_RY, 0);
                    } else {
                        for (Btn b : btns) if (b.pointer == id) press(b, false, -1);
                        for (Btn b : nav) if (b.pointer == id) press(b, false, -1);
                        if (menuNav != null) for (Btn b : menuNav) if (b.pointer == id) press(b, false, -1);
                    }
                    break;
                }
            }
        } catch (UnsatisfiedLinkError err) {
            // engine not loaded yet
        }
        invalidate();
        return true;
    }

    // Enter, which skips the cutscenes (ESC would pause)
    private void key(boolean down) {
        if (down) org.libsdl.app.SDLActivity.onNativeKeyDown(android.view.KeyEvent.KEYCODE_ENTER);
        else org.libsdl.app.SDLActivity.onNativeKeyUp(android.view.KeyEvent.KEYCODE_ENTER);
    }

    // the game's look-around only answers past 78% of the stick (CPad::LookAroundLeftRight): a moving finger goes over it
    private static float camCurve(float v) {
        float a = Math.abs(v);
        if (a < 0.06f) return 0f;
        return Math.signum(v) * (0.82f + 0.18f * Math.min(1f, a));
    }

    private static float clamp(float v) { return Math.max(-1f, Math.min(1f, v)); }

    private void releaseAll() {
        releaseStick();
        camPointer = -1;
        GameActivity.nativePadAxis(A_RX, 0);
        GameActivity.nativePadAxis(A_RY, 0);
        for (Btn b : btns) if (b.down) press(b, false, -1);
        for (Btn b : nav) if (b.down) press(b, false, -1);
        if (menuNav != null) for (Btn b : menuNav) if (b.down) press(b, false, -1);
    }
}

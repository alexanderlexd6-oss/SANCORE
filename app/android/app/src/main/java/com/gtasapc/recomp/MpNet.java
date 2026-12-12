package com.gtasapc.recomp;

import java.io.*;
import java.net.*;
import java.util.*;

/**
 * The multiplayer lobby on the local network (same Wi-Fi or hotspot):
 *  - a room code that stands for the host's address (a random salt makes it different for every room);
 *  - a small TCP lobby (port 7790): the players' names, their ping, and the host's "start";
 *  - a UDP beacon (port 7791) that public rooms send, so the "Games" screen can list them.
 * The game itself (ENet, port 7788) starts afterwards, inside the engine.
 */
final class MpNet {
    static final int LOBBY_PORT = 7790, BEACON_PORT = 7791;
    /** The players' small profile photos (JPEG), by name; the host sends each one once, when it joins. */
    static final java.util.concurrent.ConcurrentHashMap<String, byte[]> photos = new java.util.concurrent.ConcurrentHashMap<>();
    static String b64(byte[] b) { return android.util.Base64.encodeToString(b, android.util.Base64.NO_WRAP); }
    static byte[] unb64(String s) { try { return android.util.Base64.decode(s, android.util.Base64.NO_WRAP); } catch (Exception e) { return null; } }
    private static final String ABC = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

    // ------------------------------------------------------------------ the code
    static String makeCode(String ip) {
        try {
            byte[] b = InetAddress.getByName(ip).getAddress();
            long v = ((b[0] & 255L) << 24) | ((b[1] & 255L) << 16) | ((b[2] & 255L) << 8) | (b[3] & 255L);
            long salt = new Random().nextInt(256);
            long x = (v ^ ((salt * 0x9E3779B1L) & 0xFFFFFFFFL)) & 0xFFFFFFFFL;
            long all = (salt << 32) | x;
            char[] c = new char[8];
            for (int i = 7; i >= 0; i--) { c[i] = ABC.charAt((int) (all & 31)); all >>= 5; }
            String s = new String(c);
            return "SA-" + s.substring(0, 4) + "-" + s.substring(4);
        } catch (Exception e) { return "SA-0000-0000"; }
    }

    /** The host's address behind a code, or null if the code is not valid. */
    static String decodeCode(String code) {
        if (code == null) return null;
        String s = code.toUpperCase(Locale.ROOT).replace("#", "").replace("-", "").replace(" ", "");
        if (s.startsWith("SA")) s = s.substring(2);
        s = s.replace('O', '0').replace('I', '1').replace('L', '1').replace('U', 'V');
        if (s.length() != 8) return null;
        long all = 0;
        for (int i = 0; i < 8; i++) { int d = ABC.indexOf(s.charAt(i)); if (d < 0) return null; all = (all << 5) | d; }
        long salt = (all >> 32) & 255, x = all & 0xFFFFFFFFL;
        long v = (x ^ ((salt * 0x9E3779B1L) & 0xFFFFFFFFL)) & 0xFFFFFFFFL;
        return ((v >> 24) & 255) + "." + ((v >> 16) & 255) + "." + ((v >> 8) & 255) + "." + (v & 255);
    }

    /** This phone's address on its Wi-Fi / hotspot (the one the other phones can reach). */
    static String bestAddress() {
        String any = null;
        try {
            for (Enumeration<NetworkInterface> e = NetworkInterface.getNetworkInterfaces(); e.hasMoreElements();) {
                NetworkInterface ni = e.nextElement();
                if (!ni.isUp() || ni.isLoopback()) continue;
                String n = ni.getName().toLowerCase(Locale.ROOT);
                for (Enumeration<InetAddress> a = ni.getInetAddresses(); a.hasMoreElements();) {
                    InetAddress ia = a.nextElement();
                    if (!(ia instanceof Inet4Address)) continue;
                    if (n.startsWith("wlan") || n.startsWith("ap") || n.startsWith("swlan") || n.startsWith("eth")) return ia.getHostAddress();
                    if (!n.startsWith("rmnet") && !n.startsWith("ccmni") && !n.startsWith("v4-") && any == null) any = ia.getHostAddress();
                }
            }
        } catch (Exception ex) { }
        return any;
    }

    static String clean(String s) {
        s = s == null ? "" : s.replaceAll("[\\t\\r\\n]", " ").trim();
        return s.isEmpty() ? "CJ" : (s.length() > 24 ? s.substring(0, 24) : s);
    }

    // ------------------------------------------------------------------ what the screens get
    static final class Player { String name; int ping; boolean host; }

    interface Listener {
        void onPlayers(List<Player> list, int max);   // any thread
        void onStart(String hostAddr);                // clients: the host pressed "start"
        void onClosed(String why);                    // clients: "closed", "full", "lost"
    }

    // ------------------------------------------------------------------ the host's room
    static final class Host {
        final String name, code, ip; final int max; final boolean pub; final Listener ls; final byte[] photo;
        private ServerSocket ss; private volatile boolean open = true;
        private final List<Conn> conns = Collections.synchronizedList(new ArrayList<Conn>());
        private DatagramSocket beacon;

        class Conn {
            Socket s; OutputStream out; String name = "?"; volatile int ping; boolean hello; byte[] photo;
            synchronized void send(String line) { try { out.write((line + "\n").getBytes("UTF-8")); out.flush(); } catch (Exception e) { drop(this); } }
        }

        Host(String name, int max, boolean pub, String ip, byte[] photo, Listener ls) {
            this.photo = photo;
            this.name = clean(name); this.max = Math.max(2, Math.min(16, max)); this.pub = pub; this.ip = ip; this.ls = ls;
            this.code = makeCode(ip);
            photos.clear(); if (photo != null) photos.put(this.name, photo);
        }

        String start() {
            try {
                ss = new ServerSocket(); ss.setReuseAddress(true); ss.bind(new InetSocketAddress(LOBBY_PORT));
            } catch (Exception e) { return e.getMessage() == null ? "error" : e.getMessage(); }
            new Thread(this::acceptLoop, "mp-accept").start();
            new Thread(this::tickLoop, "mp-tick").start();
            if (pub) new Thread(this::beaconLoop, "mp-beacon").start();
            push();
            return null;
        }

        private void acceptLoop() {
            while (open) {
                try {
                    final Socket s = ss.accept();
                    s.setTcpNoDelay(true);
                    new Thread(() -> serve(s), "mp-conn").start();
                } catch (Exception e) { if (open) try { Thread.sleep(200); } catch (Exception x) { } }
            }
        }

        private void serve(Socket s) {
            Conn c = new Conn();
            try {
                c.s = s; c.out = s.getOutputStream();
                BufferedReader in = new BufferedReader(new InputStreamReader(s.getInputStream(), "UTF-8"));
                String line;
                while (open && (line = in.readLine()) != null) {
                    if (line.startsWith("HELLO\t")) {
                        if (conns.size() + 1 >= max) { c.send("FULL"); break; }
                        String[] hf = line.split("\t");
                        c.name = clean(hf.length > 1 ? hf[1] : ""); c.hello = true;
                        if (hf.length > 2) { c.photo = unb64(hf[2]); if (c.photo != null && c.photo.length > 20000) c.photo = null; }
                        if (c.photo != null) photos.put(c.name, c.photo);
                        // the newcomer gets everyone's photo, everyone gets the newcomer's
                        if (photo != null) c.send("AV\t" + name + "\t" + b64(photo));
                        synchronized (conns) {
                            for (Conn o : new ArrayList<>(conns)) if (o.photo != null) c.send("AV\t" + o.name + "\t" + b64(o.photo));
                            if (c.photo != null) for (Conn o : new ArrayList<>(conns)) o.send("AV\t" + c.name + "\t" + b64(c.photo));
                        }
                        conns.add(c);
                        push();
                    } else if (line.startsWith("PONG\t")) {
                        try { c.ping = (int) Math.max(1, (System.nanoTime() - Long.parseLong(line.substring(5))) / 1000000L); } catch (Exception e) { }
                    }
                }
            } catch (Exception e) { }
            drop(c);
            try { s.close(); } catch (Exception e) { }
        }

        private void drop(Conn c) { if (conns.remove(c)) push(); }

        private void tickLoop() {
            while (open) {
                synchronized (conns) { for (Conn c : new ArrayList<>(conns)) c.send("PING\t" + System.nanoTime()); }
                push();
                try { Thread.sleep(1000); } catch (Exception e) { }
            }
        }

        List<Player> players() {
            List<Player> l = new ArrayList<>();
            Player h = new Player(); h.name = name; h.host = true; l.add(h);
            synchronized (conns) { for (Conn c : conns) { Player p = new Player(); p.name = c.name; p.ping = c.ping; l.add(p); } }
            return l;
        }

        private void push() {
            List<Player> l = players();
            StringBuilder sb = new StringBuilder("LIST\t" + max);
            for (Player p : l) sb.append('\t').append(p.name).append('\t').append(p.ping).append('\t').append(p.host ? 1 : 0);
            String msg = sb.toString();
            synchronized (conns) { for (Conn c : new ArrayList<>(conns)) c.send(msg); }
            ls.onPlayers(l, max);
        }

        private void beaconLoop() {
            try {
                beacon = new DatagramSocket(); beacon.setBroadcast(true);
                while (open) {
                    byte[] d = ("SAMP1\t" + code + "\t" + name + "\t" + (conns.size() + 1) + "\t" + max).getBytes("UTF-8");
                    for (InetAddress b : broadcasts()) {
                        try { beacon.send(new DatagramPacket(d, d.length, b, BEACON_PORT)); } catch (Exception e) { }
                    }
                    Thread.sleep(1500);
                }
            } catch (Exception e) { }
        }

        /** The host presses start: everyone gets told, then the room closes (the game's own network takes over). */
        void startGame() {
            synchronized (conns) { for (Conn c : new ArrayList<>(conns)) c.send("START\t" + ip); }
            try { Thread.sleep(150); } catch (Exception e) { }
            close();
        }

        void close() {
            if (!open) return;
            open = false;
            synchronized (conns) { for (Conn c : new ArrayList<>(conns)) { c.send("CLOSE"); try { c.s.close(); } catch (Exception e) { } } }
            try { ss.close(); } catch (Exception e) { }
            try { if (beacon != null) beacon.close(); } catch (Exception e) { }
        }
    }

    static List<InetAddress> broadcasts() {
        List<InetAddress> l = new ArrayList<>();
        try { l.add(InetAddress.getByName("255.255.255.255")); } catch (Exception e) { }
        try {
            for (Enumeration<NetworkInterface> e = NetworkInterface.getNetworkInterfaces(); e.hasMoreElements();) {
                NetworkInterface ni = e.nextElement();
                if (!ni.isUp() || ni.isLoopback()) continue;
                for (InterfaceAddress ia : ni.getInterfaceAddresses()) if (ia.getBroadcast() != null) l.add(ia.getBroadcast());
            }
        } catch (Exception ex) { }
        return l;
    }

    // ------------------------------------------------------------------ a joiner
    static final class Client {
        final Listener ls; private Socket s; private OutputStream out; private volatile boolean open = true;
        Client(Listener ls) { this.ls = ls; }

        /** Connects in the background; reports through the listener. */
        void join(final String ip, final String name, final byte[] photo) {
            photos.clear(); if (photo != null) photos.put(clean(name), photo);
            new Thread(() -> {
                try {
                    s = new Socket(); s.setTcpNoDelay(true);
                    s.connect(new InetSocketAddress(ip, LOBBY_PORT), 5000);
                    out = s.getOutputStream();
                    send("HELLO\t" + clean(name) + (photo != null ? "\t" + b64(photo) : ""));
                    BufferedReader in = new BufferedReader(new InputStreamReader(s.getInputStream(), "UTF-8"));
                    String line;
                    while (open && (line = in.readLine()) != null) {
                        String[] f = line.split("\t");
                        if (f[0].equals("PING") && f.length > 1) send("PONG\t" + f[1]);
                        else if (f[0].equals("AV") && f.length > 2) { byte[] pb = unb64(f[2]); if (pb != null) photos.put(f[1], pb); }
                        else if (f[0].equals("LIST") && f.length > 1) {
                            List<Player> l = new ArrayList<>();
                            int max = 2; try { max = Integer.parseInt(f[1]); } catch (Exception e) { }
                            for (int i = 2; i + 2 < f.length; i += 3) {
                                Player p = new Player(); p.name = f[i];
                                try { p.ping = Integer.parseInt(f[i + 1]); } catch (Exception e) { }
                                p.host = f[i + 2].equals("1"); l.add(p);
                            }
                            ls.onPlayers(l, max);
                        } else if (f[0].equals("START")) { open = false; ls.onStart(f.length > 1 ? f[1] : ip); return; }
                        else if (f[0].equals("CLOSE")) { open = false; ls.onClosed("closed"); return; }
                        else if (f[0].equals("FULL")) { open = false; ls.onClosed("full"); return; }
                    }
                    if (open) ls.onClosed("lost");
                } catch (Exception e) { if (open) ls.onClosed("lost"); }
            }, "mp-client").start();
        }

        private synchronized void send(String l) { try { out.write((l + "\n").getBytes("UTF-8")); out.flush(); } catch (Exception e) { } }

        void leave() { open = false; try { if (s != null) s.close(); } catch (Exception e) { } }
    }

    // ------------------------------------------------------------------ public rooms on the network
    static final class Room { String code, name, ip; int players, max; long seen; }

    static final class Finder {
        private volatile boolean open = true; private DatagramSocket sock; private android.net.wifi.WifiManager.MulticastLock lock;
        final Map<String, Room> rooms = Collections.synchronizedMap(new LinkedHashMap<String, Room>());

        void start(android.content.Context c) {
            try {
                android.net.wifi.WifiManager wm = (android.net.wifi.WifiManager) c.getApplicationContext().getSystemService(android.content.Context.WIFI_SERVICE);
                if (wm != null) { lock = wm.createMulticastLock("samp"); lock.setReferenceCounted(false); lock.acquire(); }
            } catch (Exception e) { }
            new Thread(() -> {
                try {
                    sock = new DatagramSocket(null); sock.setReuseAddress(true); sock.setBroadcast(true);
                    sock.bind(new InetSocketAddress(BEACON_PORT)); sock.setSoTimeout(500);
                    byte[] buf = new byte[512];
                    while (open) {
                        try {
                            DatagramPacket p = new DatagramPacket(buf, buf.length);
                            sock.receive(p);
                            String[] f = new String(p.getData(), 0, p.getLength(), "UTF-8").split("\t");
                            if (f.length >= 5 && f[0].equals("SAMP1")) {
                                Room r = new Room(); r.code = f[1]; r.name = f[2]; r.ip = p.getAddress().getHostAddress(); r.seen = System.currentTimeMillis();
                                try { r.players = Integer.parseInt(f[3]); r.max = Integer.parseInt(f[4]); } catch (Exception e) { }
                                rooms.put(r.code, r);
                            }
                        } catch (SocketTimeoutException e) { }
                        long now = System.currentTimeMillis();
                        synchronized (rooms) { for (Iterator<Room> it = rooms.values().iterator(); it.hasNext();) if (now - it.next().seen > 5000) it.remove(); }
                    }
                } catch (Exception e) { }
            }, "mp-finder").start();
        }

        List<Room> list() { synchronized (rooms) { return new ArrayList<>(rooms.values()); } }

        void stop() {
            open = false;
            try { if (sock != null) sock.close(); } catch (Exception e) { }
            try { if (lock != null && lock.isHeld()) lock.release(); } catch (Exception e) { }
        }
    }
}

package com.gtasapc.recomp;

import android.content.Context;
import android.content.SharedPreferences;
import java.util.HashSet;
import java.util.Set;

/** Short, simple achievements. v[] comes from the engine: 0 money, 1 wanted stars, 2 armour, 3 minutes played, 4 people killed, 5 respect,
 *  6 times arrested, 7 sex appeal, 8 vehicle type + 1 (0 on foot), 9 health. Vehicle types: 1 car, 2 monster truck, 3 quad, 4 heli, 5 plane, 6 boat, 10 bike, 11 BMX. */
final class Achievements {
    static final class A {
        final String id, en, es, den, des;
        A(String id, String en, String es, String den, String des) { this.id = id; this.en = en; this.es = es; this.den = den; this.des = des; }
        String name(Context c) { return L.lang(c) == 1 ? es : en; }
        String desc(Context c) { return L.lang(c) == 1 ? des : den; }
    }

    static final A[] ALL = {
        new A("steps", "First Steps", "Primeros pasos", "Play for 1 minute", "Juega 1 minuto"),
        new A("hour", "Getting Hooked", "Enganchado", "Play for 1 hour", "Juega 1 hora"),
        new A("hours10", "Veteran of Los Santos", "Veterano de Los Santos", "Play for 10 hours", "Juega 10 horas"),
        new A("car", "Behind the Wheel", "Al volante", "Drive a car", "Conduce un coche"),
        new A("bike", "Biker", "Motero", "Ride a motorbike", "Monta una moto"),
        new A("bmx", "Pedal Power", "A pedalear", "Ride a bicycle", "Monta una bicicleta"),
        new A("heli", "Chopper Pilot", "Piloto de helicóptero", "Fly a helicopter", "Pilota un helicóptero"),
        new A("plane", "Up in the Air", "Por los aires", "Fly a plane", "Pilota un avión"),
        new A("boat", "Sea Dog", "Lobo de mar", "Drive a boat", "Conduce una lancha"),
        new A("wanted1", "Wanted", "Buscado", "Get 1 wanted star", "Consigue 1 estrella de búsqueda"),
        new A("wanted3", "Hot Pursuit", "Persecución", "Get 3 wanted stars", "Consigue 3 estrellas de búsqueda"),
        new A("wanted6", "Public Enemy No. 1", "Enemigo público n.º 1", "Reach 6 wanted stars", "Llega a 6 estrellas de búsqueda"),
        new A("armor", "Full Vest", "Chaleco completo", "Have 100% armour", "Ten el 100% de chaleco"),
        new A("arrest", "Behind Bars", "A la sombra", "Get arrested", "Que te arresten"),
        new A("kill1", "First Blood", "Primera sangre", "Kill 1 person", "Mata a 1 persona"),
        new A("kill100", "Trigger Happy", "Gatillo fácil", "Kill 100 people", "Mata a 100 personas"),
        new A("money1k", "Pocket Money", "Algo de efectivo", "Have $1,000", "Ten $1,000"),
        new A("money10k", "Making Ends Meet", "Fin de mes", "Have $10,000", "Ten $10,000"),
        new A("money100k", "Well Off", "Bien acomodado", "Have $100,000", "Ten $100,000"),
        new A("money1m", "Millionaire", "Millonario", "Have $1,000,000", "Ten $1,000,000"),
        new A("saved", "Safe and Sound", "A salvo", "Save the game", "Guarda la partida"),
    };

    static boolean test(String id, int[] v) {
        int veh = v[8];
        switch (id) {
            case "steps": return v[3] >= 1;
            case "hour": return v[3] >= 60;
            case "hours10": return v[3] >= 600;
            case "car": return veh == 1 || veh == 2;
            case "bike": return veh == 10;
            case "bmx": return veh == 11;
            case "heli": return veh == 4;
            case "plane": return veh == 5;
            case "boat": return veh == 6;
            case "wanted1": return v[1] >= 1;
            case "wanted3": return v[1] >= 3;
            case "wanted6": return v[1] >= 6;
            case "armor": return v[2] >= 100;
            case "arrest": return v[6] >= 1;
            case "kill1": return v[4] >= 1;
            case "kill100": return v[4] >= 100;
            case "money1k": return v[0] >= 1000;
            case "money10k": return v[0] >= 10000;
            case "money100k": return v[0] >= 100000;
            case "money1m": return v[0] >= 1000000;
            default: return false;
        }
    }

    static SharedPreferences sp(Context c) { return c.getSharedPreferences("recomp", Context.MODE_PRIVATE); }

    static Set<String> unlocked(Context c) { return new HashSet<>(sp(c).getStringSet("achv", new HashSet<String>())); }

    /** Marks one as unlocked; null when it already was. */
    static A unlock(Context c, String id) {
        Set<String> s = unlocked(c);
        if (s.contains(id)) return null;
        s.add(id);
        sp(c).edit().putStringSet("achv", s).apply();
        for (A a : ALL) if (a.id.equals(id)) return a;
        return null;
    }

    /** Checks the numbers; returns the ones just unlocked. */
    static java.util.List<A> check(Context c, int[] v) {
        java.util.ArrayList<A> out = new java.util.ArrayList<>();
        if (v == null || v.length < 10) return out;
        Set<String> have = unlocked(c);
        for (A a : ALL) if (!have.contains(a.id) && test(a.id, v)) { A n = unlock(c, a.id); if (n != null) out.add(n); }
        return out;
    }
}

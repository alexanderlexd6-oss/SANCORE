package com.gtasapc.recomp;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.util.HashMap;

/** The icons of the touch buttons that follow what the player has: the weapon in hand and the vehicle next to him. */
final class Icons {
    private static final HashMap<String, Bitmap> CACHE = new HashMap<>();

    static Bitmap get(Context c, String name) {
        if (name == null) return null;
        Bitmap b = CACHE.get(name);
        if (b != null) return b;
        int id = c.getResources().getIdentifier("ic_" + name, "drawable", c.getPackageName());
        if (id == 0) return null;
        b = BitmapFactory.decodeResource(c.getResources(), id);
        if (b != null) CACHE.put(name, b);
        return b;
    }

    /** The weapon type (the engine's eWeaponType) to its icon. */
    static String weapon(int t) {
        switch (t) {
            case 0: return "puno";
            case 1: return "puno_americano";
            case 2: return "palo_golf";
            case 3: return "porra";
            case 4: return "cuchillo";
            case 5: return "bate";
            case 6: return "pala";
            case 7: return "palo_billar";
            case 8: return "katana";
            case 9: return "motosierra";
            case 10: case 11: case 12: case 13: return "objeto";
            case 14: return "flores";
            case 15: return "palo_billar";
            case 16: return "granada";
            case 17: return "gas";
            case 18: return "molotov";
            case 19: case 20: case 35: return "rpg";
            case 22: return "pistola";
            case 23: return "silenciada";
            case 24: return "desert";
            case 25: return "escopeta";
            case 26: return "recortada";
            case 27: return "escopeta_combate";
            case 28: return "micro_smg";
            case 29: return "smg";
            case 30: return "ak47";
            case 31: return "m4";
            case 32: return "smg_dual";
            case 33: return "rifle";
            case 34: return "francotirador";
            case 36: return "misil_termico";
            case 37: return "lanzallamas";
            case 38: return "minigun";
            case 39: return "cargas";
            case 40: return "detonador";
            case 41: return "gas";
            case 42: return "extintor";
            case 43: return "camara";
            case 44: return "vision_nocturna";
            case 45: return "vision_termica";
            case 46: return "paracaidas";
            default: return "puno";
        }
    }

    /** A vehicle's model number (and its type, for the ones not listed) to its icon. */
    static String vehicle(int model, int type) {
        switch (model) {
            case 468: case 581: return "moto_sanchez";
            case 522: return "nrg500";
            case 463: return "chopper";
            case 523: return "moto_policia";
            case 462: return "scooter";
            case 481: return "bmx";
            case 510: return "bici_montana";
            case 509: return "bici_carreras";
            case 471: return "cuatrimoto";
            case 457: return "golf";
            case 572: return "cortacesped";
            case 487: case 488: return "helicoptero";
            case 425: return "heli_militar";
            case 520: return "caza";
            case 512: return "fumigadora";
            case 432: return "tanque";
            case 444: return "monster";
            case 407: case 544: return "bomberos";
            case 596: case 597: case 598: case 599: case 427: case 528: case 601: return "patrulla";
            case 416: return "ambulancia";
            case 525: return "grua";
            case 430: return "lancha_policia";
            case 452: case 493: case 446: case 453: case 454: case 484: case 473: case 472: case 595: return "lancha_rapida";
            case 539: return "hovercraft";
            case 403: case 514: case 515: return "camion_cabina";
            case 537: case 538: case 569: case 570: return "tren";
            case 492: return "sedan";
            case 411: case 541: case 451: case 429: case 506: case 402: return "deportivo";
            case 567: case 575: case 534: case 535: case 536: return "lowrider";
            case 475: case 439: case 576: return "muscle";
            case 554: case 543: case 478: case 422: return "camioneta";
            case 482: return "furgon";
            case 440: case 459: case 483: case 413: case 414: return "furgoneta";
            case 409: return "limusina";
            case 489: case 579: case 500: case 505: case 400: return "rancher";
            case 568: return "buggy";
            case 495: return "dunas";
            case 574: return "barredora";
            case 442: return "funebre";
            case 420: case 438: return "taxi";
            case 502: case 503: case 494: case 559: return "hotring";
            case 406: return "dumper";
            case 524: return "cementera";
            case 485: return "equipaje";
            case 531: return "tractor";
            case 532: return "cosechadora";
            case 530: return "montacargas";
            case 521: return "fcr900";
            case 586: return "wayfarer";
            case 448: return "pizzaboy";
            case 461: return "pcj600";
            case 513: return "stuntplane";
            case 593: return "dodo";
            case 519: return "shamal";
            case 497: return "heli_policia";
            case 417: case 548: return "leviathan";
            default: break;
        }
        switch (type) {   // the kind of vehicle
            case 1: return "monster";
            case 2: return "cuatrimoto";
            case 3: case 7: return "helicoptero";
            case 4: case 8: return "avioneta";
            case 5: return "lancha_rapida";
            case 6: return "tren";
            case 9: return "moto_sanchez";
            case 10: return "bmx";
            case 11: return "camion_cabina";
            default: return "sedan";
        }
    }
}

package com.gtasapc.recomp;

import android.content.Context;
import java.util.HashMap;
import java.util.Locale;

/** English / Spanish for the launcher's own texts: the English text is the key, Spanish is looked up. */
final class L {
    private static final HashMap<String, String> ES = new HashMap<>();
    private static void a(String en, String es) { ES.put(en, es); }
    static {
        a("BACK", "VOLVER");
        a("Resume", "Continuar");
        a("Maximum", "Máxima");
        a("Very long", "Muy larga");
        a("Long", "Larga");
        a("Short", "Corta");
        a("Very short", "Muy corta");
        a("By quality", "Según la calidad");
        a("Draw distance", "Distancia de dibujado");
        a("Applied", "Aplicado");
        a("Stats", "Estadísticas");
        a("Map", "Mapa");
        a("1080p", "1080p");
        a("720p", "720p");
        a("Manual", "Manual");
        a("Automatic", "Automática");
        a("Automatic optimization", "Optimización automática");
        a("Graphics quality", "Calidad gráfica");
        a("Vertical sync", "Sincronización vertical");
        a("Automatic screen adaptation", "Adaptación automática de pantalla");
        a("Aspect ratio correction", "Corrección de proporciones");
        a("Fullscreen cutscenes", "Cinemáticas a pantalla completa");
        a("Image scaling", "Escalado de imagen");
        a("GRAPHICS", "PANTALLA Y GRÁFICOS");
        a("Could not use that picture", "No se pudo usar esa imagen");
        a("Photo saved", "Foto guardada");
        a("Countryside", "Campo");
        a("Money", "Dinero");
        a("Play time", "Tiempo jugado");
        a("CHANGE PHOTO", "CAMBIAR FOTO");
        a("Delete", "Eliminar");
        a("Delete this saved game? It is only set aside, it is not erased.", "¿Eliminar esta partida guardada? Solo se aparta, no se borra del todo.");
        a("DELETE", "ELIMINAR");
        a("NO", "NO");
        a("YES", "SÍ");
        a("Campaign / Co-op", "Campaña / Cooperativo");
        a("FRIENDLY FIRE", "FUEGO AMIGO");
        a("LOBBY", "SALA DE ESPERA");
        a("STORY + MULTIPLAYER", "HISTORIA + MULTIJUGADOR");
        a("LOBBY SETTINGS", "CONFIGURACIÓN DE SALA");
        a("GAME MODE", "MODO DE JUEGO");
        a("STORY MODE + MULTIPLAYER", "MODO HISTORIA + MULTIJUGADOR");
        a("SERVER TYPE", "TIPO DE SERVIDOR");
        a("PUBLIC", "PÚBLICO");
        a("PRIVATE", "PRIVADO");
        a("PLAYER LIMIT", "LÍMITE DE JUGADORES");
        a("PLAYERS", "JUGADORES");
        a("Public: shown in Games to the phones on the same network, and joinable with the code.", "Público: aparece en Partidas a los teléfonos de la misma red, y se puede entrar con el código.");
        a("Private: only the phones that have the code can join.", "Privado: solo entran los teléfonos que tengan el código.");
        a("Everyone needs this app on the same Wi-Fi or hotspot.", "Todos necesitan esta app y estar en el mismo Wi-Fi o punto de acceso.");
        a("CANCEL", "CANCELAR");
        a("CREATE SERVER", "CREAR SERVIDOR");
        a("LOAD GAME", "CARGAR PARTIDA");
        a("LOAD", "CARGAR");
        a("Saved game", "Partida guardada");
        a("Date", "Fecha");
        a("INVITE CODE", "CÓDIGO DE INVITACIÓN");
        a("CODE", "CÓDIGO");
        a("Code copied", "Código copiado");
        a("PLAYERS CONNECTED", "JUGADORES CONECTADOS");
        a("Host", "Anfitrión");
        a("HOST", "ANFITRIÓN");
        a("CONNECTED", "CONECTADO");
        a("READY", "LISTO");
        a("START GAME", "INICIAR PARTIDA");
        a("WAITING FOR THE HOST", "ESPERANDO AL ANFITRIÓN");
        a("Connecting", "Conectando");
        a("PUBLIC GAMES", "PARTIDAS PÚBLICAS");
        a("PUBLIC ROOMS ON YOUR NETWORK", "SALAS PÚBLICAS EN TU RED");
        a("Looking for public rooms. They must be on the same Wi-Fi or hotspot.", "Buscando salas públicas. Deben estar en el mismo Wi-Fi o punto de acceso.");
        a("JOIN", "UNIRSE");
        a("JOIN WITH CODE", "UNIRSE CON CÓDIGO");
        a("Invite code", "Código de invitación");
        a("That code is not valid", "Ese código no es válido");
        a("Could not connect to the room", "No se pudo conectar a la sala");
        a("The room is full", "La sala está llena");
        a("The host closed the room", "El anfitrión cerró la sala");
        a("Could not open the room", "No se pudo abrir la sala");
        a("Connect to a Wi-Fi or turn on the hotspot first", "Conéctate a un Wi-Fi o activa el punto de acceso primero");
        a("EDIT PROFILE", "EDITAR PERFIL");
        a("Profile picture", "Foto de perfil");
        a("Change name", "Modificar nombre");
        a("NICKNAME", "NOMBRE DE JUGADOR");
        a("Max. 16 characters", "Máx. 16 caracteres");
        a("OPEN KEYBOARD", "ABRIR TECLADO");
        a("SAVE CHANGES", "GUARDAR CAMBIOS");
        a("SELECT AVATAR", "SELECCIONAR AVATAR");
        a("Story Mode", "Modo historia"); a("New Game", "Nueva partida"); a("Load Game", "Cargar partida"); a("Join", "Unirse"); a("Games", "Partidas"); a("TO MENU", "IR AL MENÚ"); a("PLAYER NAME", "NOMBRE / APODO"); a("LOCAL NETWORK", "RED LOCAL"); a("CONFIRM", "CONFIRMAR"); a("There is no saved game", "No hay ninguna partida guardada"); a("No games joined yet", "Aún no te has unido a ninguna partida"); a("Host a game", "Crear partida"); a("Join a game", "Unirse a una partida"); a("Host address (to join)", "Dirección del anfitrión (para unirse)"); a("This phone's address", "Dirección de este teléfono"); a("Type the host's address first", "Escribe primero la dirección del anfitrión"); a("Two phones with this app on the same Wi-Fi or hotspot: one hosts, the other types its address and joins. Each sees the other player walk around. Vehicles, missions and the rest come later. Story Mode is not affected.", "Dos teléfonos con esta app en el mismo Wi-Fi o punto de acceso: uno crea la partida, el otro escribe su dirección y se une. Cada uno ve caminar al otro jugador. Vehículos, misiones y lo demás vienen después. El Modo historia no se ve afectado."); a("Multiplayer", "Multijugador"); a("Player name", "Nombre del jugador"); a("Host a game", "Crear partida"); a("Join with a code", "Unirse con código"); a("Coming soon", "Próximamente"); a("Co-op story with friends (SA:COOP). The network is not integrated yet: this screen only prepares the entrance, Story Mode is not affected.", "Historia cooperativa con amigos (SA:COOP). La red aún no está integrada: esta pantalla solo prepara la entrada y el Modo historia no se ve afectado."); a("Continue", "Continuar"); a("Game", "Juego"); a("Settings", "Ajustes"); a("Exit", "Salir");
        a("CONTROLS", "CONTROLES"); a("GAME", "JUEGO"); a("DISPLAY", "PANTALLA"); a("AUDIO", "AUDIO"); a("SAVES", "PARTIDAS"); a("OPTIONS", "OPCIONES");
        a("Controls Opacity", "Opacidad de controles"); a("Controls Size", "Tamaño de controles"); a("Camera Sensitivity", "Sensibilidad de cámara");
        a("Edit Layout (move / resize buttons)", "Editar controles (mover / tamaño)"); a("Restore Defaults", "Restablecer valores");
        a("Keep Screen On", "Mantener pantalla encendida"); a("Hide Mission Icons", "Ocultar iconos de misión"); a("Game Folder", "Carpeta del juego");
        a("Language", "Idioma"); a("Subtitles / HUD", "Subtítulos / HUD"); a("In-game menu", "Menú del juego");
        a("Resolution", "Resolución"); a("Auto Aim", "Apuntado automático"); a("Pick the folder with gta_sa.exe", "Elige la carpeta donde está gta_sa.exe"); a("Could not open the folder picker", "No se pudo abrir el selector de carpetas"); a("gta_sa.exe is not in that folder", "gta_sa.exe no está en esa carpeta"); a("Game folder set", "Carpeta del juego guardada"); a("Could not use that folder", "No se pudo usar esa carpeta"); a("FPS Limit", "Límite de FPS"); a("Show FPS", "Mostrar FPS"); a("Show Temperature (battery)", "Mostrar temperatura (batería)"); a("Show RAM", "Mostrar RAM"); a("Achievements", "Logros"); a("Achievement unlocked", "Logro desbloqueado"); a("Unlocked", "Desbloqueados"); a("Locked", "Pendientes"); a("Show Phone Model", "Mostrar modelo del teléfono");
        a("Anti-Aliasing (MSAA)", "Suavizado (MSAA)"); a("Volume, Radio, Effects", "Volumen, radio, efectos");
        a("Saved Games in the game", "Partidas en el juego"); a("Saved Games in GTASA-saves", "Partidas en GTASA-saves");
        a("Export Saves  (game  >  GTASA-saves)", "Exportar partidas  (juego  >  GTASA-saves)"); a("Import Saves  (GTASA-saves  >  game)", "Importar partidas  (GTASA-saves  >  juego)");
        a("Export", "Exportar"); a("Import", "Importar"); a("Debug Log", "Registro de depuración"); a("Logs Folder", "Carpeta de registros");
        a("Open", "Abrir"); a("Off", "No"); a("On", "Sí"); a("Auto", "Auto"); a("Low", "Baja"); a("Medium", "Media"); a("High", "Alta");
        a("Small", "Pequeño"); a("Normal", "Normal"); a("Large", "Grande"); a("Extra Large", "Muy grande");
        a("Game default", "Del juego"); a("Unlimited", "Sin límite"); a("Not found", "No encontrada");
        a("Restored", "Restablecido");
        a("Restart the game to apply", "Reinicia el juego para aplicar");
        a("SKIP", "SALTAR");
        a("Save Game", "Guardar partida"); a("Are you sure you want to exit?", "¿Seguro que quieres salir?"); a("Accept", "Aceptar"); a("No", "No");
        a("Game saved", "Partida guardada"); a("You can't save during a mission", "No puedes guardar en una misión");
        a("You can't save during a cutscene", "No puedes guardar en una cinemática"); a("You can't save inside a vehicle", "No puedes guardar dentro de un vehículo");
        a("Stand still on foot to save", "Quédate quieto a pie para guardar"); a("You can't save right now", "No puedes guardar ahora");
        a("The save failed", "No se pudo guardar"); a("Saving...", "Guardando..."); a("Last game", "Última partida");
        a("ADD", "AGREGAR"); a("REMOVE", "QUITAR"); a("RESET", "RESTABLECER"); a("DONE", "LISTO"); a("ON FOOT", "A PIE"); a("IN VEHICLE", "EN COCHE");
        a("Nothing to add", "No hay nada que agregar"); a("Add a button", "Agregar un botón");
        a("Drag a button to move it. Tap it and use  -  /  +  to resize, or REMOVE. ADD brings back any button in this mode. The stick can be moved and resized, not removed.",
          "Arrastra un botón para moverlo. Tócalo y usa  -  /  +  para el tamaño, o QUITAR. AGREGAR trae de vuelta cualquier botón en este modo. El stick se mueve y cambia de tamaño, pero no se quita.");
        a("btn_run", "Correr / Sprint"); a("btn_jump", "Saltar"); a("btn_fist", "Puño / Disparar"); a("btn_exit", "Subir al vehículo"); a("btn_aim", "Apuntar");
        a("btn_crouch", "Agacharse"); a("btn_stats", "Estadísticas (CJ)"); a("btn_gas", "Acelerar"); a("btn_brake", "Frenar"); a("btn_hbrake", "Freno de mano");
        a("btn_nos", "Nitro"); a("btn_dbf", "Disparar al frente (moto)"); a("btn_dbl", "Disparo a la izquierda"); a("btn_dbr", "Disparo a la derecha"); a("btn_exitcar", "Bajar del vehículo"); a("btn_horn", "Claxon"); a("btn_stprev", "Radio anterior"); a("btn_stnext", "Radio siguiente");
        a("btn_camera", "Cámara"); a("btn_yes", "Sí"); a("btn_no", "No"); a("btn_pause", "Pausa"); a("btn_phone", "Teléfono (contestar / colgar)"); a("btn_cleo", "Menú CLEO");
        a("Launcher Music", "Música del launcher"); a("Launcher Music Volume", "Volumen de la música"); a("Random radio", "Radio aleatoria"); a("Radio", "Radio");
    }

    private static final HashMap<String, String> EN_BTN = new HashMap<>();
    static {
        String[] k = { "run", "Run / Sprint", "jump", "Jump", "fist", "Punch / Fire", "exit", "Enter vehicle", "aim", "Aim", "crouch", "Crouch", "stats", "Stats (CJ)",
            "gas", "Accelerate", "brake", "Brake", "hbrake", "Handbrake", "nos", "Nitro", "dbf", "Shoot forward (bike)", "dbl", "Drive-by left", "dbr", "Drive-by right", "exitcar", "Exit vehicle", "horn", "Horn", "stprev", "Radio previous",
            "stnext", "Radio next", "camera", "Camera", "yes", "Yes", "no", "No", "pause", "Pause", "phone", "Phone (answer / hang up)", "cleo", "CLEO menu" };
        for (int i = 0; i < k.length; i += 2) EN_BTN.put("btn_" + k[i], k[i + 1]);
    }

    static int lang(Context c) {
        int d = Locale.getDefault().getLanguage().equals("es") ? 1 : 0;
        return c.getSharedPreferences("recomp", Context.MODE_PRIVATE).getInt("lang", d);
    }

    static String es(String en) { String s = ES.get(en); return s != null ? s : en; }

    static String t(Context c, String en) {
        if (en == null) return null;
        if (lang(c) == 0) return en.startsWith("btn_") ? EN_BTN.getOrDefault(en, en) : en;
        String s = ES.get(en);
        return s != null ? s : en;
    }
}

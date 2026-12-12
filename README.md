<p align="center">
  <img src="assets/icon.png" alt="SANCORE" width="140">
</p>

<h1 align="center">SANCORE</h1>
<p align="center"><b>BETA</b> · Adaptación independiente para ejecutar la versión de PC de GTA San Andreas en Android</p>

---

## Requisitos

**Mínimos (estimados)**

| | |
|---|---|
| Android | 11 o superior (API 30) |
| Procesador | 64 bits (arm64-v8a) |
| GPU | OpenGL ES 2.0 o superior |
| RAM | 3 GB |
| Almacenamiento | ~6 GB libres, más tus partidas |
| Permiso | "Acceso a todos los archivos" |
| Juego | Tu propia copia de GTA San Andreas de PC (carpeta con `gta_sa.exe`) |

**Recomendados (equipo de pruebas)**

- Motorola One Fusion: Snapdragon 710 (arm64) · GPU Adreno 616 · pantalla de 60 Hz · Android 11 o superior
- 4 GB de RAM o más
- 720p o 1080p, entre 30 y 60 FPS (en 1080p puede bajar a ~44-55 según la zona)

> Los mínimos son estimaciones: por ahora solo se ha probado en el equipo recomendado.

---

## Aviso de beta

SANCORE está en desarrollo y **puede fallar**. Las funciones, controles y características pueden cambiar entre versiones, y algunas funciones son experimentales.

**Si encuentras un error**, abre un *issue* e incluye:

1. Modelo del teléfono y versión de Android.
2. Versión de SANCORE.
3. Qué estabas haciendo cuando falló.
4. Los archivos `run.log` y `recomp.log` de `/storage/emulated/0/GTASA-recomp-logs/`.

**Recomendaciones**

- Desinstala la versión anterior antes de instalar una nueva.
- Respalda tus partidas con *Exportar partidas* (Ajustes → SAVES).
- El multijugador funciona solo en red local (Wi-Fi o punto de acceso), sin servidores por internet.

---

## Cómo se usa

1. Instala el APK.
2. Concede el permiso de acceso a todos los archivos.
3. Si SANCORE no encuentra la carpeta del juego, elígela a mano (Ajustes → GAME → Game Folder).
4. Juega.

---

## Aviso legal

- **SANCORE NO incluye el juego original** Grand Theft Auto: San Andreas, ni archivos suyos (ejecutables, modelos, texturas, sonidos, música).
- Cada usuario debe aportar **su propia copia, obtenida legalmente**.
- No incluye todos los mods de PC ni garantiza su compatibilidad, ni el funcionamiento en todos los dispositivos Android.
- SANCORE es un proyecto independiente y **no está afiliado, patrocinado ni respaldado por Rockstar Games ni Take-Two Interactive**. *Grand Theft Auto*, *GTA San Andreas* y sus elementos originales pertenecen a sus respectivos propietarios.
- No pidas ni compartas aquí archivos del juego: serán eliminados.
- Licencia: **GNU GPL v3** (ver [LICENSE](LICENSE)). SANCORE se basa en un port de código abierto del motor del juego bajo esa misma licencia.
- Software proporcionado "tal cual", sin garantía de ningún tipo.

---

<p align="center">
  <img src="assets/icon.png" alt="SANCORE" width="56"><br>
  <sub>SANCORE · Beta</sub>
</p>

---

## Código fuente y compilación

El código fuente completo (licencia **GPLv3**) está en este repositorio:

- `engine/` – motor (port de Linux de *gtasa-pc-matching*: SDL2 + GLES2 + OpenAL).
- `app/android/` – app Android (lanzador, controles táctiles, configuración).
- `.github/workflows/engine-android.yml` – compilación en GitHub Actions; en cada push a `main` genera el APK y lo publica en **Releases** (`v0.1.0-beta`).

Para compilar tu propia copia: haz un fork y ejecuta el workflow (Actions → *Motor Android* → Run workflow).

**Nota:** las imágenes de fondo del menú, el mapa y el logo incluidas aquí son marcadores de posición neutros. No se distribuye ningún archivo de GTA San Andreas; necesitas tu propia copia legal.

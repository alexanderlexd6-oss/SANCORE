# Screen and graphics (Android port)

Launcher: Settings > GRAPHICS. Each option is an environment variable the launcher sets before the engine starts; the
choices persist in the launcher's preferences.

| Option (default)                     | Preference  | Environment                         | What it does in the engine |
|--------------------------------------|-------------|-------------------------------------|----------------------------|
| Resolution: Automatic / 720p / 1080p | resq (0)    | GTASA_PORT_RES_H                    | Picks the back buffer's height (Automatic: 1080 on a phone with >=7 GB and 8 cores, else 720; never above the screen) |
| Automatic screen adaptation (on)     | autoadapt   | GTASA_PORT_NATIVE                   | On: the back buffer has the screen's own proportions (no bars). Off: 16:9 with bars |
| Image scaling: Automatic / Manual    | scalem (0)  | GTASA_PORT_SCALE                    | Automatic: smooth (linear) upscaling to the screen. Manual: sharp pixels (nearest) |
| Aspect ratio correction (on)         | aspfix      | GTASA_PORT_ASPECT                   | CDraw::CalculateAspectRatio follows the screen (vertical view kept, horizontal grows); the HUD scales by the screen's height on both axes (PortHudMultX), anchored to its edges |
| Fullscreen cutscenes (on)            | cutfull     | GTASA_PORT_CUTSCENE_FULL / _MOVIE_FULL | Engine cutscenes: no black bars (CCamera::DrawBordersForWideScreen). Movies (intro videos): fill the screen without stretching, cutting at most a quarter of the picture; off: whole picture with bars |
| FPS limit: 30 / 45 / 60 / Automatic  | fpsl (60)   | GTASA_PORT_MAXFPS                   | RsGlobal.maxFPS with the frame limiter; Automatic: 60 on a strong phone, 45 otherwise |
| Vertical sync (on)                   | vsync       | GTASA_PORT_VSYNC                    | The swap interval of PortWindowSwap |
| Graphics quality: Low/Medium/High/Automatic | gq (Auto) | GTASA_PORT_QUALITY             | The game's draw distance (CRenderer::SetLodDistanceScale) |
| Automatic optimization (on)          | autoopt     | GTASA_PORT_AUTOOPT                  | PortAutoTune: draw distance steps down while the frame rate is under the limit and back up once it holds |

Files: engine/src/Game/Core/dma.h, Renderer/Draw.cpp, Core/Camera.cpp; engine/port/linux/platform/osw_linux.cpp,
window_sdl2.cpp, window_null.cpp, platform.h; renderer/glue/rwmbr_gl.cpp; movie/dshow_ffmpeg.cpp; the launcher's
MenuActivity.java, GameActivity.java, L.java.

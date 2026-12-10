# Meritous for modern Android: porting notes

This is a port of **Meritous 1.5** by Lancer-X/ASCEAI (later maintained by
Sylvain Beucler and Pascal Audoux) from SDL 1.2 to SDL2. It targets modern
64-bit Android with touch controls, and it also builds on desktop.

Meritous is free software under the **GNU GPL, version 3 or later** (see
`COPYING`). All changes described here are under the same licence. Original
credits are in `README` and in the in-game help file (`dat/d/helpfile.txt`).

## Source

- Upstream: `https://salsa.debian.org/games-team/meritous.git`, tag
  `upstream/1.5` (commit 24627b0). It was imported unchanged as the first commit
  of this repository.
- `icon.png` is a symlink upstream. Here it is a plain copy of
  `share/icons/hicolor/256x256/apps/meritous.png`.

## Music

Upstream does not ship the music. According to `dat/m/README-music.txt`, the
original tracker modules cannot legally be redistributed, so **this port
bundles no music**. The game runs normally without it and plays sound effects
only.

The game still plays `dat/m/trackN.{ogg,mp3}` if such files exist (N = 0..12,
see `audio.c`). The bundled SDL2_mixer is built without MOD/XM/S3M support
because the release tarball has no vendored libxmp, so tracker files would have
to be converted to OGG first.

## Stage 2: SDL 1.2 → SDL2 (desktop)

### New files
- `src/platform.c`, `src/platform.h`: the SDL2 platform layer.
  - `Platform_Init()` calls `SDL_Init` (SDL 1.2's `SDL_SetVideoMode`
    initialised video implicitly). On desktop it also changes to the
    executable's directory, so the relative path `dat/...` works.
  - `Platform_InitVideo()` creates a window, a renderer and a 640x480 streaming
    ARGB texture. The game still draws into an 8-bit, 640x480 `SDL_Surface`
    exactly as before. `SDL_RenderSetLogicalSize(640, 480)` scales and
    letterboxes it with nearest-neighbour filtering. On desktop the window
    opens at the largest integer scale that fits and can be resized.
    `fullscreen` on the command line uses desktop fullscreen.
  - **Palette emulation.** SDL 1.2 had separate *logical* palettes (used when
    blitting into a surface) and *physical* palettes (used only for display).
    Meritous relies on this: its graphics are greyscale indices, and all
    colours and fades come from changing the physical palette. SDL2 has only
    one palette per surface, so:
    - `Platform_SetLogicalPalette()` sets the surface's SDL2 palette.
    - `Platform_SetPhysicalPalette()` updates a 256-entry ARGB lookup table.
    - `Platform_Present()` converts the 8-bit frame through that table, uploads
      it to the texture and presents it.
  - `Platform_PollEvent()` replaces `SDL_PollEvent` in every game event loop.
    It drops SDL2 key auto-repeat (SDL 1.2 had repeat off by default, and the
    game expects one key-down per press) and drops events the old code doesn't
    know about.
  - `Platform_OpenData()`, `RW_getc()`, `RW_gets()` and
    `Platform_DataExists()` read data through `SDL_RWops`, so data can come
    from APK assets on Android.
  - `Platform_SavePath()` puts the save file in `SDL_GetPrefPath("asceai",
    "meritous")`:
    - Windows: `%APPDATA%\asceai\meritous\SaveFile.sav`
    - Android: the app's internal storage
    - Linux: `~/.local/share/asceai/meritous/` (previously
      `~/.meritous.sav`)
  - **Autotest (desktop only).** Setting `MERITOUS_AUTOTEST` scripts key
    presses and frame captures by frame number. The window stays hidden and
    audio goes to the dummy driver, so a test never shows up on screen or takes
    keyboard focus. Example:
    `MERITOUS_AUTOTEST="10:Return;70:Return;200:shot=game;220:Tab;240:shot=map;300:quit"`.
    It writes `game.bmp`, `map.bmp` and `autotest.log` next to the executable.
- `CMakeLists.txt`: one build for desktop and Android. It downloads and builds
  these as static libraries, pinned by SHA-256:
  - SDL2 2.32.10
  - SDL2_image 2.8.12 (PNG only, via stb_image)
  - SDL2_mixer 2.8.2 (WAV, plus header-only OGG/MP3/FLAC decoders)
  - zlib 1.3.2 (desktop only; Android uses the NDK's zlib)

### Changes to the original sources
- `SDL_SetVideoMode`, `SDL_WM_SetCaption` and `SDL_WM_SetIcon` are replaced
  with `Platform_InitVideo()`. The 1-bit icon mask (`d/icon_bitmask.dat`) is no
  longer used.
- `SDL_UpdateRect` is replaced with `Platform_Present()` (in `VideoUpdate()`)
  or `VideoUpdate()` (in `help.c`).
- `SDL_SetPalette(..., SDL_LOGPAL/SDL_PHYSPAL, ...)` is replaced with the
  `Platform_Set*Palette` functions.
- `SDL_SetColorKey(s, SDL_SRCCOLORKEY | SDL_RLEACCEL, k)` becomes
  `SDL_SetColorKey(s, SDL_TRUE, k)`. RLE acceleration is dropped, so direct
  pixel writes to colour-keyed surfaces are always visible.
- The `fopen` reads of `font.dat`, the `.loc` room templates, the help text and
  the music-exists check now go through `SDL_RWops`. Save games still use
  zlib's `gzopen` on the real filesystem.
- gettext is used only when `ENABLE_NLS` is defined. The Linux `Makefile`
  defines it; the Windows and Android builds are English-only.
  `setlocale`/`bindtextdomain` moved into `i18n_init()`.
- `strcasecmp` is replaced with `SDL_strcasecmp`, and `#undef min` was added
  before the game's own `min()`, which clashes with an MSVC macro.
- The `Makefile` now builds against SDL2 (`sdl2-config`, `-lSDL2_image`,
  `-lSDL2_mixer`).

### Building on Windows
Requires Visual Studio 2022 with C++ tools. Its bundled CMake is enough:

```
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64
cmake --build build/windows --config Release --target meritous
build\windows\Release\meritous.exe
```

### Verified
Using the autotest mode, the Windows build shows the ASCEAI logo, the title
screen, level generation, gameplay (walking, charging and releasing the psi
circuit), the map (Tab), the quit prompt (Esc), the help file (H), and the
return to the title screen. Colours and fades come through the
physical-palette emulation correctly.

## Stage 3: Android build

### Layout
- `android/`: the Gradle project, based on SDL2 2.32.10's `android-project`
  template.
  - AGP 8.7.3, Gradle 8.9 wrapper, compileSdk 35, targetSdk 34, minSdk 29.
  - NDK 27.0.12077973, CMake 3.31.0, `arm64-v8a` only.
  - `org.libsdl.app.*`: SDL's Java glue, copied unchanged from SDL2 2.32.10
    (zlib licence). It must stay in step with the SDL2 version in
    `CMakeLists.txt`.
  - `org.meritousport.meritous.MeritousActivity` extends `SDLActivity` and
    loads only `libmain.so`, because SDL2, SDL2_image and SDL2_mixer are linked
    into it statically.
  - Application ID: `org.meritousport.meritous`. It deliberately isn't the old
    `net.asceai.meritous` ID, so it won't collide with the dead 2013 port.
  - The manifest uses `sensorLandscape` orientation, a fullscreen theme and
    `shortEdges` display-cutout mode.
- The root `CMakeLists.txt` builds `libmain.so` when `ANDROID` is set. It links
  with the C++ driver because SDL's Android hidapi code is C++.
- `dat/`, `COPYING`, `README` and `PORTING.md` are copied into the APK's assets
  by the `copyGameAssets` Gradle task, so the licence and credits ship with the
  app. The game reads them as `dat/...` through `SDL_RWFromFile`. That checks
  the app's internal storage first and then the APK assets, so files dropped
  into internal storage (for example `dat/m/track0.ogg`) take priority.

### Android-specific code
- `SDL_HINT_ANDROID_TRAP_BACK_BUTTON` is set, and the Back key is delivered to
  the game as Escape (it closes the map, or opens the quit prompt).
- `SDL_HINT_ORIENTATIONS` is `LandscapeLeft LandscapeRight`.
- Saves go to `SDL_GetPrefPath`, which is the app's internal files directory.
- **16 KB pages:** Android 15 and later (and the test phone, on Android 17)
  require native libraries aligned for 16 KB pages. NDK 27 doesn't align them
  by default, so `-DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON` is passed to CMake.
  `libmain.so` LOAD segments are now 0x4000-aligned, and `zipalign -c -P 16`
  passes.

### Tooling
- `tools/setup-android-sdk.ps1` installs the SDK command-line tools (checking
  their SHA-1), NDK 27.0.12077973 and CMake 3.31.0. Command-line tools 24
  replaced `sdkmanager` with the `android` CLI, and the script uses
  `android --no-metrics sdk install ndk/27.0.12077973 cmake/3.31.0`.
- `tools/build-android.ps1` creates the Gradle wrapper if it's missing, then
  runs `assembleDebug` and logs to `android/build-log.txt`. The APK ends up at
  `android/app/build/outputs/apk/debug/app-debug.apk`.

### Smoke test on device (Android 17, 1080x2392)
- Installs and launches; SDL creates a 2392x1080 landscape window.
- The 640x480 image is scaled 2.25x to 1440x1080, with black bars at the
  sides.
- The title screen renders. Enter (sent over adb) starts a game, and the level
  generates and draws correctly. Back opens the quit prompt. No crashes in
  logcat.

## Stage 4: touch controls and gamepad

New file `src/input.c` / `input.h`. It turns touch and gamepad input into the
key events the game already understands, so the game logic is unchanged.

| Control | Where | Sends |
|---|---|---|
| Joystick (floating, 8-way) | left side: the left letterbox bar plus the left third of the picture | arrow keys, held |
| PSI (large) | bottom of the right bar | Space, held while touched (charge, release to fire) |
| USE | above PSI | Return, held while touched |
| MAP, ?, II | top of the right bar | Tab, H, P |
| MENU | top of the left bar | Escape (quit prompt; closes map/help) |
| Tap on the picture | anywhere not on a control | Return (advance text, confirm) |

* Controls are drawn semi-transparently in output pixels, in the letterbox
  bars when they are wide enough, otherwise at the screen edges over the
  picture. The touch overlay hides when a physical keyboard or a gamepad is
  used, and shows again on the next touch.
* The title menu can be tapped: a tap on a menu line selects that line and
  starts it; a tap anywhere else on the title screen is ignored.
* Gamepad (SDL_GameController): D-pad or left stick = move, A = PSI,
  B = USE, X = map, Y = help, Start = pause, Back/Select = menu.
* When the app goes to the background, all held keys are released and the
  game is paused.
* Letterboxing is now done by hand (`SDL_RenderCopy` into a computed
  rectangle) instead of `SDL_RenderSetLogicalSize`. With a logical size set,
  SDL rewrites touch coordinates relative to the picture and clamps touches
  in the side bars to the picture edge, where the controls are.
* Android prompts in `levelblit.c` now name the on-screen buttons ("Press USE
  to …", "Tap the screen to confirm."), and the controls section of
  `dat/d/helpfile-android.txt` has been rewritten for them.

### Testing touch on the desktop

The autotest (`MERITOUS_AUTOTEST`) also accepts `fd=id,x,y`, `fm=id,x,y` and
`fu=id,x,y` (finger down, move and up at normalised window coordinates).
`shot=` now captures the full output, overlay included. `MERITOUS_WINDOW=WxH`
sets the window size, for example `2392x1080` for the phone's aspect ratio.

### Verified

* Desktop at 2392x1080 (hidden, scripted fingers): tapping a title line
  starts the game; the joystick moves the player; PSI charges while held and
  fires on release; MENU opens the quit prompt; a tap confirms it.
* Phone (adb `input tap` / `swipe`): overlay drawn in the bars; tapping New
  Game starts it; PSI charge/fire works; MENU shows "Tap the screen to
  confirm."; no errors in logcat.
* Not tested yet: a physical gamepad, multitouch on a real hand (moving while
  holding PSI).

## Stage 5: on-device testing and fixes

Tested on the test phone (Android 17) over adb:

* Home and back again: no crash; the game comes back paused (II to resume).
* II, MAP, ? and MENU work; the joystick scrolls the help file and MENU
  closes it.
* Saving: on the save tile the prompt reads "Press USE to record your
  progress"; USE writes `files/SaveFile.sav` (about 580 KB) in the app's
  private storage. After a force-stop, the title shows Continue, and tapping
  it loads the same dungeon.
* Two fingers at once (desktop autotest, as adb can only send one): moving
  while holding PSI works, the shot fires on release, and movement carries on.

Fixes:

* **Native code is optimised in debug APKs.** Gradle's debug variant compiled
  everything at `-O0`; `CMakeLists.txt` now swaps that for `-O2` on Android.
  During gameplay the game thread went from about 40% to about 23% of one
  core (simpleperf showed most of the time in the frame conversion loop).
* **SDL's HID receiver on Android 14+.** `HIDDeviceManager.java` (copied from
  SDL 2.32.10) registered its USB/Bluetooth broadcast receivers without an
  export flag, which Android 14+ rejects, so SDL's HIDAPI gamepad support
  failed to start (`hid_init threw an exception`). It now passes
  `Context.RECEIVER_EXPORTED` on API 33+, as SDL 3 does. This is the only
  change to SDL's Java sources.

Known and harmless: a key from a hardware keyboard (or `adb shell input
keyevent`) hides the touch overlay until the next touch. That is by design.

## Releases

* `tools/make-release-key.ps1` creates the signing key once, outside the
  repository (`%USERPROFILE%\.meritous-release\meritous-release.jks`). Keep
  a backup of it and its password: updates only install over an existing
  copy if they are signed with the same key.
* `tools/build-release.ps1` asks for the password and builds
  `dist/meritous-<version>.apk` (signed, verified with apksigner).
  `dist/`, `*.jks` and `*.keystore` are git-ignored.
* Native code is built with `-ffile-prefix-map`, so the build machine's
  folder names don't end up in `libmain.so`.

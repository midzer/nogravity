# No Gravity: SDL2, web build without ASYNCIFY, touch controls, performance, browser saves

## Context

No Gravity on `master` is an SDL 1.2 / OpenGL 1.x game. The `emscripten` branch runs in a browser, but needs `-sASYNCIFY` with a hand-kept function list, a prebuilt gl4es `libGL.a`, and a hand-typed link command. Nothing is saved there, and phones have no controls. Goal: a branch `web`, based on `master`, that

- uses SDL2 on native and web,
- builds for the web with one script, a real Emscripten main loop, and WebGL1 through a small in-tree GLES2 renderer,
- is playable on phones and keeps settings, pilots and high scores in `localStorage`,
- is at least as fast as today, with a measured comparison against the current `dist/`.

**Your decisions:** C++20 coroutines for the blocking loops; D-pad plus drag steering; 4:3 picture.

**Reused from the `emscripten` branch:** SDL2 scancode table, window/context creation, display mode list, `SetState(uintptr_t)`, `\x..` character escapes, `std::min`, no audio thread on web.
**Not reused:** ASYNCIFY, gl4es, `funcs*.txt`, and four mistakes found while reading it:
- the mouse wheel and mouse warp are commented out;
- `!RLX.Video.Config&RLXVIDEO_Windowed` has wrong precedence;
- a failed GL context destroys the wrong pointer;
- `alSpeedOfSound(0)` is an invalid value.

## Step 0: branch

Create `web` from `master` and commit this plan as `docs/web-plan.md`. One commit per step. Nothing is pushed unless you ask. Your untracked `dist/` and `NOGRAVITY.RMX` are never written to; new output goes to `build-web/`. A `.gitignore` covers build folders, `dist/` and the RMX file.

## Step 1: SDL2 and build system

- New `CMakeLists.txt` for native Linux and web, with `Release` as default. Source list from `src/Linux/Makefile.am`; switch `configure.in` to SDL2 as well, or remove the autotools files if CMake fully replaces them (I'd remove them).
- Port `rlx32/src/linux/{syskeyb,sysmouse,sysjoy,systime,gx_sdl,snd_sdlmixer,_stublinux}` and `renderers/opengl/linux/sdl_gl.cpp`.
- One central SDL event pump, now also handling window close (`STUB_TaskControl()` returns it; today it always returns false), wheel, focus and resize.
- Add the `Windowed` setting. Mouse coordinates are scaled from the real window size.
- `web/build.sh`, modelled on `../astromenace/web/build.sh`: sources `~/git/vendor/emsdk` (6.0.12), ports SDL2, libpng, zlib, ogg, vorbis, plus `-lopenal`; `-O3 -flto`, closure, `-sENVIRONMENT=web`.

**Existing bugs to fix here, because they affect the goals:**
- `SaveKey()` in `src/lt_info.c` returns a pointer to a local array, so saved key bindings can be garbage.
- `snd_openal.c` music ring buffer runs one entry past its end (`> g_nbufsperstream`).
- `UploadTexture()` copies 4 bytes per pixel from a 3-byte buffer for dynamic textures.

## Step 2: main loop with coroutines

- New `src/task.h`: a small `Task<T>` type and `NextFrame()`. Native resumes it in a `while` loop; web resumes it from `emscripten_set_main_loop` (requestAnimationFrame).
- Files that become C++: `lithium`, `lt_menu`, `lt_video`, `lt_game`, `lt_start`, `lt_sound`, `lt_input`, and `rlx32/src/gui_os`. Mostly `malloc` casts and string constants.
- **Pattern:** each blocking loop gets `co_await NextFrame()` at its end, its function returns `Task<T>`, and callers `co_await` it. Menu render callbacks stay ordinary functions, because the wait sits in `RW_Interface_Scan()` after the callback. Representative places: `STUB_MainCode()`, `NG_GamePlay()`, `RW_Interface_Scan()`, `NG_DisplayDropMenu()`, `NG_FadeInBackground()`, `NG_DrawLoadingBar()`.
- **Frame pacing:** `timer_Update()` in `systime.c` sleeps until 1/70 s has passed. On web, skip animation frames that come too early instead (120 Hz gives 60, 144 Hz gives 72), so fades and credits do not run at double speed. Use the high-resolution clock.
- `NG_AudioStopMusic()` fades with sleeps; on web it stops at once.
- "Quit" on web saves and shows an end screen.
- The old BeOS, Amiga, Mac and VC7.1 projects will no longer build. Their files stay untouched.

## Step 3: GLES2 / WebGL1 renderer

All GL calls sit in three files and use only about 35 functions, so a full shim library is unnecessary.

- New `rlx32/src/renderers/opengl/gl_batch.{h,cpp}`: collects vertices (position, colour, 4-component UV) and draws them from one streaming buffer. It flushes only when texture, blend mode or depth state changes. Quads become triangles.
- `gl_gx.cpp` and `gl_v3x.cpp` call it instead of `glBegin`/`glEnd`. Two tiny shaders: textured and untextured. Perspective correction uses the 4-component UV (`texture2DProj`), matching today's `glTexCoord4f`.
- **Same renderer on native and web:** the shaders and calls fit both OpenGL 2.1 and GLES2. One code path, and native gets the speed-up too.
- Textures: swizzle BGRA to RGBA on upload. Sprites with odd sizes use clamp and no mipmaps, which WebGL1 allows, so they are no longer stretched to powers of two. `GL_GENERATE_MIPMAP` becomes `glGenerateMipmap`.
- Flat shading: write the first colour to every vertex. `glPushAttrib`, `glPolygonMode`, `glDrawPixels` and paletted textures go; the wireframe option becomes line drawing or is dropped.
- Video options without effect on web (resolution, windowed, V-sync, texture rectangle, compression) are hidden there.

## Step 4: page

`web/index.html` in the style of Breeze 2K: "Click here to load" (also unlocks sound), progress, error texts, WebGL-lost and crash messages.

- 4:3 picture scaled to fit, drawn at the real canvas size (device pixel ratio capped at 2), so it is sharper than the fixed-size `dist/`.
- Data: `NOGRAVITY.RMX` is served gzipped (38 → 34 MB), checked by content hash and kept in the browser cache, reusing `download()`/`gunzip()` from `../astromenace/web/page.js`.
- Hidden tab: pause the mission through the game's own pause menu and suspend audio.
- Footer with controls, GPL notice and source link.

## Step 5: touch controls

`web/touch.js` from Breeze 2K (per-finger tracking, sliding, hides when a real keyboard is used), plus the drag code from AstroMenace.

| Where | Keys |
|---|---|
| Mission, left | D-pad with diagonals |
| Mission, right | large FIRE; smaller THRUST (hold), TURBO, LOCK, WEAPON |
| Top right | pause (Escape); a small key for next NAV point |
| Menus | D-pad, OK, Back; tapping a menu item also works |

- The page calls one exported function with a button mask. C++ maps it to the player's *configured* keys (`LK_FIRE`, `LK_THROTTLE`, …), so remapping keeps working.
- `NG_ReadInput()` reads arrow keys only in keyboard mode and steers by cursor position in mouse mode. Add a touch branch: D-pad uses the keyboard formula, drag uses the relative "Alt. mouse" formula, and the cursor offset is ignored.
- `Module.setMenu(bool)` switches the layout when a mission starts, ends, or opens its pause menu.
- Pilot name on touch devices: an HTML text field feeding `RW_InputText()`, with its 14-character limit. "Game over: yes/no" gets OK/Back mapped to its keys.
- Landscape: beside and over the picture's edges. Portrait: below it.

## Step 6: saving to localStorage

The game writes three small files: `nogravity.ini`, `.pts` (pilots, progress) and `.hsc` (high scores).

- New `src/web/web_storage.cpp`: before `STUB_Default()`, copy `nogravity.*` keys (base64) into the in-memory file system; copy back after `NG_SaveGameInfo()`, `NG_RosterSave()` and `NG_HighScoresSave()`.
- File formats stay the same; the existing size check rejects incompatible data.
- High scores are written only on exit today, which a browser tab never reaches. Also save them after `NG_HighScoresUpdate()`, and the settings on leaving the options menu.
- Blocked or full storage: warn once and carry on.

## Step 7: performance

Add `--bench` (fixed demo recording, fixed seed and time step, about 20 s; prints average and 95th-percentile frame time). Measure each change, keep only what helps.

| Candidate | Applies to |
|---|---|
| Batching instead of `glBegin`/`glEnd` per polygon (step 3) | both, likely the largest gain |
| `glFinish()` before every swap: remove | both |
| Release build by default, optional LTO | native |
| `glPushAttrib(GL_ALL_ATTRIB_BITS)` per draw list: gone with step 3 | both |
| No ASYNCIFY, no gl4es: smaller wasm (now 1.45 MB), less overhead | web |
| Music: 256 small buffers, created and deleted constantly; reuse a few larger ones | both |
| `timer_Update()` busy-waits on `sched_yield()`; sleep instead | native, CPU load |
| Transform/lighting loops in `v3x_1.c`, WebAssembly SIMD | only if profiling shows a cost |

## Verification

`web/test.mjs`, adapted from `../astromenace/web/test.mjs`, drives `thorium-browser` with no extra packages. Independent scenarios run in parallel, each with its own profile and port, each about a minute, but only as many at once as the machine handles. Benchmarks run alone so results stay reliable.

1. **Native:** Release and address-sanitizer builds; intro, all menus, mission, pause, options, quit, saved config. Before step 3, take reference screenshots with the old GL renderer and compare.
2. **Web:** load → menu → pilot → briefing → mission → pause → retry → abort; fails on console errors, WebGL errors or aborts. WebGL1 is confirmed from the context type.
3. **Phone emulation**, both orientations: D-pad, diagonals, fire while steering, drag, pause, pilot name.
4. **Saves:** new pilot, changed key and high score survive a reload; the same with storage blocked.
5. **No ASYNCIFY:** check link flags, and that no single loading step blocks for long.
6. **Comparison with current `dist/`**, written to `docs/web-performance.md`:

| Compared | How |
|---|---|
| Download, wasm and JS size | file sizes |
| Time to menu | test script, cold and warm cache |
| Frame time and CPU load in the same menu and mission scenes | browser tracing, since `dist/` has no `--bench` |
| Picture | side-by-side screenshots |
| Features | saves, touch, quit, tab switching |

7. **By hand (you):** a short flight on a real phone. Emulation cannot judge feel, sound or heat.

## Risks

- **Coroutine conversion:** a missed `co_await` silently skips a screen. `Task` is marked `[[nodiscard]]` and such warnings are errors.
- **Phone memory:** 38 MB of data plus an equally large inflated copy while loading; the copy is freed before the game starts.
- **Drag feel:** sensitivity needs your feedback after the phone test.
- **Licence:** Breeze's `touch.js` says it derives from a GPL-3.0-only file, while this game is GPL-2.0-or-later. That is compatible, but the web version as a whole is then GPL-3.0. If you own that code, you can relicense it.

## Not included

Widescreen, network play, lossy music or texture conversion, and deployment to midzer.de.

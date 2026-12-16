# DEVLOG - Clone 3D PS Vita Port

## Stage 1 (completed): Class mapping from decompiled J2ME Java sources

Class mappings documented in PROGRESS.md:
- a -> DiscoveryHandler (Bluetooth/network device detection callbacks)
- b -> DrawUtils (graphics helpers / draw helper for rendering levels on screen)
- c -> MarkerEmpty (placeholder class, 334 bytes)
- d -> SaveManager (RecordStore operations, persistent game state)
- e -> MarkerEmpty (minimal constructor only)
- f -> GameFrame (main game frame / renderer that creates levels, runs the game loop, and paints the screen)
- g -> EntityLogic (computes positions/distances between entities)
- h -> MarkerEmpty (minimal constructor only)
- i -> LevelLoader (loads and renders level information using cArray lookup)
- j -> GridCalculator (computes entity/position relationships on map grid)
- k -> GameTask (background task / game loop utility class that runs game updates)
- l -> DistanceCalculator (calculates entity distances and positioning on the game map grid)
- m -> TileComponent (tile renderer that draws individual tiles/sprites on screen during rendering)
- n -> TileRenderer (paints tiles and text on the level screen using clip coordinates)
- o -> ResourceManager (loads images, textures and binary data from resources for the game)
- p -> PlayerUnit (unit/player entity type with position/speed fields: byte d, short t)
- q -> UnitManager (validates unit positions/distances for player units)
- r -> GameState (main game world / state class that handles rendering, input callbacks, and manages the game loop)
- s -> MarkerEmpty (minimal constructor only)
- t -> DiscoveryManager (network discovery manager, similar to a)
- u -> LevelRenderer (formats and displays level information on screen)
- v -> ScreenRenderer (draws the game screen including tiles and UI elements)
- w -> MarkerEmpty (minimal constructor only)
- x -> AudioPlayer (loads and plays sound effects and music from resources)
- y -> PlayerUnitUtils (utility functions for player/unit operations)

## Stage 2: Initial VitaSDK C++ project skeleton creation

Created CMakeLists.txt, src_vita/, main loop via vita2d texture upload to 960x544 screen with scaled framebuffer (software ARGB8888), and SceCtrl input polling in input_vita.cpp.

### [Audit / Stage 2 Review] - Project State and Gap Analysis
- **Action**: Audited workspace structure, decompiled Java sources (`NET_Lizard.java`, `c.java`, `e.java`, `s.java`, `summary.txt`), `PROGRESS.md`, `CMakeLists.txt`, `src_vita/` files, unpacked JAR resources, reference ports, and VitaSDK toolchain availability. Identified missing `src/`, `third_party/`, `input_vita.cpp`, `platform_vita.cpp`, missing headers (`display.h`, `input.h`), compile issues in `src_vita/main.cpp` and `src_vita/ch.h`, leftover `CloneHome` strings in `src_vita/display_vita.cpp`, missing `cmake` in `PATH`, and inaccurate `MarkerEmpty` labels for data struct classes (`c`, `e`, `s`, etc.) in `PROGRESS.md`.
- **Files**: `DEVLOG.md`
- **Build Status**: Not compiled yet (missing source files and headers prevent building)
- **Next Step**: Fix `PROGRESS.md` class role mappings (`c`, `e`, `h`, `s`, `w`), inspect `refs/Ratchet-ClankCloneVITA-main` platform layer, restore/implement `src_vita/` headers & `input_vita.cpp` / `platform_vita.cpp`, and set up `build.ps1` with `C:\vitasdk\bin`.

### [Stage 2] - Vita Platform Layer, Portable Core Skeleton, and VPK Build
- **Action**: Corrected `PROGRESS.md` mappings for data classes `c`, `e`, `h`, `s`, `w` (`SceneObjectData`, `TransformVertexData`, `MeshSegmentData`, `SectorRoomData`, `WallSpriteData`). Created portable C++17 core skeleton in `src/` (`gfx.h/.cpp` ARGB8888 framebuffer & Graphics primitives, `assets.h/.cpp` big-endian `BinaryReader` & file I/O, `engine.h/.cpp` `Game` bootstrap & diagnostic renderer). Implemented complete native VitaSDK platform layer in `src_vita/` without external `vita2d`/`SDL2` dependencies (`display.h`, `display_vita.cpp` double-buffered `SceDisplay` CDRAM presenter with aspect scaling, `input.h`, `input_vita.cpp` `SceCtrl` analog+button polling & `SELECT+L+R` exit, `platform_vita.h/.cpp` `ux0:data/Clone3D/` storage/logging & `SceAudio` port init, `ch.h`, `main.cpp`). Updated `CMakeLists.txt` (`CLON00001`) and created `build.ps1`; compiled, linked, and packed `build/clone3d.vpk` (392,153 bytes) with zero warnings/errors.
- **Files**: `PROGRESS.md`, `CMakeLists.txt`, `build.ps1`, `src/gfx.h`, `src/gfx.cpp`, `src/assets.h`, `src/assets.cpp`, `src/engine.h`, `src/engine.cpp`, `src_vita/ch.h`, `src_vita/platform_vita.h`, `src_vita/platform_vita.cpp`, `src_vita/display.h`, `src_vita/display_vita.cpp`, `src_vita/input.h`, `src_vita/input_vita.cpp`, `src_vita/main.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 392,153 bytes, 0 errors/warnings)
- **Next Step**: Begin Stage 3 — inspect `o.java` (`ResourceManager`) and `d.java` (`SaveManager`) to add PNG decoding (e.g. `stb_image` from `refs/`) and real asset/save loading on `ux0:data/Clone3D/`, plus WAV playback via `SceAudio`.

### [Stage 3] - ResourceManager (o.java), AudioPlayer (x.java), PNG/WAV Decoders, and Asset VPK Packing
- **Action**: Inspected `o.java`, `x.java`, `d.java`, and unpacked resource headers (`resources/unpacked/*.png`, `*.wav`). Confirmed `d.java` is Net Lizard's SMS/HTTP Trial/DRM gate (not game saves), while `o.java` handles both XOR-obfuscated PNG/text loading and `RecordStore` save persistence; confirmed `1.wav`–`5.wav` are 8000 Hz 8-bit unsigned mono PCM WAVs and `lvl1.png`/`w1.png`/`o1.png` are binary level/BIP-texture/mesh files. Added `third_party/stb/` (`stb_image.h`, `stb_image_impl.cpp`) and PNG decoding in `src/assets.cpp`. Implemented `c3d::ResourceManager` (`src/resource_manager.h/.cpp`) with path normalization, XOR-100 / byte-XOR PNG decryption, Win-1251/UTF-16LE text decoding, and `ux0:data/Clone3D/saves/` persistence. Implemented `c3d::AudioPlayer` (`src/audio.h/.cpp`) with linear WAV->48kHz stereo resampler and wired a real `SceKernelThread` + `SceAudio` voice mixer in `src_vita/platform_vita.cpp`. Updated `src/engine.cpp` to verify `lz.png`, `fnt.png`, save record, and `1.wav`–`5.wav` playback, and updated `build.ps1` to pack all 191 non-`.class` resources into `app0:data/` inside `build/clone3d.vpk`.
- **Files**: `third_party/stb/stb_image.h`, `third_party/stb/stb_image_impl.cpp`, `third_party/stb/PROVENANCE.md`, `src/assets.h`, `src/assets.cpp`, `src/resource_manager.h`, `src/resource_manager.cpp`, `src/audio.h`, `src/audio.cpp`, `src/engine.h`, `src/engine.cpp`, `src_vita/platform_vita.h`, `src_vita/platform_vita.cpp`, `src_vita/main.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,330,178 bytes, 0 errors/warnings)
- **Next Step**: Begin Stage 4 — inspect and port the 3D data structures (`c`, `e`, `h`, `p`, `s`, `w`), bitmap font renderer (`n.java`), and 3D math/engine modules (`j`, `g`, `l`, `q`, `y`, `f`, `r`).

### [Stage 4 / Step 1] - Scene Structs (c, e, h, j, p, s, w) and BitmapFont (n.java)
- **Action**: Inspected `j.java` (250 lines) and `n.java` (177 lines). Identified `j.java` as a 3D frustum/portal polygon clipper (`PortalQuad` + fixed-point `>> 22` / `>> 24` / `>> 18` plane clipping) and `n.java` as the `cf.png` + `fnt.png` bitmap font renderer (Latin + Cyrillic + Latin-1 diacritics). Created `src/scene_types.h` porting all fields/defaults of `c`, `e`, `h`, `j`, `p`, `s`, `w`. Implemented `c3d::BitmapFont` in `src/bitmap_font.h/.cpp` and wired it into `src/engine.h/.cpp` to render bitmap text on the diagnostic screen. Updated `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,333,756 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/scene_types.h`, `src/bitmap_font.h`, `src/bitmap_font.cpp`, `src/engine.h`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,333,756 bytes, 0 errors/warnings)
- **Next Step**: Inspect and port `g.java` (trig/math tables & entity/unit logic) and `j.java` clipping functions (`PortalClipper`).

### [Stage 4 / Step 2] - WorldState, PortalClipper (j.java), and CollisionPhysics (g.java)
- **Action**: Inspected `g.java` (1208 lines) and static state declarations in `f.java` / `u.java`. Identified `g.java` as the fixed-point 16.16 trig LUT (`cos360`/`sin360`), 3D vertex/mesh/unit transforms, face depth quicksort, swept AABB & sector-plane sliding collision, portal/sector raycasting, and projectile/particle spawner. Created `src/world_state.h/.cpp` (`WorldState`, 18-bit/16-bit reciprocal LUTs, scratch buffers, scene containers). Ported `j.java` frustum/portal clipping into `src/portal_clipper.h/.cpp` (`PortalClipper` with unified side-plane clipper and 5-plane ping-pong clipper). Ported `g.java` into `src/collision_physics.h/.cpp` (`CollisionPhysics`, preserving exact `>> 16`, `>> 18`, `>> 22`, `>> 24` shifts and unifying 6-face AABB slab tests). Initialized `gWorld.initTables()` in `src/engine.cpp`, updated `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,349,214 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/world_state.cpp`, `src/portal_clipper.h`, `src/portal_clipper.cpp`, `src/collision_physics.h`, `src/collision_physics.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,349,214 bytes, 0 errors/warnings)
- **Next Step**: Inspect and port `l.java` (3D geometry/visibility/lighting), `q.java` (`UnitManager`), and `y.java` (`PlayerUnitUtils`).

### [Stage 4 / Step 3] - UnitAnimation (y.java) and SoftwareRasterizer (l.java)
- **Action**: Inspected `y.java` (154 lines), `q.java` (lines 1–240), and `l.java` (735 lines). Identified `y.java` as the keyframe animation controller (`UnitAnimation`) for all 5 unit types, `q.java` as the unit AI & door/LOS controller, and `l.java` as the software 3D textured triangle/particle/sprite rasterizer (`SoftwareRasterizer`, including the two CFR-unstructured affine span methods which turned out to be standard flat-top/flat-bottom split triangle loops). Ported `y.java` into `src/unit_animation.h/.cpp`. Extended `WorldState` (`src/world_state.h`) with framebuffer/texture/palette fields and ported `l.java` into `src/rasterizer.h/.cpp`, unifying the 128x128 alpha-keyed & 256x256 opaque affine rasterizers and the 4 perspective-correct half-triangle helpers while preserving all exact fixed-point shifts (`>> 16`, `>> 18`, `>> 12`, `>> 4`). Updated `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,355,658 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/unit_animation.h`, `src/unit_animation.cpp`, `src/world_state.h`, `src/rasterizer.h`, `src/rasterizer.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,355,658 bytes, 0 errors/warnings)
- **Next Step**: Inspect the remainder of `q.java` (lines 241–707) and port `UnitAI` (`q.java`), then inspect `f.java` / `i.java` level loading and 3D scene rendering.

### [Stage 4 / Step 4] - UnitAI, Line-of-Sight, and Door/Turret Controller (q.java)
- **Action**: Inspected lines 241–707 of `q.java`. Extended `WorldState` (`src/world_state.h`) with door/turret arrays, sector visibility flags, weapon cooldowns, and engine fire callbacks. Ported `q.java` into `src/unit_ai.h/.cpp` (`UnitAI`: `updateUnit`, `updateDoorsAndTurrets`, `steerTowards`, `acquireTarget`, `tryBoardVehicle`, unified portal `hasLineOfSight`, `stepCombatAI`, `pickPatrolTarget`, `findRetreatSector`, and `aimYaw`/`aimPitch` with 360-step infinite-loop guards). Updated `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,360,468 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/unit_ai.h`, `src/unit_ai.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,360,468 bytes, 0 errors/warnings)
- **Next Step**: Inspect `i.java` (level loader) and `b.java` / `m.java` / `u.java` / `v.java` to determine exact division between the 3D scene renderer (`f.java`) and level/HUD/menu classes (`r.java`, `i.java`, `b.java`, `v.java`).

### [Stage 4 / Step 5] - Clarified UI/Script Roles and Ported m.java + 3D Level/BIP Loader (f.java)
- **Action**: Inspected `m.java`, `b.java`, `i.java`, `u.java`, `v.java`, and indexed `f.java`. Reclassified `b` (`InvadersMinigame`), `i` (`LeaderboardUI`), `m` (`TranslucentOverlay`), `u` (`CutsceneEngine`), `v` (`MenuUI`), and `f` (`Scene3DEngine` — loader + 3D portal renderer). Ported `m.a` into `Surface::fillRectTranslucent` (`src/gfx.h/.cpp`). Inspected `f.java` lines 980–1126, 2470–3579 and `w/w1.png`/`fp1.png` headers; extended `WorldState` (`src/world_state.h`) and implemented `c3d::LevelLoader` (`src/level_loader.h/.cpp`) for BIP paletted textures (`w/w*`, `fp*`, `u0`+`cu`), level geometry/portals/doors/units (`lvl*`), 3D objects (`o/o*`+`oi`), and animated unit models (`un*`). Wired `LevelLoader::loadLevel(1)` into `src/engine.cpp`, fixed `-Wsequence-point` warnings in `decodeBipPixels` / `decodeBipPalette`, rebuilt `build/clone3d.vpk` (1,387,077 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/gfx.h`, `src/gfx.cpp`, `src/world_state.h`, `src/level_loader.h`, `src/level_loader.cpp`, `src/engine.h`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,387,077 bytes, 0 errors/warnings)
- **Next Step**: Inspect and port the 3D portal traversal & scene renderer methods in `f.java` (`a(int[], int)`, `a(int[], int, int, int)`, `R()`, `S()`, `T()`, `U()`, `V()`, `W()`, `X()`, `Y()`, `Z()`) so `lvl1` renders live in 3D on screen.

### [Stage 4 / Step 6] - SceneRenderer3D (Portal Traversal, 3D Geometry/Entities, RLE Weapons)
- **Action**: Inspected `f.java` lines 755–835, 1214–1635, 1644–1824, 2035–2075, 3785–3810, 4030–4115, 4355–4475, and 4675–4755. Caught and fixed BIP header dimension parsing (`f.a(byte[], byte)` -> `readBipHeaderField`) in `src/level_loader.cpp` for `fp1`–`fp11` weapon sprites. Extended `WorldState` (`src/world_state.h`) with dynamic lighting, weapon bob/recoil, and portal queue state. Implemented `c3d::SceneRenderer3D` (`src/scene_renderer.h/.cpp`): recursive portal frustum traversal (`traversePortals`, `testPortal`), back-to-front sector rendering (`renderSector`, `renderSectorGeometry`, `renderSectorEntities`, `gatherAndSortEntities`, `frustumCullMesh`, `attachWeaponToUnit`), and RLE first-person weapon blitter (`drawFirstPersonWeapon`, `drawRleBipSprite`). Wired live 3D `lvl1` rendering, movement/turning, door/turret updates, and unit animations into `src/engine.cpp`. Updated `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,397,113 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/level_loader.cpp`, `src/scene_renderer.h`, `src/scene_renderer.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,397,113 bytes, 0 errors/warnings)
- **Next Step**: Port gameplay combat/shooting/projectiles/pickups from `f.java` (`a(int[], e[])`, `d(int[])`, `e(int[])`, `f(p)`, `R()`, `Y()`, `Z()`) and inspect `r.java` (`GameState`) + `v.java` (`MenuUI`) to wire full game loop, HUD, and menus.


### [Stage 4 / Step 7] - CombatWorld (Projectiles, Weapons, Pickups, Damage, Level 9 Anomaly)
- **Action**: Finished porting combat, projectile/gib simulation, hitscan/splash/unit damage, corpse decay, weapon cooldown/reload/bob timers, item pickups, and level-9 anomaly from `f.java` into `c3d::CombatWorld` (`src/combat_world.h/.cpp`) with `WorldState` extensions (`src/world_state.h`). Wired `CombatWorld::initCallbacks`, `clearProjectilesAndEffects`, weapon 1 starter ammo (`clipAmmo[1]=9`, `reserveAmmo[1]=27`), `playerFire`/`cycleWeapon` controls, `tickWorld`, AI `UnitAI::updateUnit`/`stepUnitPhysics`, `decayCorpse`, and HP/ammo HUD display into `src/engine.cpp`. Added `src/combat_world.cpp` to `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,408,135 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/combat_world.h`, `src/combat_world.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,408,135 bytes, 0 errors/warnings)
- **Next Step**: Inspect `r.java` (`GameState`), `u.java` (`CutsceneEngine`), `v.java` (`MenuUI`), `b.java` (`InvadersMinigame`), `k.java`, and `NET_Lizard.java` to port full game progression, HUD, menus, and cutscenes.


### [Stage 4 / Step 8] - LevelMechanics (Triggers, Doors, Lifts, Progression, Camera & Controls)
- **Action**: Inspected `NET_Lizard.java`, `r.java`, `u.java`, `v.java` (lines 1–120), and the remaining trigger/progression/camera/input methods in `f.java` (`R`, `A`, `B`, `N`, `s`, `Q`, `y`, `x`, `S`, `P`, `O`, `d`, `c`, `a(p)`, `af`, `ah`, `g`, `e`, `M/J/K/L/i/j/h/k/ae/ad/W`). Extended `WorldState` (`src/world_state.h`) with camera velocity, triggers, progression scores, and terminal/exit callbacks. Ported these mechanics into `c3d::LevelMechanics` (`src/level_mechanics.h/.cpp`). Updated `src/engine.cpp` to drive movement, inertial camera, proximity doors/lifts/triggers, unit hitscan (`fireHitscan`) & spread (`decayUnitSpread`/`addUnitSpread`), automatic level transition, and fixed `units[0].t` HP readout and `clipAmmo[7]` bounds check in HUD. Added `src/level_mechanics.cpp` to `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,415,967 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/level_mechanics.h`, `src/level_mechanics.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,415,967 bytes, 0 errors/warnings)
- **Next Step**: Port `CutsceneEngine` (`u.java`, scripts `s1`–`s11`) and inspect `b.java` (`InvadersMinigame`) + the rest of `v.java` (`MenuUI`) for full menus, HUD, and progression.


### [Stage 4 / Step 9] - CutsceneEngine (Scripted Cutscenes u.java, s1..s12)
- **Action**: Ported `u.java` into `c3d::CutsceneEngine` (`src/cutscene_engine.h/.cpp`), including script CSV parsing (`loadScript` for `s1`–`s12` via `ResourceManager::loadRawBytes`), wait-condition evaluator (`checkWaitCondition`, cases `0..8`), script interpreter (`executeOp` for opcodes `97..122` `'a'..'z'`), loop execution/step (`step`), unit visibility toggles, and bounded `skipCutscene`. Extended `WorldState` (`src/world_state.h`) with UI state flags (`uiScreenId`, `uiShowMenu`, `uiShowSubtitle`, `onForceRepaint`). Wired `CutsceneEngine` lifecycle (`loadScript`, `reset`, `checkWaitCondition`, `step`, `skipCutscene` on Cross, and animated cutscene black bars `cutsceneBars`) into `src/engine.cpp`. Added `src/cutscene_engine.cpp` to `CMakeLists.txt` and `build.ps1`, rebuilt `build/clone3d.vpk` (1,423,636 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/cutscene_engine.h`, `src/cutscene_engine.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,423,636 bytes, 0 errors/warnings)
- **Next Step**: Inspect `b.java` (`InvadersMinigame`) and the remainder of `v.java` (`MenuUI`) to port the bonus minigame, menus, localized HUD/subtitles, and full game flow (`r.java` + `NET_Lizard.java`).


### [Stage 4 / Step 10] - InvadersMinigame (b.java Easter-Egg Minigame)
- **Action**: Inspected `decompiled/b.java` (lines 1–393), `src/bitmap_font.h`, and `src_vita/input_vita.cpp`. Ported `b.java` into `c3d::InvadersMinigame` (`src/invaders_minigame.h/.cpp`) with bitmap sprite matrices (`kSprites`), 20-alien 5x4 wave progression across 21 levels, player/enemy bullet pools, hit detection, explosion frames, and 240x320 HUD rendering. Added `src/invaders_minigame.cpp` to `CMakeLists.txt` and `build.ps1`, initialized `InvadersMinigame::init()` in `src/engine.cpp`, rebuilt `build/clone3d.vpk` (1,431,080 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/invaders_minigame.h`, `src/invaders_minigame.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,431,080 bytes, 0 errors/warnings)
- **Next Step**: Inspect `v.java` (`MenuUI`) lines 121–1596 and `o.g.a` resource parsing (`tg`, `st` strings, cheat codes, save slots) to implement `MenuUI` and the complete `GameLoop` (`r.java`).


### [Stage 4 / Step 11] - MenuUI, Text Localization Tables, Save I/O & Game HUD (v.java + o.java)
- **Action**: Inspected `decompiled/v.java` (lines 361–1596), `decompiled/o.java` (lines 1–480), `src/gfx.h`, `src/resource_manager.cpp`, and decoded resource names from `r.java` (`tm`, `lz`, `or`, `or_f`, `nl`, `b`, `se`, `tg`, `hh`, `ccc`, `ccu`). Extended `WorldState` (`src/world_state.h`) with menu/option/save flags. Ported `v.java` and `o.java` text/save helpers into `c3d::MenuUI` (`src/menu_ui.h/.cpp`), supporting word-wrapped localization tables (`tm`, `hh`, `tg`, `ab`, `he`), `ccu`/`ccc` HUD sprites, 400-byte binary save records (`clone`), all menu screens (`0..30`, terminal cameras/doors, cheats `#2225`/`#7775`/`#8885`, Bluetooth/leaderboard stubs), animated loading progress, cutscene subtitles, squad command wheel, and gameplay HUDs. Added `src/menu_ui.cpp` to `CMakeLists.txt` and `build.ps1`, wired `MenuUI::init` and `loadSave` into `src/engine.cpp`, rebuilt `build/clone3d.vpk` (1,458,292 bytes, 0 errors/warnings), and updated `PROGRESS.md`.
- **Files**: `src/world_state.h`, `src/menu_ui.h`, `src/menu_ui.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,458,292 bytes, 0 errors/warnings)
- **Next Step**: Integrate full `r.java` + `NET_Lizard.java` lifecycle in `src/engine.h/.cpp` + `src_vita/main.cpp` (splash `lz` -> intro `or`/`or_f` -> Main Menu -> gameplay/cutscenes/pause/minigame/terminal UI/save-on-exit).


### [Stage 4 / Step 12] - Full GameLoop Integration (r.java + NET_Lizard.java + PS Vita Input)
- **Action**: Completed porting `NET_Lizard.java` and `r.java` into `c3d::Game` (`src/engine.h/.cpp`) with fixed 77 ms (`~13 Hz`) J2ME simulation timestep accumulator, `SplashLogo` (`lz`) and animated `IntroTitle` (`or` + `or_f`) screens, seamless transitions across `MenuUI`, `InvadersMinigame`, `CutsceneEngine`, `LevelLoader`, `LevelMechanics`, `CombatWorld`, and `SceneRenderer3D`, audio SFX callbacks (`onWeaponSound`/`onPlayerHurt`), terminal/level-completion callbacks, god-mode/inventory persistence, and save-on-exit. Updated `src_vita/input_vita.cpp` Gameplay key bindings so `D-pad/LStick` move/turn, `RStick/L/R` strafe (`49`/`51`), `Square` interacts/cycles weapon (`48`), `Triangle` opens squad commands (`42`), `Start` pauses (`35`), and `Select` toggles auto-aim (`-7`). Rebuilt `build/clone3d.vpk` (1,458,471 bytes, 0 errors/warnings) and marked Stage 4 complete in `PROGRESS.md`.
- **Files**: `src/engine.h`, `src/engine.cpp`, `src_vita/input_vita.cpp`, `PROGRESS.md`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,458,471 bytes, 0 errors/warnings)
- **Next Step**: Stage 5 — Deploy `build/clone3d.vpk` on PS Vita or Vita3K to verify runtime startup, splash/intro/menus, 3D rendering, audio, saves, and gameplay feel across levels 1–12.


### [Stage 5 / Step 1] - Fixed Level Binary Offset Desync, BIP Unsigned Header & Audio Volume/Prompt
- **Action**: Diagnosed Vita3K playtest issues (black 3D viewport after level start and silent audio). Verified all 12 level files (`lvl1.png`–`lvl12.png`) and `1.wav`–`5.wav` (`PCM 8-bit 8kHz mono`) against `f.java`. Fixed critical byte-offset bug in `LevelLoader::loadLevelGeometry` (`src/level_loader.cpp`: per-face lighting array is 1 byte per face `off++`, previously `off += 2`, which shifted all sectors after sector 0, portals, meshes, and units), fixed signed `int8_t` overflow in `decodeBipPixels` `readPairBE`, added empty texture/palette guards in `SoftwareRasterizer` (`src/rasterizer.cpp`), added explicit `sceAudioOutSetVolume` to `SCE_AUDIO_VOLUME_0DB` in `src_vita/platform_vita.cpp`, defaulted sound confirmation screen (`MenuUI::buildScreen(0)`) to `"да"` with immediate confirmation SFX, added `unitFire` sector SFX in `src/combat_world.cpp`, and added `launchLevel` diagnostic logging in `src/engine.cpp`. Rebuilt `build/clone3d.vpk` (1,458,827 bytes, 0 errors/warnings).
- **Files**: `src/level_loader.cpp`, `src/rasterizer.cpp`, `src_vita/platform_vita.cpp`, `src/menu_ui.cpp`, `src/combat_world.cpp`, `src/engine.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,458,827 bytes, 0 errors/warnings)
- **Next Step**: Re-test `build/clone3d.vpk` in Vita3K; inspect `ux0:data/Clone3D/port.log` and `audio.log` if any 3D/audio edge cases remain.


### [Stage 5 / Step 2] - Fixed Restart Barriers/Inventory Reset, Per-Tick Spread Bug, UnitAI Bounds & Audio Distance
- **Action**: Checked Vita3K feedback and `build/audio.log` (`SceAudio mixer started, port=7, 48000Hz stereo`). Confirmed music tracks are stored as J2ME MIDI (`mm.mid`, `mm0.mid`–`mm2.mid`), which currently have no MIDI synthesizer wired. Fixed four runtime bugs:
  1) Level restart (`src/engine.cpp`, `src/menu_ui.cpp`): `Game::launchLevel` now runs `CutsceneEngine::reset()` + `skipCutscene()` on `restartSame` (so intro barriers like `t==19` are cleared properly) and always reloads/resets inventory via `loadSave(true, false)` (while New Game saves the cleared starter inventory before launching). Pressing Cross while dead now opens the pause/restart menu (`uiScreenId = 2`).
  2) Per-tick spread & AI bugs (`src/engine.cpp`, `src/unit_ai.cpp`): removed erroneous per-frame `LevelMechanics::addUnitSpread(u)` call in `stepGameplay()` (which kept weapon spread pinned to 15 and caused inaccurate aim/shooting), added rotating `pushApart(u, cycleIdx)` between NPCs, and guarded `hasLineOfSight`/`pickPatrolTarget`/`findRetreatSector` against sky/out-of-bounds sector IDs (`999`).
  3) Distant gunfire SFX (`src/combat_world.cpp`): expanded `unitFire` and `turretFire` weapon sound triggers from strict same-sector check to a `< 3500` manhattan distance radius around the camera.
- **Files**: `src/engine.cpp`, `src/menu_ui.cpp`, `src/unit_ai.cpp`, `src/combat_world.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,459,081 bytes, 0 errors/warnings)
- **Next Step**: Re-test `build/clone3d.vpk` in Vita3K; optionally add lightweight MIDI->PCM playback for `mm*.mid` tracks on `SceAudio` if desired.



### [Stage 5 / Step 3] - Twin-Stick Head Look Controls & 48kHz SMF MIDI Music Synthesizer
- **Action**: Configured dedicated right-stick head look (`yaw` + `pitch` without movement side effects) and twin-stick PS Vita bindings, and implemented native 48kHz stereo MIDI music playback for `mm.mid` (menu) and `mm0.mid`–`mm2.mid` (levels) mixed directly into `SceAudio` alongside SFX:
  1) Controls (`src_vita/input.h`, `src_vita/input_vita.cpp`, `src_vita/main.cpp`, `src/engine.h`, `src/engine.cpp`): removed discrete right-stick turn bindings, normalized right stick (`normalizeStick`, deadzone 22, `-100..+100`) passed via `Game::setLookAxes(rx, ry)` purely for camera head look (`camYaw`/`camPitch`), mapped `L-Stick` to move/strafe (`StrafeLeft`/`StrafeRight`), `D-Pad` to move/turn, `R`/`Cross`/`Circle` to fire, `L` to cycle weapon, `Square` to use (`0`), `Triangle` to squad menu (`*`), `Start` to pause (`#`), and `Select` to center pitch (`-7`).
  2) MIDI Synth & Playback (`src/midi_synth.h`, `src/midi_synth.cpp`, `src_vita/platform_vita.h`, `src_vita/platform_vita.cpp`, `src/audio.h`, `src/audio.cpp`, `src/world_state.h`, `src/menu_ui.cpp`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`): added `parseSmfMidi` and 24-voice 8-waveform `MidiSynth` mixing at 48kHz inside `audioThreadEntry` under `g_audioSema` (`audioLock`/`audioUnlock`). Enabled `gWorld.musicEnabled = true` by default on PS Vita (no J2ME single-channel conflict) and wired `AudioPlayer::playMusic`/`stopMusic`/`setMusicEnabled` to `mm.mid` (menu) and `mm0.mid`–`mm2.mid` (`playLevelMusicTrack` in `Game::launchLevel`) plus live option toggles in `MenuUI`.
- **Files**: `src/midi_synth.h`, `src/midi_synth.cpp`, `src_vita/input.h`, `src_vita/input_vita.cpp`, `src_vita/main.cpp`, `src_vita/platform_vita.h`, `src_vita/platform_vita.cpp`, `src/audio.h`, `src/audio.cpp`, `src/world_state.h`, `src/menu_ui.cpp`, `src/engine.h`, `src/engine.cpp`, `CMakeLists.txt`, `build.ps1`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,482,956 bytes, exit code 0)
- **Next Step**: Test updated `build/clone3d.vpk` in Vita3K / PS Vita to verify MIDI music playback and right-stick head look feel.



### [Stage 5 / Step 4] - Native 16:9 Widescreen Rendering (`564x320` -> `960x544`)
- **Action**: Replaced the hardcoded 3:4 (`240x320`) software framebuffer with native 16:9 widescreen (`564x320`, `kHalfW = 282`, true widened horizontal FOV without aspect stretching):
  1) 3D Frustum, Projection & Rasterizer (`src/gfx.h`, `src/world_state.h`, `src/collision_physics.cpp`, `src/rasterizer.cpp`, `src/scene_renderer.cpp`): updated `frustumPlanes`, portal traverse bounds (`{126, 127, kHalfW, kHalfW + 1}`), projection center X (`kHalfW << 16`), particle/billboard clipping, and affine/perspective span bounds (`[0, kScreenW) x [0, kView3dH)`). Shifted the `252`-px 3D viewport down by `kView3dTop = 34` (`target.px.data() + 34 * target.w`) so `y=126` aligns with the HUD crosshair at `y=160` and removes the bottom black gap. Anchored first-person RLE weapon and muzzle-flash sprites (`drawRleBipSprite`) relative to the right edge (`kScreenW - 240`).
  2) Menus, Intros, Minigame & HUD (`src/engine.cpp`, `src/menu_ui.cpp`): centered splash logo, progress bar, title art (`or.png`), and the 240px `InvadersMinigame` stage; widened `MenuUI` green bars, text wrapping, scrollbar, loading strip, and in-game HUD crosshair/arrows/action buttons to `564px`.
  3) Vita Presentation (`src_vita/display_vita.cpp`): snapped near-exact `Auto` aspect dimensions (`<= 2px` delta) directly to `960x544` so `564x320` fills the entire PS Vita screen cleanly with zero borders.
- **Files**: `src/gfx.h`, `src/world_state.h`, `src/collision_physics.cpp`, `src/rasterizer.cpp`, `src/scene_renderer.cpp`, `src/engine.cpp`, `src/menu_ui.cpp`, `src_vita/display_vita.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,483,501 bytes, exit code 0)
- **Next Step**: Test native 16:9 widescreen in Vita3K / PS Vita (3D walls, weapon/flash alignment, menus, HUD, and performance).



### [Stage 5 / Step 5] - Widescreen 16:9 Title Screen Art (`or_wide.png`)
- **Action**: Replaced the narrow 240x320 title art (which displayed Bluetooth badge and left side bars in 16:9) with the selected wide combat-hangar artwork resized to `564x320` (`src_vita/or_wide.png`, 479,834 bytes), updated `Game::init()` (`src/engine.cpp`) to load `or_wide` with `or` fallback, added an `app0:data/` asset fallback in `loadDataAsset` (`src/assets.cpp`) so `ux0:data/Clone3D/data` overrides still pick up newly packed Vita assets, and packed `src_vita/or_wide.png=data/or_wide.png` in `build.ps1`.
- **Files**: `src_vita/or_wide.png`, `src/engine.cpp`, `src/assets.cpp`, `build.ps1`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,964,085 bytes, exit code 0)
- **Next Step**: Launch updated `build/clone3d.vpk` in Vita3K / PS Vita to verify the full-screen 16:9 title splash with sliding `CLONE 3D` overlay.



### [Stage 5 / Step 6] - Removed Unused Main Menu "Buy" Entry & Added PS Vita LiveArea Artwork
- **Action**:
  1) Main Menu cleanup (`src/menu_ui.cpp`): verified via `tm.png` (`4: купить`) and `decompiled/v.java` (`r.D` -> `d.i()` SMS shareware activation) that `addItem(4, 35, 0)` in `MenuUI::buildScreen(1)` was the legacy J2ME "Купить" DRM item (the actual "продолжить" entry is `addItem(3, 9, 120)` controlled by `gWorld.unlockedLevel > 0`). Removed `addItem(4, 35, 0)` cleanly.
  2) PS Vita LiveArea Bubble & Artwork (`src_vita/sce_sys/`): generated 8-bit indexed palette PNGs (`IHDR depth=8, colorType=3`, matching real Vita installer requirements to avoid `0x8010113D`) from the selected Variant 2 hangar artwork (`or_wide.png` / `or_wide_opt2`) and the extracted `CLONE 3D` transparent logo (`or_f.png`):
     - `src_vita/sce_sys/icon0.png` (`128x128`, 11,276 bytes)
     - `src_vita/sce_sys/pic0.png` (`960x544`, 194,463 bytes)
     - `src_vita/sce_sys/livearea/contents/bg.png` (`840x500`, 187,044 bytes)
     - `src_vita/sce_sys/livearea/contents/startup.png` (`280x158` with `tRNS` index 0 transparency, 8,862 bytes)
     - `src_vita/sce_sys/livearea/contents/template.xml` (`style="a1"`)
  3) Packed all LiveArea assets in `build.ps1` and built `build/clone3d.vpk` (2,156,991 bytes, exit code 0).
- **Files**: `src/menu_ui.cpp`, `src_vita/sce_sys/icon0.png`, `src_vita/sce_sys/pic0.png`, `src_vita/sce_sys/livearea/contents/bg.png`, `src_vita/sce_sys/livearea/contents/startup.png`, `src_vita/sce_sys/livearea/contents/template.xml`, `build.ps1`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,156,991 bytes, exit code 0)
- **Next Step**: Test updated `build/clone3d.vpk` on PS Vita / Vita3K (LiveArea bubble/gate, Main Menu without "Купить", widescreen 16:9 gameplay, right-stick look, and MIDI music).



### [Stage 5 / Step 7] - Fixed Computer/Terminal Interaction, Menu Rebuild Sync & HUD Prompt
- **Action**: Diagnosed why in-level computer terminals (`seg.t == 12`, e.g. level 2 terminals) could not be entered or used properly:
  1) Root menu sync bug (`src/menu_ui.cpp`): `MenuUI::syncScreen()` previously set `currentScreenSync_ = gWorld.uiScreenId` without calling `buildScreen`, which prevented `renderMenu` from building Screen `25` (Terminal Root) when `onOpenTerminal` opened it. Changed `syncScreen()` to reset `currentScreenSync_ = -1`. Also added an explicit `return;` at the end of Screen `27` (turret/camera control) state toggle so missing door IDs cannot fall through to Main Menu (`uiScreenId = 1`).
  2) Proximity detection & HUD prompt (`src/level_mechanics.cpp`, `src/menu_ui.cpp`): extracted shared `findNearbyTerminal` (`dxy < 450 && dz < 280 && dist < 700`), updated `gWorld.nearTerminalId` every tick inside `updateProximityTriggers`, displayed the `"нажмите '0'"` prompt in `MenuUI::renderGameHud` when standing near a terminal (`gWorld.nearTerminalId >= 0`), and removed the unintended `CombatWorld::cycleWeapon(1)` call from `interactOrToggleVehicle()` (`Square` button).
  3) Turret view exit (`src/engine.cpp`): pressing `Select` (`-7`) while controlling a terminal turret/camera (`gWorld.activeDoorTrigger != -1`) now calls `MenuUI::handleBack()` to return to the terminal menu cleanly.
- **Files**: `src/level_mechanics.cpp`, `src/menu_ui.cpp`, `src/engine.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,156,668 bytes, exit code 0)
- **Next Step**: Test computer terminal entry (`Square` when prompt appears), Security Cameras/Turrets, Documents, and Arcade minigame on Level 2 in Vita3K / PS Vita.



### [Stage 5 / Step 8] - Fixed Terminal Turret Exit Controls & Mesh Visibility Restoration
- **Action**:
  1) Turret exit (`src/engine.cpp`): pressing `Square` (`48`) while in terminal turret camera mode (`gWorld.activeDoorTrigger != -1`) now exits back to the terminal menu via `MenuUI::handleBack()` (alongside `Start` and `Select`).
  2) Turret visibility (`src/menu_ui.cpp`): ensured `MenuUI::handleConfirm` `case 28:` and `MenuUI::openScreen()` restore `gWorld.meshSegments[activeDoorTrigger].u = true` before switching/clearing `activeDoorTrigger`, preventing any turret from remaining invisible after switching turrets or exiting.
- **Files**: `src/engine.cpp`, `src/menu_ui.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,156,764 bytes, exit code 0)
- **Next Step**: Re-test terminal turret camera control and exit in Vita3K / PS Vita.



### [Stage 5 / Step 9] - Updated PS Vita `TITLE_ID` to `CLONE3D01`
- **Action**: Updated `TITLE_ID` in `build.ps1` from `CLON00001` to `CLONE3D01` (9 characters) and rebuilt `build/clone3d.vpk` (2,156,765 bytes, exit code 0).
- **Files**: `build.ps1`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,156,765 bytes, exit code 0)
- **Next Step**: Install/launch updated `build/clone3d.vpk` with `TITLE_ID=CLONE3D01` in Vita3K / PS Vita.



### [Stage 5 / Step 10] - Menu-Only Touch Controls (`SceTouch`) & Distant Texture/Model Clarity
- **Action**:
  1) Menu-only front touch (`src_vita/input.h`, `src_vita/input_vita.cpp`, `src_vita/main.cpp`, `src/menu_ui.h`, `src/menu_ui.cpp`, `src/engine.h`, `src/engine.cpp`, `build.ps1`, `CMakeLists.txt`): enabled `SCE_TOUCH_PORT_FRONT` (`-lSceTouch_stub`), mapped `1920x1088` touch coordinates to `564x320` strictly when `Context::Menu` is active (disabled during gameplay), and added `MenuUI::handleTouch` / `Game::platformTouch` (tap to skip splash/intro, tap list items to select/confirm, tap bottom-right for Back, vertical swipe to scroll lists and text screens).
  2) Distant visibility & anti-shimmering (`src/level_loader.cpp`, `src/rasterizer.cpp`): raised minimum ambient light floor for distant geometry and objects (`70` -> `105`) so enemies/doors stay legible against dark walls, and added 2-tap averaged texel filtering on minified opaque affine spans (`abs(du) >= 2<<16 || abs(dv) >= 2<<16`) to reduce distant texture shimmer.
- **Files**: `src_vita/input.h`, `src_vita/input_vita.cpp`, `src_vita/main.cpp`, `src/menu_ui.h`, `src/menu_ui.cpp`, `src/engine.h`, `src/engine.cpp`, `src/level_loader.cpp`, `src/rasterizer.cpp`, `build.ps1`, `CMakeLists.txt`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,157,925 bytes, exit code 0)
- **Next Step**: Test touch navigation in menus and distant wall/enemy clarity in Vita3K / PS Vita.



### [Stage 5 / Step 11] - Removed Minify Filter & Fixed 1-Pixel Wall Seam Cracks
- **Action**:
  1) Removed the 2-tap `minify` texel averaging branch in `src/rasterizer.cpp` (kept the brighter `105` minimum ambient light floor in `src/level_loader.cpp`).
  2) Added `+1` pixel overlap (`if (!alphaKey) ++count;`) on opaque scanlines in `rasterizeAffineCommon` (`src/rasterizer.cpp`) to eliminate 1-pixel black cracks along shared triangle seams between adjacent walls.
- **Files**: `src/rasterizer.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 2,157,865 bytes, exit code 0)
- **Next Step**: Verify wall seams and performance in Vita3K / PS Vita.



### [Stage 5 / Step 12] - Separated Game Data from VPK & Added `.jar` Auto-Unpacker
- **Action**:
  1) Lightweight VPK (`build.ps1`): removed `resources/unpacked/` packing from `clone3d.vpk` (only `eboot.bin`, `param.sfo`, `sce_sys/*`, and `src_vita/or_wide.png=data/or_wide.png` remain in the VPK, reducing size to 1,271,947 bytes).
  2) Built-in `.jar` auto-extractor (`src_vita/jar_unpack.h`, `src_vita/jar_unpack.cpp`, `src_vita/platform_vita.cpp`, `CMakeLists.txt`): on startup, if `ux0:data/Clone3D/data/fnt.png` is missing, `tryUnpackJarToData` scans `ux0:data/Clone3D/` for `clone3d.jar` (or any `*.jar`) and extracts all non-`.class` / non-`META-INF/` assets using `stbi_zlib_decode_noheader_buffer` into `ux0:data/Clone3D/data/`.
  3) Missing-data guard (`src_vita/platform_vita.h`, `src_vita/main.cpp`): added `platform::hasGameData()` check before `game.init()`, showing an error screen and waiting for button press if neither `data/` nor a `.jar` was provided.
- **Files**: `src_vita/jar_unpack.h`, `src_vita/jar_unpack.cpp`, `src_vita/platform_vita.h`, `src_vita/platform_vita.cpp`, `src_vita/main.cpp`, `build.ps1`, `CMakeLists.txt`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,271,947 bytes, exit code 0)
- **Next Step**: Test installing `build/clone3d.vpk` with `clone3d.jar` placed in `ux0:data/Clone3D/` on PS Vita / Vita3K.



### [Stage 5 / Step 13] - Cross-Platform UPnP Relay Server & PS Vita `SceNet` Multiplayer Integration
- **Action**:
  1) Universal Relay Server (`server/main.cpp`, `server/CMakeLists.txt`, `server/README.md`): created a dependency-free C++17 TCP room/relay server for Windows (`ws2_32`) and Linux (POSIX sockets) with built-in UPnP IGD auto port-forwarding (`AddPortMapping`), supporting `HOST <GAME_ID>` and `JOIN <GAME_ID>` room matching for Clone 3D and future J2ME/Vita ports.
  2) PS Vita `SceNet` Integration (`src_vita/net_vita.h`, `src_vita/net_vita.cpp`, `src/menu_ui.cpp`, `src_vita/main.cpp`, `build.ps1`, `CMakeLists.txt`): implemented `SceNet` / `SceNetCtl` non-blocking relay client/host reading `ux0:data/Clone3D/server.txt` (default `127.0.0.1:7777`), wired `MenuUI` Multiplayer screens (`20`, `22`) to host/join `"CLONE3D"`, and linked `-lSceNet_stub` and `-lSceNetCtl_stub`.
- **Files**: `server/main.cpp`, `server/CMakeLists.txt`, `server/README.md`, `src_vita/net_vita.h`, `src_vita/net_vita.cpp`, `src/menu_ui.cpp`, `src_vita/main.cpp`, `build.ps1`, `CMakeLists.txt`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,277,837 bytes, exit code 0)
- **Next Step**: Compile `server/main.cpp` on Windows/Linux, set `ux0:data/Clone3D/server.txt` to host `IP:port`, and test multiplayer room pairing.



### [Stage 5 / Step 14] - Built Windows Relay Server (`vitaport_relay.exe`)
- **Action**: Compiled `server/main.cpp` with `D:\mingw64\bin\g++.exe` (`-std=c++17 -O2 -static -lws2_32`) into standalone `build/vitaport_relay.exe` (616,698 bytes, exit code 0).
- **Files**: `build/vitaport_relay.exe`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/vitaport_relay.exe`, 616,698 bytes, exit code 0)
- **Next Step**: Run `build\vitaport_relay.exe 7777` on the host PC and set `ux0:data/Clone3D/server.txt` to `<IP>:7777` on PS Vita / Vita3K.



### [Stage 5 / Step 15] - Restored Multiplayer Menu Button in Main Menu
- **Action**: Restored `addItem(50, 21, 0);` (`мультиплеер`) in `MenuUI::buildScreen(1)` (`src/menu_ui.cpp`) and rebuilt `build/clone3d.vpk` (1,277,781 bytes, exit code 0).
- **Files**: `src/menu_ui.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,277,781 bytes, exit code 0)
- **Next Step**: Test `мультиплеер` -> `сервер` / `клиент` against `vitaport_relay.exe` locally.



### [Stage 5 / Step 16] - Added In-Game Server IP Editor & TCP Ping Screen
- **Action**:
  1) `net::pingServer(int& outMs)` (`src_vita/net_vita.h`, `src_vita/net_vita.cpp`): added TCP connect latency measurement (with DNS resolution support) in milliseconds.
  2) Multiplayer `IP / PING` menu (`src/menu_ui.cpp`): added `IP / PING` right above `Назад` in Multiplayer menu (`uiScreenId = 20`) opening `uiScreenId = 31` with built-in keypad (`0-9`, `.`, `:`, `BACKSPACE`), `SAVE IP` (writes `ux0:data/Clone3D/server.txt`), and `PING` (displays `PING: XX ms` / `PING: FAIL` in the header).
- **Files**: `src_vita/net_vita.h`, `src_vita/net_vita.cpp`, `src/menu_ui.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,280,576 bytes, exit code 0)
- **Next Step**: Test `Мультиплеер` -> `IP / PING` -> `PING` / `SAVE IP` and host/client pairing on PS Vita / Vita3K.



### [Stage 5 / Step 17] - Added Native PS Vita Keyboard (`SceImeDialog`) for Server IP Entry
- **Action**: Implemented `net::editServerAddressIme()` in `src_vita/net_vita.h` and `src_vita/net_vita.cpp` using `SceImeDialog` (`SCE_IME_TYPE_BASIC_LATIN`), wired `EDIT IP (KEYBOARD)` (`action = 37`) at the top of `MenuUI` screen `31` (`src/menu_ui.cpp`), linked `-lSceCommonDialog_stub` in `build.ps1` and `CMakeLists.txt`, and rebuilt `build/clone3d.vpk` (1,281,595 bytes, exit code 0).
- **Files**: `src_vita/net_vita.h`, `src_vita/net_vita.cpp`, `src/menu_ui.cpp`, `build.ps1`, `CMakeLists.txt`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,281,595 bytes, exit code 0)
- **Next Step**: Test `Мультиплеер` -> `IP / PING` -> `EDIT IP (KEYBOARD)` on PS Vita / Vita3K.



### [Stage 5 / Step 18] - Simplified `IP / PING` Menu & Added `sceCommonDialogSetConfigParam`
- **Action**: Removed the on-screen digit/character list items from `MenuUI` screen `31` (`src/menu_ui.cpp`, leaving `EDIT IP`, `PING`, `Назад`), added `sceCommonDialogSetConfigParam` + error logging for `sceImeDialogInit` in `src_vita/net_vita.cpp`, and rebuilt `build/clone3d.vpk` (1,281,655 bytes, exit code 0).
- **Files**: `src/menu_ui.cpp`, `src_vita/net_vita.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,281,655 bytes, exit code 0)
- **Next Step**: Test `EDIT IP` on PS Vita / Vita3K and check `ux0:data/Clone3D/port.log` if `sceImeDialogInit` returns an error.



### [Stage 5 / Step 19] - Built-In 4x4 On-Screen IP/Port Keypad Overlay
- **Action**: Confirmed `sceImeDialogInit` failed with `0x80020436` in `build/port.log` (Gxm not initialized under pure `SceDisplay`). Implemented a self-contained 4x4 on-screen keypad overlay (`0-9`, `.`, `:`, `DEL`, `CLR`, `OK`, `ESC`) in `src/menu_ui.cpp` supporting both D-pad/Cross and touch input, triggered by `EDIT IP` on screen `31`, and rebuilt `build/clone3d.vpk` (1,283,692 bytes, exit code 0).
- **Files**: `src/menu_ui.cpp`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,283,692 bytes, exit code 0)
- **Next Step**: Test `EDIT IP` keypad and `PING` on PS Vita / Vita3K.

### [Stage 5 / Step 20] - Clone 3D 2-Slot Multiplayer Lobby & Gameplay Sync
- **Action**: Added room ID (`RANDOM` or custom), optional password, and 2-slot lobby UI (`SLOT 1 [HOST]` / `SLOT 2 [CLIENT]`) in `src/menu_ui.cpp` using `CLONE3D` / `CLONE3D_<room>_<pass>` game IDs (no `vitaport_relay.exe` changes required). Added 20-byte `NetSyncPkt` (`x, y, z, yaw, hp, sec`) peer state exchange in `Game::stepGameplay()` in `src/engine.cpp`. Rebuilt VPK.
- **Files**: `src/menu_ui.cpp`, `src/engine.cpp`, `build/clone3d.vpk`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,286,722 bytes)
- **Next Step**: Test 2-slot hosting/joining and peer movement sync between two Vita/Vita3K clients via `vitaport_relay.exe`.

### [Stage 5 / Step 21] - Multi-Slot Room Support in vitaport_relay
- **Action**: Updated `server/main.cpp` to support multi-slot rooms (`HOST <GAME_ID> [SLOTS]`, default 2, range 2..16; backwards-compatible with `HOST <GAME_ID>`). Rooms wait until all slots are filled before sending `GO\n` to all members and broadcasting relayed packets to all other members in the same room. Rebuilt `build/vitaport_relay.exe` with `D:\mingw64\bin\g++.exe`.
- **Files**: `server/main.cpp`, `build/vitaport_relay.exe`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/vitaport_relay.exe`)
- **Next Step**: Test 2-slot and multi-slot rooms with `vitaport_relay.exe` and `clone3d.vpk`.

### [Stage 5 / Step 22] - Refresh Menu Labels Immediately on OSK Close
- **Action**: Called `buildScreen(gWorld.uiScreenId, font)` immediately when `g_oskOpen` becomes false in `MenuUI::handleTouch()` and `MenuUI::handleConfirm()` in `src/menu_ui.cpp`, so `ROOM:`, `PASS:`, and `SRV:` labels update visually right after pressing `OK`/`ESC`. Rebuilt VPK.
- **Files**: `src/menu_ui.cpp`, `build/clone3d.vpk`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,286,783 bytes)
- **Next Step**: Verify `ROOM:` and `PASS:` update immediately in the multiplayer menu on Vita/Vita3K.

### [Stage 5 / Step 23] - Built-in EN/RU Localization & External .txt Language Mods
- **Action**: Created `src/loc.h` and `src/loc.cpp` with built-in `EN` and `RU` dictionaries (UTF-8 -> UTF-16 for Cyrillic font support) plus automatic scanning of `ux0:data/Clone3D/lang/*.txt` (`KEY=VALUE` format). Added `LANG: <EN/RU/...>` toggle in Settings (`case 3` / `action 44`) in `src/menu_ui.cpp` and added `src/loc.cpp` to `build.ps1`. Rebuilt VPK.
- **Files**: `src/loc.h`, `src/loc.cpp`, `src/menu_ui.cpp`, `build.ps1`, `build/clone3d.vpk`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/clone3d.vpk`, 1,315,300 bytes)
- **Next Step**: Test language switching (`EN`, `RU`, and custom `.txt` files in `ux0:data/Clone3D/lang/`) on Vita/Vita3K.

### [Stage 5 / Step 24] - Bugfix & Git Publication Prep
- **Action**: Fixed `isHost` check in `dropClient()` in `server/main.cpp` (captured `slot == 0` before resetting `slot = -1`). Created `.gitignore` (excluding `build/`, `decompiled/`, `resources/unpacked/`, `*.jar`, `refs/`, `mingw64/`) and `README.md` with build/setup instructions for both `clone3d.vpk` and `vitaport_relay`. Rebuilt `build/vitaport_relay.exe`.
- **Files**: `server/main.cpp`, `.gitignore`, `README.md`, `build/vitaport_relay.exe`, `DEVLOG.md`
- **Build Status**: Compiled OK (`build/vitaport_relay.exe`, `build/clone3d.vpk` up to date)
- **Next Step**: Ready to initialize/push Git repository.

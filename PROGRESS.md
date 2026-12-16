# Class Role Map - Net Lizard Clone 3D Decompilation

## Identified Classes and Roles (a-y)

### a -> DiscoveryHandler
Constructor: `a(k k2)`
Methods: deviceDiscovered, inquiryCompleted, serviceSearchCompleted, servicesDiscovered
Role: Device discovery handler (Bluetooth/network device detection callbacks)

### b -> InvadersMinigame (previously DrawUtils)
Bonus terminal Space Invaders minigame (`"level " + (l + 1)`, 5x4 alien grid, pixel-art bitmaps `k[][]`).
Role: In-game bonus Space Invaders minigame (`b.java`).

### c -> SceneObjectData (previously mislabeled MarkerEmpty)
Fields: `short[] a, b; int[] l; byte[] o = new byte[9]` (7 elements initialized to `-1`), `int c, d, f..k, m, n, p; short e, q;`
Role: Scene/mesh/item data record stored in `f.k[]` (used by the 3D engine `f`).

### d -> TrialDrmGate (previously mislabeled SaveManager)
Constructor: `d(r r2, n n2)`
Uses `HttpConnection`, `MessageConnection`, `TextMessage`, `RecordStore`, `getAppProperty`
Role: Net Lizard SMS/HTTP trial activation & demo gate (stub out as unlocked/licensed on PS Vita; actual save/settings `RecordStore` belongs to `o`).

### e -> TransformVertexData (previously mislabeled MarkerEmpty)
Fields: `int a, b, c, g, i, j, k, l, m; short d, e, f, h;`
Role: 3D vertex/entity/sprite transform record stored in `f.R[]` and `f.U[]` (used heavily in `g`, `j`, `l`, `q`).

### f -> Scene3DEngine (previously GameFrame)
5401-line 3D engine: BIP texture/sprite decoder (`C`, `b`, `a`, `ai`, `I`), level loader (`lvl*`, `o/o*`, `oi`, `un*`), portal traversal & 3D software renderer, projectiles/effects, plus J2ME startup self-check wrapper.
Role: 3D scene loader, portal renderer, and gameplay simulation (`LevelLoader` in `src/level_loader.h/.cpp` + renderer to be ported next).

### g -> CollisionPhysics (previously EntityLogic)
16.16 fixed-point `cos360` / `sin360` LUTs, radii/speed tables (`O = 0..4`), 3D vertex/mesh/unit transforms (`>> 16`), painter's quicksort, swept AABB & sector-plane collision/slide physics, portal raycasting, hitscan & projectile spawning.
Role: Fixed-point trig/transforms, collision physics, and raycasting (`CollisionPhysics` in `src/collision_physics.h/.cpp`).

### h -> MeshSegmentData (previously mislabeled MarkerEmpty)
Fields: `short[] a, b; boolean c, d, l, s, u = true; short e, r; int f..k, m..q; byte t;`
Role: Level/mesh/BSP-or-portal segment data record stored in `f.i[]`.

### i -> LeaderboardUI (previously LevelLoader)
Uses `HttpConnection` and `RecordStore` (`"rnms"`) for online/local high-score submission and leaderboard display.
Role: High-score / online leaderboard screen (stub/local-only on PS Vita).

### j -> PortalClipper (previously mislabeled GridCalculator)
Fields: `byte a; e b[4]; short c, d; boolean e = false;`
Methods: `a(e[], e[], int[][])` (5-plane frustum clip, `>> 22` & `>> 18`) and `a/b/c/d(e[], e[], int, int)` (4-plane side frustum clip, `>> 24`)
Role: 3D frustum/portal polygon clipper and portal quad record (`PortalQuad` / `PortalClipper`).

### k -> GameTask
Constructor: `k(int n2)`, static block with run() method and void a(), b(), c(), d(), e(), f(), g(), h(), i() methods
Role: Background task / game loop utility class that runs game updates, handles periodic operations (likely used for level initialization or background processing)

### l -> SoftwareRasterizer (previously DistanceCalculator)
Perspective-correct 16px-subdivided shaded triangle rasterizer (`l.a(e,e,e)`), affine 128x128 alpha-keyed (`l.b`) and 256x256 opaque (`l.c`) triangle rasterizers, clipped colored particle quads, and 3D translucent billboard sprites (`f.bR`, `f.aQ`).
Role: Software 3D triangle/particle/sprite rasterizer (`SoftwareRasterizer` in `src/rasterizer.h/.cpp`).

### m -> TranslucentOverlay (previously TileComponent)
240x320 `Canvas` helper with `m.a(Graphics, x, y, w, h, rgb, alpha)` translucent fill rectangle.
Role: Translucent rectangle overlay helper (ported to `Surface::fillRectTranslucent` in `src/gfx.h/.cpp`).

### n -> BitmapFont (previously TileRenderer)
Loads `cf.png` glyph metrics (`6` bytes/glyph: `x, y, w, h, offX, offY`) and `fnt.png` atlas via `o` (`ResourceManager`), maps ASCII + Cyrillic + Latin-1 via `f[]` table.
Role: Bitmap font renderer (`BitmapFont` in `src/bitmap_font.h/.cpp`).

### o -> ResourceManager
Constructor minimal static block; methods: `static final Image a(String object)`, `static final byte[] a(byte[] byArray)`, string manipulation (`string = new String('/' + string)`), protected c() method
Role: Resource manager / image loader that loads images, textures and binary data from resources for the game

### p -> PlayerUnit
Constructor: minimal `p()`, fields `byte d`, `short t`
Role: Unit/player entity type with position/speed fields (d=distance-like, t=time/timer), used by q to compute unit values and validations

### q -> UnitAI (previously UnitManager)
Portal line-of-sight checks (`hasLineOfSight`), target acquisition (`acquireTarget`), vehicle boarding (`tryBoardVehicle`), combat state machine (`stepCombatAI`), yaw/pitch aiming, retreat/patrol pathing, and sliding door / ceiling turret updates (`updateDoorsAndTurrets`).
Role: Unit AI, line-of-sight, and door/turret controller (`UnitAI` in `src/unit_ai.h/.cpp`).

### r -> GameState
Constructor: `public r()`, constructor also takes `r() { ... }`; methods include graphics (`a(Graphics graphics)`), `keyPressed`, `keyReleased`, `paint(Graphics graphics)`, `run()` method, `hideNotify`/`showNotify`, random element generation via `Random aC`, hides/shows UI elements
Role: Main game world / state class that handles rendering (paint), input callbacks (`keyPressed`/`keyReleased`), and manages the game loop including hide/show notification logic

### s -> SectorRoomData (previously mislabeled MarkerEmpty)
Fields: `short[][] a; short[] b; byte[][] i; int c..h, j, k;`
Role: 3D sector/room/polygon data record stored in `f.l[]`.

### t -> DiscoveryManager
Constructor: `t(k k2)`; methods include `deviceDiscovered`, `inquiryCompleted`, `serviceSearchCompleted`, `servicesDiscovered`
Role: Network discovery manager that handles Bluetooth/network device detection callbacks (similar to a, but used by r with GameTask)

### u -> CutsceneEngine (previously LevelRenderer)
Opcode-driven cutscene & script sequencer (opcodes 97..107+: camera positioning, unit teleport, mesh movement, revive, camera orbit, effect spawn, hide mesh, dialogue triggers).
Role: Cutscene and level script engine (`u.java`).

### v -> MenuUI (previously ScreenRenderer)
1596-line menu and screen controller (main menu, options, level select, pause menu, credits, loading progress).
Role: Menu and screen UI controller (`v.java`).

### w -> WallSpriteData (previously mislabeled MarkerEmpty)
Fields: `short[] a, b; int c..k;`
Role: 3D wall/mesh/object data record stored in `f.h[]`.

### x -> AudioPlayer
Constructor: `x(r r2)`; methods include audio file handling (`mp3`, `wav`, `amr`, `mid` extensions), `run()` method for background thread
Role: Audio player / sound manager that loads and plays sound effects and music from resources (used by GameState)

### y -> UnitAnimation (previously PlayerUnitUtils)
Keyframe animation state machine (`a`, `b`, `c`, `d`, `e`) using `a[][]` frame sequence tables and `b[][]` `{count, offset}` descriptors for entity types `O = 0..4`.
Role: Character/enemy/turret keyframe animation controller (`UnitAnimation` in `src/unit_animation.h/.cpp`).

---

## Port Progress (PS Vita)
- [x] Stage 1: J2ME class inventory (`decompiled/*.java`) and unpacked JAR resources (`resources/unpacked/`)
- [x] Stage 2: Vita platform layer (`src_vita/`: display via `SceDisplay`, input via `SceCtrl`, audio/storage via `SceAudio`/`SceIo`, `build.ps1`) and compiling `clone3d.vpk` skeleton (`build/clone3d.vpk`, 392,153 bytes)
- [x] Stage 3: PNG/asset/save/audio foundation (`src/resource_manager.*` from `o.java`, `src/audio.*` from `x.java` + `SceAudio`, `third_party/stb`, VPK data packing -> `build/clone3d.vpk`, 1,330,178 bytes)
- [x] Stage 4: Translate 3D engine & game classes into `src/` (1 class/module at a time; stub `d`, `a`, `t`, `i`, `k`):
  - [x] `c`, `e`, `h`, `j` (data), `p`, `s`, `w` -> `src/scene_types.h`
  - [x] `n` (`BitmapFont`) -> `src/bitmap_font.h/.cpp`
  - [x] `j` (clipping math) -> `src/portal_clipper.h/.cpp`
  - [x] `g` (trig/transforms/physics/raycast) -> `src/collision_physics.h/.cpp` + `src/world_state.h/.cpp`
  - [x] `l` (software 3D rasterizer) -> `src/rasterizer.h/.cpp`
  - [x] `y` (unit keyframe animation) -> `src/unit_animation.h/.cpp`
  - [x] `q` (unit AI, line-of-sight, and door controller) -> `src/unit_ai.h/.cpp`
  - [x] `m` (`TranslucentOverlay`) -> `Surface::fillRectTranslucent` in `src/gfx.h/.cpp`
  - [x] `f` (level/BIP texture/mesh/unit loaders) -> `src/level_loader.h/.cpp`
  - [x] `f` (3D portal traversal, scene renderer, weapon RLE blitter) -> `src/scene_renderer.h/.cpp`
  - [x] `f` (combat projectile/weapon firing, pickups) -> `src/combat_world.h/.cpp`
  - [x] `f` (level triggers, doors, lifts, progression, camera & controls) -> `src/level_mechanics.h/.cpp`
  - [x] `u` (`CutsceneEngine`, scripted cutscenes `s1`–`s12`) -> `src/cutscene_engine.h/.cpp`
  - [x] `b` (`InvadersMinigame`, Space Invaders easter-egg arcade) -> `src/invaders_minigame.h/.cpp`
  - [x] `v`, `o` (`MenuUI`, localization tables `tm/tg/hh/ab/he`, save system, HUD) -> `src/menu_ui.h/.cpp`
  - [x] `r`, `NET_Lizard` (full game loop, splash/intro, end-to-end PS Vita controls, stub `a`/`t`/`d`/`i`/`k`) -> `src/engine.h/.cpp`, `src_vita/input_vita.cpp`
- [ ] Stage 5: Real PS Vita hardware / Vita3K runtime playtest & polish (visual verification, audio/analog tuning, edge-case bugfixes)

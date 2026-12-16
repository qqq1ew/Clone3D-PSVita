# Project: Native PS Vita Port of "Clone 3D" (Net Lizard, J2ME -> C++)

## CRITICAL ENVIRONMENT & TOOL RULES (READ FIRST)
- **Operating System**: You are running on **Windows 11 (PowerShell)** inside `D:\Vita Project`.
- **STRICTLY FORBIDDEN COMMANDS**: NEVER use Linux/Unix shell syntax (`ls`, `mkdir -p`, `cat`, `find`, `grep`, `rm -rf`, `2>/dev/null`). They fail in PowerShell.
- **Native Tools Only**: For file discovery, reading, and editing, ALWAYS use OpenCode built-in tools (`glob`, `read`, `write`, `edit`, `grep`) with **relative project paths** (e.g., `src_vita/main.cpp`). The `write` tool automatically creates parent directories — NEVER call `mkdir`.
- **Context Budget (32768 Tokens Max)**:
  - NEVER call `read` on more than 2 files in a single turn.
  - NEVER read entire large Java files (`>150` lines). Always use `offset` and `limit: 120` to read files in chunks.

## Target Hardware & Directory Layout
- **Target**: PlayStation Vita (ARMv7 Cortex-A9, 960x544 screen, VitaSDK at `C:\vitasdk`).
- `decompiled/`: Original decompiled J2ME Java sources (`a.java`–`y.java`, `NET_Lizard.java`). Read-only reference.
- `resources/unpacked/`: Extracted JAR assets (levels, textures, sounds, `MANIFEST.MF`).
- `refs/Ratchet-ClankCloneVITA-main/`: Reference Vita port (`vita2d`, `SceCtrl`, `SDL2_mixer`, `CMakeLists.txt`, `make_vita_sce_sys.py`).
- `refs/GoW-Betrayal-PSVita-master/`: Reference Vita port (software framebuffer, `Makefile`, `sceAudioOut`).
- `src/`: Portable C++17 game core translated from `decompiled/`.
- `src_vita/`: PS Vita platform layer (`main.cpp`, display, input, audio, file I/O on `ux0:data/Clone3D/`).

## Porting & Deobfuscation Rules
1. **No JVM & Fixed-Point Accuracy**:
   - Translate Java bytecode into clean C++17 without GC overhead. Replace Java arrays with `std::vector` or fixed buffers; replace `DataInputStream` with a lightweight `BinaryReader`.
   - **Critical Java Math**: Java `byte` is signed (`int8_t`). Java unsigned right shift (`x >>> n`) MUST be translated as `static_cast<uint32_t>(x) >> n`. Preserve exact fixed-point shifts (`>> 16`, `>> 18`, `>> 22`, `>> 24`) used in `g.java`, `j.java`, and `l.java`.
2. **Deobfuscation**: Rename obfuscated Net Lizard identifiers (`a`, `b`, `c`, `field_...`) into clear `camelCase` names based on usage. Add brief comments mapping each C++ class/method back to its original Java class/method name.
3. **J2ME to VitaSDK Mapping**:
   - `MIDlet` (`NET_Lizard.java`) -> `src_vita/main.cpp` main loop (`refs/Ratchet-ClankCloneVITA-main/src_vita/main.cpp`).
   - `Canvas` / `Graphics` / `drawRGB` -> Software ARGB8888 framebuffer uploaded to `vita2d_texture` and scaled to 960x544 (`refs/Ratchet-ClankCloneVITA-main/src_vita/display_vita.cpp`).
   - `keyPressed` / `keyRepeated` -> `SceCtrl` polling in `src_vita/input_vita.cpp` (D-pad/Left Stick = move, Right Stick/L/R = turn/strafe, Cross = fire/action).
   - `RecordStore` (`d.java`) -> Binary save files in `ux0:data/Clone3D/saves/`.
   - `Manager.createPlayer` (`x.java`) -> `SDL2_mixer` or `sceAudioOut` (`refs/Ratchet-ClankCloneVITA-main/src_vita/platform_vita.cpp`).
   - Bluetooth (`a.java`, `t.java`) -> Stub out cleanly (not needed on PS Vita).

## Workflow Protocol
- Before writing C++ code for a module, inspect the matching implementation in `refs/Ratchet-ClankCloneVITA-main/` or `refs/GoW-Betrayal-PSVita-master/`.
- Work strictly one class/module at a time. Update `PROGRESS.md` after each completed module so context can be compacted via `/compact`.

## Build & Verification (Native Windows VitaSDK)
- **Toolchain**: `C:\vitasdk\bin` (`arm-vita-eabi-g++.exe`, `vita-elf-create.exe`, `vita-mksfoex.exe`, `vita-pack-vpk.exe`).
- **Build Execution**: Maintain a `build.ps1` script in the project root (based on flags/libs from `refs/GoW-Betrayal-PSVita-master/Makefile` and `refs/Ratchet-ClankCloneVITA-main/CMakeLists.txt`) or use `cmake` if available in `PATH`.
- **Mandatory Check**: After creating or editing any `.cpp`/`.h` file, run the build script via PowerShell and fix all compiler/linker errors before finishing the turn.

## Session Logging Rule (MANDATORY)
- Before finishing ANY turn where files were created, edited, or analyzed, append a structured entry to `DEVLOG.md` using this exact format:
  `### [Stage / Step] - <Task Title>`
  `- **Action**: Summary of work performed`
  `- **Files**: Exact relative paths of all created/modified files`
  `- **Build Status**: Compiled OK / Errors fixed / Not compiled yet`
  `- **Next Step**: What should be done next`

# Clone 3D — Native PS Vita Port / Нативный порт для PS Vita

Native C++17 port of **Clone 3D** (Net Lizard, J2ME) for **PlayStation Vita** (960x544, 16:9 widescreen, twin-stick controls, MIDI synth, and online multiplayer).

Нативный порт **Clone 3D** (Net Lizard, J2ME) на C++17 для **PlayStation Vita** (960x544, широкий экран 16:9, управление двумя стиками, MIDI-синтезатор и сетевой мультиплеер).

---

## Features / Возможности
- **Native 16:9 Widescreen / Широкий экран 16:9**: `564x320` software framebuffer scaled to `960x544` without stretching.
- **PS Vita Controls / Управление**: Left Stick / D-Pad to move, Right Stick to look, Cross to fire/action, Touch support in menus / Левый стик / крестовина — движение, правый стик — обзор, Крест — стрельба/действие, сенсор в меню.
- **Audio / Звук**: Built-in MIDI synthesizer + sound effects / Встроенный MIDI-синтезатор и звуковые эффекты.
- **No Copyrighted Assets / Без авторских ресурсов**: Auto-unpacks the original `.jar` from `ux0:data/Clone3D/` / Автораспаковка оригинального `.jar` из `ux0:data/Clone3D/`.
- **Localization / Локализация**: Built-in `EN` and `RU`, plus custom `.txt` language mods in `ux0:data/Clone3D/lang/` (`KEY=VALUE`, UTF-8) / Встроенные `EN` и `RU`, а также поддержка пользовательских `.txt`-переводов.
- **Online Multiplayer / Мультиплеер**: Room ID, optional password, 2-slot lobby, built-in on-screen keypad, and `PING` / Номер комнаты, пароль, лобби на 2 слота, экранная клавиатура и `PING`.

---

## Setup on PS Vita / Vita3K (Установка)
1. Install `clone3d.vpk` / Установите `clone3d.vpk`.
2. Place the original `Clone 3D` `.jar` file into `ux0:data/Clone3D/` / Поместите оригинальный `.jar` файл игры в `ux0:data/Clone3D/`.
3. *(Optional)* Add custom language `.txt` files into `ux0:data/Clone3D/lang/` / *(Опционально)* Добавьте `.txt` файлы перевода в `ux0:data/Clone3D/lang/`.

---

## Building / Сборка

### PS Vita (`clone3d.vpk`)
Requires [VitaSDK](https://vitasdk.org/) at `C:\vitasdk`:
```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

### Relay Server (`vitaport_relay`)
The relay server for online multiplayer is hosted in a separate repository / Сервер для мультиплеера находится в отдельном репозитории:
👉 https://github.com/qqq1ew/VitaPort-Relay

## 🤖 Development & AI Transparency

All source code in this repository was generated with the assistance of multiple AI models. My role as the repository author is to define the tasks and requirements, assemble the implementation, and test the result on real PS Vita hardware.

## Libraries and licenses

| Library / component | Licence | Usage |
|---|---|---|
| [VitaSDK](https://vitasdk.org/) | See the VitaSDK licence and the licences of its individual components | PS Vita compiler toolchain and system headers/stubs |
| PS Vita system libraries (`SceDisplay`, `SceGxm`, `SceCtrl`, `SceTouch`, `SceAudio`, `SceNet`, and others) | Sony/proprietary software licences; used through VitaSDK | Native Vita graphics, input, audio, networking, and system services |
| `stb_image` | Public Domain / MIT (dual-licensed) | Referenced image-loading dependency |
| vitaGL/FluxGL | Not used | This port uses VitaSDK/SceGxm directly |
| SDL2 | Not used | This port does not depend on SDL2 |

The project does not include vitaGL, FluxGL, or SDL2. Third-party components retain their own licences.

## Assets and copyright

This repository does not include extracted or redistributed copyrighted game assets. The original `Clone 3D` / Net Lizard JAR is required: use a file obtained from a **legally licensed copy** of the game and place it at `ux0:data/Clone3D/`. The JAR is loaded and unpacked at runtime; it is not distributed by this repository.

## Licence

The project source is licensed under the GNU General Public License v3.0 or later. See [LICENSE](LICENSE).

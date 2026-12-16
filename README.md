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
Cross-platform C++17 TCP relay server with UPnP IGD support and multi-slot rooms (`2..16` slots).

**Windows (MinGW-w64):**
```powershell
g++ -std=c++17 -O2 -Wall -Wextra server/main.cpp -o build/vitaport_relay.exe -lws2_32 -static
```

**Linux:**
```bash
g++ -std=c++17 -O2 -Wall -Wextra server/main.cpp -o vitaport_relay
```

Run on default port `7777` or specify a custom port / Запуск на порту `7777` или другом:
```bash
./vitaport_relay 8888
```

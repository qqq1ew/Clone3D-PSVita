# VitaPort Universal Relay Server (Windows & Linux)

Лёгкий TCP-сервер с авто-пробросом порта через **UPnP** для мультиплеера Clone 3D и будущих портов J2ME-игр на PS Vita / Vita3K.

## Сборка

### Windows (MinGW / g++):
```powershell
g++ -std=c++17 -O2 main.cpp -lws2_32 -o vitaport_relay.exe
```

### Linux (GCC / Clang):
```bash
g++ -std=c++17 -O2 main.cpp -o vitaport_relay
```

## Запуск
```bash
./vitaport_relay 7777
```
По умолчанию слушает порт **7777** (TCP) и пытается автоматически открыть его на роутере через UPnP.
На PS Vita / Vita3K в `ux0:data/Clone3D/server.txt` укажите `IP:7777` (или введите в меню игры).

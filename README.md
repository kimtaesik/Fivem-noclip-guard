# kimtaesik_noclip_guard (C++ movement gate)

This is a lightweight local C++ service used by `KIMTAESIK_AC` as a second gate
for high-suspicion NoClip / movement-fly decisions.

It listens on:
- `127.0.0.1:31892`

Endpoints:
- `GET /health`
- `GET /score?...` (numeric query parameters)

## Build (Windows, CMake)

```powershell
cd cpp_noclip_guard
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Binary output (typical):
- `cpp_noclip_guard/build/Release/kimtaesik_noclip_guard.exe`

## Run

```powershell
./build/Release/kimtaesik_noclip_guard.exe
```

Keep it running on the same host as FXServer.

## Enable from Lua config

In `shared/config.lua`:

```lua
Config.NoClip.cpp.enabled = true
Config.NoClip.cpp.endpoint = 'http://127.0.0.1:31892/score'
```

If service is down:
- `failOpen = true`: falls back to Lua gate
- `failOpen = false`: suppresses hard action when C++ verdict missing

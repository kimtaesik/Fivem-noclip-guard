# kimtaesik_noclip_guard (C++ movement gate)

이 프로그램은 KIMTAESIK_AC에서 2차 보안 게이트로 사용하는 경량 로컬 C++ 소스코드입니다.
고의적 NoClip(노클립) 또는 비정상 공중 이동과 같은 고위험 움직임을 추가로 판별하기 위한 목적입니다.

It listens on:
- `127.0.0.1:31892`

Endpoints:
- `GET /health` -> 통신 상태 확인
- `GET /score?...` (점수형 판별 , 점수를 매겨 조치사항을 정함)

## 빌드 (Windows, CMake)

```powershell
cd cpp_noclip_guard
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Binary output (typical):
- `cpp_noclip_guard/build/Release/kimtaesik_noclip_guard.exe`

## 동작 방

```powershell
./build/Release/kimtaesik_noclip_guard.exe
```

FXServer가 실행되는 동일한 서버에서 계속 실행 상태를 유지해야 합니다.

## Enable from Lua config

In `shared/config.lua`:

```lua
Config.NoClip.cpp.enabled = true
Config.NoClip.cpp.endpoint = 'http://127.0.0.1:31892/score'
```

If service is down:
- `failOpen = true`: falls back to Lua gate
- `failOpen = false`: suppresses hard action when C++ verdict missing

# Release build info — LuaAPI 0.3.0

| Property | Value |
|---|---|
| Version | `0.3.0` (single source: `project(LuaAPI VERSION 0.3.0)` in `CMakeLists.txt`) |
| Tag | `v0.3.0` (annotated, local) |
| Target | `gamemd.exe` — Yuri's Revenge 1.001, Win32 x86, MSVC, static `/MT` |
| Build | `cmake -S . -B build -A Win32` + `cmake --build build --config Release` |

## Release binary

| File | SHA-256 |
|---|---|
| `LuaAPI.dll` | `879A01CE649BAAD14C125E70C4C302AB332CAF7905A748745C891BB73BBA95BE` |

`Engine.version` in this build prints `0.3.0`.

## Notes

- Fog-of-war bindings, the `DynamicFow` namespace and the `dynamic_fow`
  mod are removed (engine/Ares/Phobos territory).
- Includes `unit:ChronoWarpTo(x, y)` and `unit:ForceHarvestAt(x, y)`
  ported from the `feature/yrpp-bindings` (0.4.0) branch, plus the
  `harvester_return` enforcement hook on `UnitClass::Mission_Harvest`
  (`0x73E5E0`). See `PROJECT/CHANGELOG.md` [0.3.0].
- Submodules are at the commits recorded in the superproject
  (`git submodule status` must show no `+` prefix).
- Do not commit generated binaries (`*.dll`, `*.exe`, `build/` are
  gitignored); this file records the released DLL hash only.

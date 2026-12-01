# Yuris Echo custom launcher

A 32-bit Windows launcher for the existing `Yuris-Echo` setup. It does **not** use `LMM.exe`, does **not** launch `gamemd-spawn.exe`, does **not** launch `RA2MD.exe`, and does **not** use `CnCNet-Spawner.dll`. It launches `gamemd.exe` itself.

## Build

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release
```

Output:

```text
build\Release\YurisEchoLauncher.exe
```

## Run

```powershell
.\build\Release\YurisEchoLauncher.exe --game 'D:\Games\Red Alert 2 LuaAPI'
```

Defaults:

- game executable: `gamemd.exe` in `--game`, launched directly with `CreateProcessW`;
- **no `RA2MD.exe` patch stub** — `gamemd.exe` itself is started, not `ra2md.exe`; `gamemd-spawn.exe` is never used;
- injected DLL: `LuaAPI.dll` in the game directory;
- no `Syringe`, no `Ares`, no `Phobos`, no `CnCNet-Spawner`, no `-SPAWN`, no `-i=LuaAPI.dll`;
- the injection target and waited process are `gamemd.exe`;
- `LuaAPI.dll` is injected once with `CreateRemoteThread` + `LoadLibraryW`.

Options:

```text
--game <dir>       game directory
--dll <path>       LuaAPI.dll path, default <game>\LuaAPI.dll
--no-inject        do not inject LuaAPI.dll
--no-wait          return after injection instead of waiting for gamemd.exe to exit
```

## Verification performed

Built with MSVC 2022 Win32 Release. Runtime check on `D:\Games\Red Alert 2 LuaAPI` used original `gamemd.exe` 1.001, no `gamemd-spawn.exe`, no `Syringe`, no `CnCNet-Spawner`, no `Ares`, no `Phobos`, and no `LMM.exe`. Fresh `LuaAPI.log` contained:

```text
Signature OK for MainLoop @ 0x0055D360
MH_CreateHook(MainLoop @ 0x55d360) -> MH_OK (0)
MH_EnableHook(MainLoop) -> MH_OK (0)
Signature OK for LoadString @ 0x00734E60
MH_CreateHook(StringTable::LoadString @ 0x734e60) -> MH_OK (0)
MH_EnableHook(StringTable::LoadString) -> MH_OK (0)
MainLoop hook fired! (first execution)
[script] [LuaAPI] Universal ModLoader Online!
Lua engine initialized on game thread, script executed
```

No `C00000FD`, `C0000005`, or `MH_ERROR` was produced in that run. No active `Yuris-Echo` mod was enabled in this verification.

> **Note (2026-12-01):** the historical verification above predates the current
> code. The launcher was then changed to start `gamemd.exe` **directly** with
> `CreateProcessW`, **without** the `RA2MD.exe` patch stub (`--stub` removed;
> `gamemd-spawn.exe` remains refused; injection target is still `gamemd.exe`).
> The current implementation is **built** successfully (MSVC Win32 Release) but
> was **not re-verified in a live game** after this change; `RA2MD.exe` is not
> read, launched, or modified.

# Troubleshooting Guide

> **Last updated:** 2026-12-06
> **Target:** Mod developers using LuaAPI 0.3.0

## Overview

This guide covers the most common issues encountered when developing or
running LuaAPI mods, along with step-by-step solutions.

## 1. Injector / Loading Issues

### Symptom: Game crashes on startup or mod does not load.

**Possible causes & solutions:**

- **Wrong injection method:** use the shipped `injector.exe` (press
  **Launch**), or start the game normally and let the injector attach. It
  resolves the live process (`gamemd.exe`, or `gamemd-spawn.exe` under
  CnCNet). Syringe/CnCNet are compatibility environments, not the primary
  injector.
- **Missing dependencies:** none are required beyond the release archive.
  Lua 5.4 is embedded in `LuaAPI.dll` (static `/MT` build) — there is **no**
  separate `lua54.dll` to install.
- **Antivirus interference:** some AVs flag custom DLL injection. Add the
  game directory to the exclusion list.
- **Ares/Phobos/Syringe hook conflict:** a signature note in the log is
  diagnostic, not automatically a failure (see §8).

## 2. Mod Not Executing

### Symptom: Mod is in `scripts/mods/` but nothing happens in-game.

**Solutions:**

- **Check `active_mods.txt`:** the mod's folder name must be listed in
  `scripts/active_mods.txt` (one per line, `#` starts a comment).
- **Check `main.lua`:** a mod is `scripts/mods/<id>/main.lua` and must return
  a table. The loader (`scripts/init.lua`) does
  `require("mods.<id>.main")`; there is no per-mod `init.lua`.
- **Check for syntax errors:** a syntax error in `main.lua` or any required
  module prevents the mod from loading. Check `LuaAPI.log` for
  `[-] Failed to load mod` or `Update error`.

## 3. Reading `LuaAPI.log`

### Location

The log is written **next to `LuaAPI.dll`** (the game directory in a normal
install).

### Common log entries

- `[LuaAPI] Universal ModLoader Online!` — loader started.
- `[LuaAPI] [+] Mod active: '<name>'` — mod loaded.
- `[LuaAPI] [-] Failed to load mod: '<name>' (<error>)` — **critical**; the
  error usually names the file/line.
- `[LuaAPI] Mod '<name>' Update error: <error>` — runtime error in `Update`;
  other mods keep running.
- `[LuaAPI] Mod timing [<name>]: Avg … ms | Max … ms | Calls …` — per-mod cost.
- `MainLoop hook fired! (first execution)` — hook installed.
- `Match ended (return to menu): resetting Lua session` / `Scenario changed
  mid-session: resetting Lua session` / `Lua session reset: callbacks cleared,
  VM state reset` — normal `ResetSession` transitions.
- `OnTick error: …`, `OnScenarioStart error: …` — errors in engine callbacks.
- `MH_Initialize failed`, `luaL_newstate failed` — fatal startup problems.

## 4. Events Never Fire

`OnPreDamage` and `OnUnitDestroyed` are **not called** in 0.3.0 (no invocation
site / unreachable branch). This is expected, not a bug in your mod. Poll
`GetHealth()` / track IDs in `Update()` instead. See
[Event Model](EVENT_MODEL.md).

## 5. Multiplayer Desyncs

### Symptom: Game desyncs in multiplayer matches.

**Solutions:**

- **No non-deterministic functions:** do not use `os.time()`, `os.clock()`, or
  unseeded `math.random()` in `Update()`.
- **No file I/O during gameplay:** reading or writing files during `Update()`
  can differ between clients.
- **No host-only logic:** Lua runs on **every client** in lockstep. Do not
  branch on local-only state; make sure every client reaches the same orders.

## 6. API Returns `nil` or Errors

### Symptom: a method returns `nil` or an unexpected value.

**Solutions:**

- **Check object validity:** `if unit and unit:IsAlive() then ... end`
  (`IsAlive()` is a point-in-time check).
- **Check the return contract:** for example, `unit:GetHealth()` returns `0`
  on validation failure, not `nil`; some getters return `nil` by design.
- **Check API tier:** verify the function is not Blocked or Removed. See
  [Stability Tiers](STABILITY_TIERS.md).
- **Check argument types:** namespace functions are called with a dot
  (`World.GetUnits()`), userdata methods with a colon (`unit:MoveTo(x, y)`).

## 7. Crash or Stale Pointer

- Never keep a `Techno` userdata across frames: re-resolve it by `GetId()`
  from a fresh `World` scan.
- An object can be destroyed between `IsAlive()` and the next call.
- Collect `LuaAPI.log` and the crash address/module before reporting.

## 8. Ares / Phobos / Syringe / CnCNet

- The injector targets the live process: `gamemd.exe`, then
  `gamemd-spawn.exe`.
- If another extension already hooked a function, LuaAPI logs a signature
  note and chains through MinHook where possible.
- CnCNet play works in practice, but active CnCNet development is paused.

## 9. Savegames

Loading a savegame does **not** fire `OnScenarioStart` and does **not** reset
the Lua VM. Use a frame-backwards guard and rebuild your state. See
[Lifecycle](LIFECYCLE.md).

## 10. "Mod not found in active_mods.txt"

### Symptom: Error message in log or console.

**Solution:**

- Open `scripts/active_mods.txt`.
- Ensure the exact folder name of your mod is listed on its own line.
- Remove trailing spaces or invisible characters from the line.

## Still Stuck?

1. Search existing
   [GitHub Issues](https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2/issues)
   for similar problems.
2. Open a new issue with:
   - your `LuaAPI.log` (or the relevant error snippet);
   - the LuaAPI version (e.g., `v0.3.0`);
   - a minimal, reproducible example of the code causing the issue.

## Related Documentation

- [API Reference](../API.md)
- [Stability Tiers](STABILITY_TIERS.md)
- [Event Model](EVENT_MODEL.md)
- [Lifecycle](LIFECYCLE.md)

# Lifecycle & Savegame Behavior in LuaAPI 0.3.0

> **Last updated:** 2026-12-06
> **Status:** Accurate for 0.3.0 (commit `87aaad8`)

## Overview

LuaAPI 0.3.0 manages the Lua Virtual Machine (VM) on a **per-match** basis.
This document explains the lifecycle of the VM, how it handles scenario
changes, savegames, and multiplayer determinism.

The VM is created lazily on the first in-match frame, torn down by
`ResetSession()` when a match ends or the scenario changes, and recreated on
the next in-match frame.

## Session Lifecycle

### 1. Match Start

- On the first in-match frame, `OnGameFrame()` sees that `g_L` is null and
  calls `CreateEngine()`.
- The Lua VM is created (`luaL_newstate`) and core bindings are registered
  (`RegisterTechnoBindings`, `RegisterHouseBindings`, …).
- `init.lua` is executed (`RunInitScript`), loading the mods listed in
  `scripts/active_mods.txt`.
- `OnScenarioStart()` is called at logical frame 1.

Source: `src/lua_engine.cpp:1241-1254` (lazy creation), `:1123-1177`
(`OnScenarioStart`).

### 2. During Match

- `Update(frame)` is called every logical frame (once per
  `Unsorted::CurrentFrame` change).
- The VM state (global variables, loaded modules) persists in memory for the
  whole match.
- **Warning:** keep file I/O out of the simulation frame. It is available
  (`luaL_openlibs`), but reading or writing different data on different
  clients breaks determinism.

### 3. Match End / Scenario Change (`ResetSession`)

When the player exits to the main menu or the scenario pointer changes,
`Hooked_MainLoop` calls `ResetSession()` (`src/lua_engine.cpp:243-255`).

`ResetSession()` performs, in order (`src/lua_engine.cpp:1311-1366`):

1. Clears the registered callback references (`OnPreDamage`,
   `OnScenarioStart`, `OnUnitDestroyed`).
2. Clears forced-harvester state, key-press state and debug input.
3. Clears the House cache (`ClearHouseCache`).
4. Closes the Lua VM (`lua_close(g_L)`).
5. Sets the global Lua state pointer to `nullptr` (`g_L = nullptr`).
6. Marks the script as not ready (`g_scriptReady = false`).

On the next in-match frame the VM is recreated from scratch and `init.lua` is
re-run.

**Key takeaway:** global Lua state **does not persist** across matches.
`std::call_once` is no longer used for Lua initialization.

| Event | What happens |
|---|---|
| First in-match frame | `CreateEngine()` + `RunInitScript()` (`src/lua_engine.cpp:1241-1254`) |
| Match ends (return to menu) | `ResetSession()` (`src/lua_engine.cpp:249-251`) |
| Scenario pointer changes mid-session | `ResetSession()` (`src/lua_engine.cpp:252-255`) |
| Savegame load | No `ResetSession`, no `OnScenarioStart`; frame counter may go backwards |
| Frame counter restarts | MainLoop resyncs its last-frame value; native state is not reset by this alone (`src/lua_engine.cpp:278-280`) |

```text
Main menu
   │ start match
   ▼
First in-match frame ──► CreateEngine + init.lua
   │                         │
   │                         ▼
   │                   Update(frame) every logical frame
   │
   ├─ scenario changes ──► ResetSession ──► next frame recreates VM
   └─ return to menu ────► ResetSession ──► next match recreates VM
```

## Savegame Behavior

- **Loading a savegame does NOT call `ResetSession` and does NOT re-run
  `init.lua`.** The VM keeps running with the state it had before the load.
- `OnScenarioStart()` does **not** fire on savegame load.
- The frame counter can go backwards. The MainLoop resyncs its own comparison,
  but native Lua state is not reset by that alone.
- **Implication:** your mod must be able to reconstruct its state from the
  current game world (for example by scanning `World.GetAllUnits()`) rather
  than relying on Lua variables saved before the load.
- **Best practice:** keep a frame-backwards guard and rebuild your tracking
  tables on the first `Update()` after `frame < lastFrame`.

### What mods must reset themselves

- ID-keyed unit/target tables and cached userdata.
- Cooldown/`orderedFrame` memories and HUD throttles.
- Anything initialized in `OnScenarioStart()` (it will not run again on load).

## Multiplayer Determinism

- **Rule #1:** Lua callbacks run on **every client**, gated to one execution
  per logical frame. This is lockstep, not host-only execution.
- **Rule #2:** Do **not** use `os.time()`, `os.clock()` or unseeded
  `math.random()` in gameplay decisions. They can differ per client.
- **Rule #3:** If your mod needs random behavior, use your own deterministic
  PRNG seeded with a fixed value (or a shared scenario value).
- **Rule #4:** Change engine state through the provided API methods. They are
  deterministic engine calls, but there is **no order lease**: vanilla AI can
  re-issue orders.

## Common Pitfalls

| Pitfall | Consequence | Solution |
|---|---|---|
| Storing unit references in tables across frames | Dangling pointers / crashes | Re-resolve units by `GetId()` from a fresh `World` scan each frame |
| Assuming a savegame load resets state | Stale tables / wrong behavior | Frame-backwards guard + rebuild tables |
| Using `math.random()` / `os.time()` in `Update()` | Multiplayer desync | Deterministic PRNG / logical frames |
| Assuming `OnPreDamage` will fire | Logic never executes | Poll `GetHealth()` in `Update()` (see [Event Model](EVENT_MODEL.md)) |
| Assuming callbacks run only on the host | Wrong design assumption | Assume every client runs them in lockstep |

## Related Documentation

- [Event Model](EVENT_MODEL.md) — which callbacks are actually called
- [API Reference](../API.md) — full list of safe API methods
- [Migration Guide](MIGRATION_0.2_to_0.3.md#lifecycle-changes) — changes from 0.2.x

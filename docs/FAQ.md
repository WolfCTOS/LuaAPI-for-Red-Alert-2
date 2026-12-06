# Frequently Asked Questions (FAQ)

> **Last updated:** 2026-12-06
> **Target:** Mod developers using LuaAPI 0.3.0

## General

### Q: Why are there no setter methods (e.g., `SetHealth`, `SetAmmo`, `SetCredits`)?

**A:** 0.3.0 focuses on the **see + decide + command** identity. The removed
setters either duplicated mechanics Ares/Phobos already provide or had no
consumer. Reading (`Get*` / `Is*`) stays; for changes use commands
(`MoveTo`, `Attack`, `HarvestAt`, `Sell`) or the remaining writes
(`house:SpawnUnit`, `Sell`, `house:AddCredits`).

### Q: Why doesn't `OnPreDamage` or `OnUnitDestroyed` work?

**A:** They are not invoked in the current build: `OnPreDamage` is collected
but has no invocation site, and `OnUnitDestroyed`'s dispatch branch is
unreachable.

**Workaround:** poll in `Update()`. For damage, track `unit:GetHealth()`
between frames. For destruction, track `unit:IsAlive()` or check whether the
unit ID disappears from `World.GetAllUnits()`. See the
[Event Model](EVENT_MODEL.md) for detailed examples.

### Q: Why is there no Fog of War (Shroud) API?

**A:** Fog is engine/Ares/Phobos territory. Fog bindings existed in earlier
builds and were removed in 0.3.0. If your mod needs fog manipulation, use Ares
or Phobos, which handle it at a lower level.

### Q: Why does the Lua VM reset between matches?

**A:** `ResetSession()` is called when returning to the main menu or changing
scenarios. It clears callback references and the House cache, then closes the
VM (`lua_close`). The next match starts with a fresh VM and re-runs
`init.lua`. Do not rely on global Lua variables persisting across matches.
Note: loading a savegame does **not** reset the VM (see
[Lifecycle](LIFECYCLE.md)).

### Q: Why do my orders get overwritten?

**A:** There is no order lease in 0.3.0. Vanilla AI can re-issue orders to the
same units. Re-assert your order in `Update()` if the mission or target
changed (read `GetMission()` / `GetTarget()`).

### Q: Can I spawn infantry or buildings?

**A:** `house:SpawnUnit` creates **units** only (`UnitTypeClass`). There is no
infantry or building spawn binding in 0.3.0.

### Q: Why are there several version numbers (`v1.0.0`, `v1.1.0`, `v2.0.0`, `0.3.0`)?

**A:** They are historical labels from earlier version schemes. `0.3.0` is the
current release line; see `BUILD_INFO.md` and `PROJECT/CHANGELOG.md`.

### Q: Is CnCNet supported?

**A:** CnCNet play works in practice, but active CnCNet development is paused.
Singleplayer and Skirmish are the primary targets. Under CnCNet the game may
run as `gamemd-spawn.exe`; the injector resolves the live process.

### Q: How do I report a bug or get help?

**A:** Open a GitHub Issue with your `LuaAPI.log`, the LuaAPI version and a
minimal reproducible example. See [Troubleshooting](TROUBLESHOOTING.md).

## Multiplayer & Performance

### Q: How do I prevent multiplayer desyncs?

**A:** Follow these rules in your `Update()` loop:

1. **No non-deterministic functions:** do not use `os.time()`, `os.clock()`, or
   unseeded `math.random()`.
2. **No file I/O during gameplay:** reading or writing files can cause timing
   differences between clients.
3. **Lockstep execution:** Lua callbacks run on *every* client in lockstep.
   Any state-changing command must be deterministic and yield the same result
   on all machines.

### Q: My mod is causing FPS drops. How do I optimize it?

**A:**

- Avoid iterating over `World.GetAllUnits()` every frame if possible. Cache
  results or use `World.GetUnitsInRadius()` for localized checks.
- Minimize `Engine.PrintMessage()` in tight loops: every message is shown and
  logged.
- Gate heavy logic on cheap conditions (for example, only scan when the player
  owns the relevant units).
- Measure with the `[LuaAPI] Mod timing [<name>]: Avg … ms | Max … ms` lines in
  `LuaAPI.log` and with `BENCHMARK.md`.

## Mod Management

### Q: My mod is in `scripts/mods/` but nothing happens. Why?

**A:**

1. Ensure the mod's folder name is listed in `scripts/active_mods.txt`.
2. Ensure your mod has a valid `main.lua` that returns a table.
3. Check `LuaAPI.log` (next to `LuaAPI.dll`) for loading failures or syntax
   errors.

### Q: Can I use LuaAPI alongside Ares or Phobos?

**A:** Yes, coexistence is supported and has been tested. LuaAPI handles
high-level behavioral logic, while Ares/Phobos handle low-level engine
extensions. If both hook the same function, LuaAPI logs a signature note and
chains through MinHook where possible; treat a mismatch as a compatibility
condition to investigate, not an automatic failure.

## Related Documentation

- [Migration Guide](MIGRATION_0.2_to_0.3.md) — upgrading from older versions
- [Event Model](EVENT_MODEL.md) — detailed explanation of callbacks
- [Troubleshooting](TROUBLESHOOTING.md) — step-by-step fixes for common errors
- [Stability Tiers](STABILITY_TIERS.md) — what is safe to use

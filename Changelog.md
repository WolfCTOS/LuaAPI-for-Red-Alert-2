# Changelog — LuaAPI 0.3.0-rc1

Baseline: `0.2.0` = `1c8cb04` (the commit that set the version strings to `0.2.0`).
Scope: `git diff 1c8cb04..HEAD`. Public API names were taken from the function tables in
`src/bindings_*.cpp` — `kHouseMethods`, `kTechnoMethods`,
`kProductionFunctions` — and from the `lua_setfield(L, -2, "Name")`
registrations, comparing `1c8cb04` with the release candidate. Only entries
with a basis in that diff are listed.

## Added

- `Engine.SetVeterancyBar(enabled)`, `Engine.GetVeterancyBar()`,
  `Engine.SetVeterancyBarMode(mode)`, `Engine.GetVeterancyBarMode()` —
  commit `55dde75` (implementation), `f96c857` (registration). Draw-only,
  client-local per-unit progress bar; four modes of visibility.
  **Registered, not verified in game.**
- `Engine.SetVeterancyXpPopups(enabled)`, `Engine.GetVeterancyXpPopups()` —
  commit `55dde75`, `f96c857`. `+N XP` labels above own units.
  **Registered, not verified in game.**
- `Engine.SetParticipationXp(enabled)`, `Engine.GetParticipationXp()` —
  commit `55dde75`, `f96c857`. Damage-share XP for every attacker except the
  last hitter. **Registered, not verified in game.**
- `Engine.SetCellLabel(x, y, text [, color [, dy]])`,
  `Engine.ClearCellLabel(x, y)`, `Engine.ClearCellLabels()`,
  `Engine.GetCellLabelCount()` — commit `55dde75`, `f96c857`. Draw-only text
  labels anchored to map cells (e.g. a crate countdown).
  **Registered, not verified in game.**
- `World.GetCrates()`, `World.RemoveCrate(x, y)` — commit `3c5ac3d`. Crates are
  `CellClass` overlays; the removal call refuses non-crate overlays.
  **Registered, not verified in game.**
- `unit:GetPassengerCount()`, `unit:GetPassengers()`,
  `unit:HealPassengers(amount)`, `unit:ChronoWarpTo(x, y)` — commit `3c5ac3d`.
  **Registered, not verified in game.**
- `house:SpawnInfantry(typeId, count, x, y)` — commit `a65015e`.
  **Registered, not verified in game.**
- `World.GetTechnoType(id)`, `World.GetCell(x, y)` — commit `0c11f1c`.
  Read-only snapshots; `nil` on invalid input. **Registered, not verified in game.**
- `house:GetSupers()`, `house:GetOwnedCount(typeId)`,
  `house:GetActiveCount(typeId)`, `house:GetProducedCount(typeId)` —
  commit `0c11f1c`. Read-only snapshots under SEH; unknown type id returns
  `nil`. **Registered, not verified in game.**
- Snapshot result tables gained new read-only fields (~43) returned by
  `house:GetSupers()`, `World.GetTechnoType(id)`, `World.GetCell(x, y)` and
  `World.GetCrates()` — e.g. `TypeID`, `TypeName`, `IsReady`, `RechargeTime`,
  `AnimStage`, `Passengers`, `OccupationFlags`, `RadLevel`, `Name`, `Cost`,
  `Speed`, `Sight`, `Strength`, `x`, `y` and casing variants. These are data
  fields, not new registrations; the full field list is in [API.md](API.md).

## Changed

- `Engine.version` and the in-game menu string: `0.2.0` → `0.3.0` —
  commit `75b493f`.
- Launcher (`LMM.exe`, no Lua API name): **Launch** now starts `gamemd.exe`
  through `Syringe.exe` with `-i=Ares.dll -i=Phobos.dll` and waits for the
  modules before injecting LuaAPI; **Inject** reports the `RA2MD.EXE` stub
  mismatch — commit `3d6149a`, `067d582`.
- `LuaAPI::MarkBounty` (internal C++ header, not a Lua binding): gained the
  optional `labelOrNull` argument — commit `3c5ac3d`.
- `unit:HasBomb()` / `unit:DisarmBomb()` (intermediate builds only): added at
  `3c5ac3d`, removed at `0c11f1c`. Both are absent at `1c8cb04` (0.2.0) and at
  the release candidate, so this is **not** a breaking change for anyone
  upgrading from 0.2.0; it only affects builds between those two commits.
- Documentation archive renamed `FSM/` → `Yuris-Echo/` — commit `453769d`,
  `4901f93`.

## Removed (Breaking)

- None. No binding that existed in `kHouseMethods`, `kTechnoMethods` or
  `kProductionFunctions` at `1c8cb04` is absent in the release candidate.

## Fixed

- `7a4e6fc` — restored the missing `src/dynamic_fow_poc.h` and
  `src/fog_gap_probe.h/.cpp` so the worktree can build; no public API change.
- `067d582` — LMM mod-search field placed below the **Mods** title; launcher
  UI fix, no public API.
- `55dde75` — the `TechnoClass::DrawHealthBar` detour uses the two-argument
  signature in the shipped code. The earlier three-argument declaration is
  claimed in `PROJECT/CHANGELOG.md` to cause stack corruption and a crash after
  ~20 s, but there is no code-before/after pair (the module was added in one
  commit). **Status: UNVERIFIED (HYPOTHESIS)** — the failure mechanism is a
  documentation claim only, not confirmed by this diff or by runtime evidence.

## Internal

- `55dde75`, `f96c857`: three new modules installed and registered —
  `src/cell_labels.*`, `src/veterancy_bar.*`, `src/veterancy_xp.*`. Hooks:
  `CellClass::DrawOverlay` (`0x47F6A0`), `TechnoClass::DrawHealthBar`
  (`0x6F5190`), `BuildingClass::ReceiveDamage` (`0x442230`),
  `FootClass::ReceiveDamage` (`0x4D7330`). All per-session state is cleared on
  `ResetSession()`.
- `f96c857`: added the diagnostic startup line `[Startup] cwd=... moduleDir=...`
  and a `LuaAPI::LogGarrisonProbe()` call during the frame hook.
- `7a4e6fc`: `src/fog_gap_probe.*` and `src/dynamic_fow_poc.h` are opt-in
  diagnostic PoC code (`LUAAPI_DFOW_HOOKS=1`); no public API.
- `b1e5114`: `tools/test_mod_layout.py` regression test for the mods layout.
- Commit `7808ccc` — isolated test mod `mods/LuaAPI_030_Test/` with tests
  T01–T10 and its test plan/report.
- Commit `5a70385` — diagnostic-only `LOSE_PROBE` object census in `src/bindings_house.cpp`
  (`LoseProbeObj`, `LoseProbe_ReadHouseObjects`, `LoseProbe_LogHouseObjects`;
  POD buffer capped at 64 objects). It writes log lines only, no public API.

## Verification status

No fresh in-game verification was performed for this release candidate; the
human smoke check is still pending. Evidence grades below are honest, not
runtime-verified claims.

- `unit:GetPassengerCount()`, `unit:GetPassengers()`, `unit:HealPassengers(amount)`
  (tests T02–T04) — **not verified in game**: the passenger scenario is not
  created by the harness and is expected to stay INCONCLUSIVE in a normal match.
- T05 and T06 — **not implemented** in the harness. Since commit `35295e9`
  they report `NOT_IMPLEMENTED` in the log without a Lua error.
- `unit:ChronoWarpTo(x, y)` (test T07) — **not verified in game** if not
  completed; expected INCONCLUSIVE in a normal match without a chrono-capable
  unit.
- `house:SpawnInfantry(...)` (T01) and T08–T10 — no fresh in-game evidence in
  this release; see the human smoke report when available.
- Every function listed under **Added** is **registered, not verified in game**.

# Changelog — LuaAPI 0.3.0

Baseline: `0.2.0` = `1c8cb04` (the commit that set the version strings to `0.2.0`).
Scope: `git diff 1c8cb04..HEAD`. Public API names were taken from the function tables in
`src/bindings_*.cpp` — `kHouseMethods`, `kTechnoMethods`,
`kProductionFunctions` — and from the `lua_setfield(L, -2, "Name")`
registrations, comparing `1c8cb04` with this release. Only entries
with a basis in that diff are listed.

## 0.3.0 — BREAKING: API cleanup

`Engine.version` set to `0.3.0` for this cleanup release. 43 bindings removed: bounty (`MarkBounty`, `ClearBountyMark`, `ClearBountyMarks`, `SetBountyDrawMode`); barrel_pitch (10); veterancy_bar (6); veterancy_xp (2); cell_labels (4); radiation (11 World cell/RadSite bindings); crates (`GetCrates`, `RemoveCrate`); `AttachParticleSystem`; `AI.QueueUnit`; `Engine.__SmartAILose`; `Techno:Disable`.

Current API surface: **113 registered functions plus the `Engine.version` field**. Breaking change — all mods using the removed bindings must be rewritten or retired. Full current inventory: `PROJECT/BINDINGS_INVENTORY_AND_MOD_IDEAS.md`.

### Added (P0 — YRpp read-only introspection)

- `World.GetWeaponType(id)` → table | `nil` — read-only **vanilla** `WeaponTypeClass`
  snapshot (Damage, ROF, Range/RangeCells, MinimumRange, Burst, Speed,
  Projectile/Warhead IDs and a `Flags` subtable). Lookup uses
  `WeaponTypeClass::Find`, never `FindOrAllocate`. Grade: STATIC VERIFIED,
  UNVERIFIED LIVE.
- `World.GetWarheadType(id)` → table | `nil` — read-only **vanilla**
  `WarheadTypeClass` snapshot (Verses[1..11], InfDeath, CellSpread,
  Paralyzes, Shake values and a `Flags` subtable). Grade: STATIC VERIFIED,
  UNVERIFIED LIVE.
- `World.GetTechnoType(id)` extended with vanilla-only keys: `Armor`,
  `Weapons`/`EliteWeapons` (18 slots), `Prerequisite`, `OwnerFlags`,
  `RequiredHouses`, `ForbiddenHouses`, `Cloakable`, `Crusher`,
  `OmniCrusher`, `DetectDisguise`, `ResourceGatherer`, `OpenTopped`,
  `MovementZone`, `SpeedType`, `BuildTimeMultiplier`,
  `VeteranAbilities`/`EliteAbilities`. No new function name; backwards
  compatible.
- `World.GetTechnoType` weapon tables changed to return **only non-empty slots**
  plus `ValidWeaponCount` / `ValidEliteWeaponCount` (vanilla YR populates
  `Weapon1..Weapon17`; YRpp has 18 physical slots). Empty entries are not
  returned. These counters are not the Ares `WeaponCount` INI field.
- `World.GetWarheadType.Verses` documented as fractional multipliers
  (`1.0` = 100%, `2.0` = 200%, `0.01` = 1%); verified against
  `rulesmd.ini:27515` (`[HollowPoint] Verses=200%,...`) and native percent
  parsing (`CCINIClass::ReadDouble` × 0.01).
- All three bindings are documented as **vanilla YRpp values only**: Ares/Phobos
  ext data (Ares weapon slots >18 / extra prerequisites; Phobos
  `ExtraWarheads`, shields, `Crit.*`, `TransactMoney`) is not exposed.
  Duplication audit: `PROJECT/AUDIT_ARES_PHOBOS.md` — revised 2026-11-28:
  Ares 3.0p1 source is closed (UNKNOWN at source level); Phobos v0.5-alpha2
  **has** a public C ABI Interop API but it does not duplicate these reads;
  all doc-only `нет/нет` grades downgraded to INFERRED.
- Smoke mod `mods/LuaAPI_030_Test` now has T14 (100 deterministic invalid IDs)
  and T15 (Verses format). T14/T15 are UNVERIFIED LIVE until a match run.

## Added

- `Engine.SetVeterancyBar(enabled)`, `Engine.GetVeterancyBar()`,
  `Engine.SetVeterancyBarMode(mode)`, `Engine.GetVeterancyBarMode()` —
  commit `55dde75` (implementation), `f96c857` (registration). Draw-only,
  client-local per-unit progress bar; four modes of visibility.
  Smoke run 2026-11-19: call results and return values checked programmatically, visual behavior not verified.
- `Engine.SetVeterancyXpPopups(enabled)`, `Engine.GetVeterancyXpPopups()` —
  commit `55dde75`, `f96c857`. `+N XP` labels above own units.
  Smoke run 2026-11-19: call results and return values checked programmatically, visual behavior not verified.
- `Engine.SetParticipationXp(enabled)`, `Engine.GetParticipationXp()` —
  commit `55dde75`, `f96c857`. Damage-share XP for every attacker except the
  last hitter. **Registered, not verified in game.**
- `Engine.SetCellLabel(x, y, text [, color [, dy]])`,
  `Engine.ClearCellLabel(x, y)`, `Engine.ClearCellLabels()`,
  `Engine.GetCellLabelCount()` — commit `55dde75`, `f96c857`. Draw-only text
  labels anchored to map cells (e.g. a crate countdown).
  Smoke run 2026-11-19: behavior checked programmatically on valid cells, rendering not verified.
- `World.GetCrates()`, `World.RemoveCrate(x, y)` — commit `3c5ac3d`. Crates are
  `CellClass` overlays; the removal call refuses non-crate overlays.
  **Registered, not verified in game.**
- `unit:GetPassengerCount()`, `unit:GetPassengers()`,
  `unit:HealPassengers(amount)` — commit `3c5ac3d`.
  Smoke run 2026-11-19: callable without errors on an empty transport; scenarios with passengers not verified.
- `unit:ChronoWarpTo(x, y)` — commit `3c5ac3d`.
  Smoke run 2026-11-19: the call returns true, does not crash, and rejects invalid coordinates (false). Actual movement not confirmed: in a test with a non-chrono unit the position did not change. Not verified on chrono-capable units.
- `house:SpawnInfantry(typeId, count, x, y)` — commit `a65015e`.
  Smoke run 2026-11-19: confirmed in game, T01 PASS.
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
  **Registered, not verified in game.**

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
- Mod layout: `mods/<id>/` is now the primary mod location and `mods/active_mods.txt` is the primary active-mods list. The loader still accepts the legacy `scripts/mods/<id>/` layout and `scripts/active_mods.txt` as fallbacks for compatibility; if the same mod ID exists in both locations, `mods/<id>/` takes precedence.

### Migration
- (a) Existing installations that keep mods in `scripts/mods/` and/or `scripts/active_mods.txt` should continue to work without changes.
- (b) If you extract this release archive over an older installation, the new `mods/active_mods.txt` takes precedence over `scripts/active_mods.txt` and will replace the active mod list. To keep your own list, move it to `mods/active_mods.txt` or do not overwrite that file.
- (c) If the same mod ID exists in both locations, the `mods/<id>/` folder takes precedence over `scripts/mods/<id>/`.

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

Smoke run 2026-11-19, `LuaAPI.dll` SHA-256 `B0D0B31C98983225F85F4379671E6403D8D4FE574AA60A7E50D48F5048D0FC3A`, active mod `LuaAPI_030_Test` only, `[SUMMARY] PASS=1 FAIL=0 INCONCLUSIVE=7 RUNNING=0 NOT_TESTED=0`. No crashes or Lua errors observed in the log.

- `house:SpawnInfantry(...)` (T01): confirmed in game, T01 PASS.
- `Engine.SetCellLabel/ClearCellLabel/ClearCellLabels/GetCellLabelCount` (T10): behavior checked programmatically on valid cells, rendering not verified.
- `Engine.SetVeterancyBar/GetVeterancyBar/SetVeterancyBarMode/GetVeterancyBarMode` (T08) and `Engine.SetVeterancyXpPopups/GetVeterancyXpPopups` (T09): call results and return values checked programmatically, visual behavior not verified.
- `unit:ChronoWarpTo(x, y)` (T07): the call returns true, does not crash, and rejects invalid coordinates (false). Actual movement not confirmed: in a test with a non-chrono unit the position did not change. Not verified on chrono-capable units.
- `unit:GetPassengerCount()`, `unit:GetPassengers()`, `unit:HealPassengers(amount)` (T02–T04): callable without errors on an empty transport; scenarios with passengers not verified.
- `Engine.SetParticipationXp/GetParticipationXp`, `World.GetCrates/RemoveCrate`, `World.GetTechnoType/GetCell`, `house:GetSupers/GetOwnedCount/GetActiveCount/GetProducedCount`, new snapshot fields: **registered, not verified in game** (unchanged).
- T05 and T06 — **not implemented** in the harness (since `35295e9` they report `NOT_IMPLEMENTED` without a Lua error).

Functions not listed above as checked in this smoke run remain **registered, not verified in game**. Visual/manual checks are still required where noted.

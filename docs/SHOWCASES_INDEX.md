# Showcases & Examples Index

> **Last updated:** 2026-12-06
> **Status:** Accurate for LuaAPI 0.3.0

## Overview

This index categorizes the showcase and example mods in the repository. Use it
to find active code or historical references.

Status is about the **0.3.0 tree**, not about older claims. A mod is labelled
`ACTIVE` only when it is listed in `scripts/active_mods.txt`; `VERIFIED` is used
only when evidence exists, otherwise the entry says `probe` or `historical`.

## 🟢 ACTIVE (in `scripts/active_mods.txt`)

These mods are listed in `scripts/active_mods.txt`. You can use them as a base
for your own mods, keeping in mind their documented limits.

### 1. Smart AI (`scripts/mods/smart_ai/`)

- **Description:** runtime AI layer demonstrating the "see + decide + command"
  paradigm: Commander/Officer cycles, target reassessment, threat response and
  build-order enforcement. Status: **ACTIVE EXPERIMENTAL**.
- **Key API used:** `World.GetUnits`, `World.GetBuildings`,
  `House.GetPlayer` / `GetCount` / `GetByIndex`, `unit:GetHealth`,
  `unit:GetMission`, `unit:GetTarget`, `unit:Attack`, `unit:MoveTo`,
  `unit:Hunt`, `unit:Sell`, `house:IsAlliedWith`.
- **Documentation:** see
  [`scripts/mods/smart_ai/HOW_TO_USE.txt`](../scripts/mods/smart_ai/HOW_TO_USE.txt)
  and [`scripts/mods/smart_ai/ROADMAP.md`](../scripts/mods/smart_ai/ROADMAP.md).

### 2. CMIN Probe (`scripts/mods/cmin_probe/`)

- **Description:** Chrono Miner behavior showcase. Monitors CMIN units,
  retreats to a refinery when attacked, waits until the old area is safe, then
  returns to the original harvest location and keeps it while safe.
  Live-confirmed 2026-12-05 (see `PROJECT/CHANGELOG.md`).
- **Key API used:** `World.GetUnits`, `World.GetBuildings`,
  `World.GetUnitsInRadius`, `House.GetPlayer`, `unit:GetHarvestLocation`,
  `unit:HarvestAt`, `unit:ForceHarvestAt`, `unit:ChronoWarpTo`, `unit:MoveTo`,
  `unit:Stop`.
- **Documentation:** see
  [`scripts/mods/cmin_probe/mod.json`](../scripts/mods/cmin_probe/mod.json).

## 🔵 INACTIVE / PROBES (in tree, not active)

Present in `scripts/mods/` but not listed in `scripts/active_mods.txt`:

- **target_reselect** (`scripts/mods/target_reselect/`) — AA-dodge experiment;
  it is a standalone mod and was **not** merged into `smart_ai`.
- **waypoint_probe** (`scripts/mods/waypoint_probe/`) — M2 waypoint lookup probe.
- **scenario_start_probe** (`scripts/mods/scenario_start_probe/`) — M1
  `OnScenarioStart` probe.

## 🟡 ARCHIVED (Historical Reference)

These showcases were valid in previous versions but rely on removed APIs or
absent mods. They are kept for historical reference and architectural
learning, but **will not work** in 0.3.0 without significant rewriting.

- **[Tactical Patrol](../archive/showcases/SHOWCASE_TACTICAL_PATROL.md)** —
  historical unit-patrol example (relied on absent `Framework` modules).
- **[Dynamic Defense](../archive/showcases/SHOWCASE_DYNAMIC_DEFENSE.md)** —
  historical adaptive base-defense example.
- **[Miner Safety / Harvester Assignment](../archive/showcases/miner_safety_harvester_assignment.md)**
  and **[its FIX investigation](../archive/showcases/miner_safety_harvester_assignment_fix.md)**
  — historical harvester-assignment research.
- **[Tesla Overload Audit](../archive/showcases/tesla_overload_audit.md)** —
  historical debugging record.
- **[Adaptive AI Gate 1](../archive/showcases/adaptive_ai_gate1.md)**,
  **[Gate 2](../archive/showcases/adaptive_ai_gate2.md)**,
  **[Gate 3](../archive/showcases/adaptive_ai_gate3.md)** — historical
  adaptive-AI research.

## 🔴 REMOVED (Do Not Use)

The following mods and concepts were removed in 0.3.0 to enforce the
read-only + command paradigm. Do not attempt to implement them.

- `bounty_hunter` (bounty system removed from the API)
- `command_authority`
- `barrel_elevation_diag` / multi-turret bindings
- `dynamic_fow` (moved to the Ares/Phobos ecosystem)
- `radiation`
- `tesla_mcv`, `double_harvester_deploy`, `heli_repair_test`

## How to Test Active Showcases

1. Ensure `scripts/active_mods.txt` contains `smart_ai` and `cmin_probe`.
2. Run `injector.exe` and press **Launch** (or start the game normally and let
   the injector attach to `gamemd.exe`, or `gamemd-spawn.exe` under CnCNet).
3. Start a skirmish match.
4. Check `LuaAPI.log` (next to `LuaAPI.dll`) for initialization messages and
   runtime diagnostics from the active mods (`[AI Commander]`, `[cmin_probe]`).

## Related Documentation

- [API Reference](../API.md) — full list of available methods
- [Stability Tiers](STABILITY_TIERS.md) — which API functions are safe to use
- [Event Model](EVENT_MODEL.md) — which callbacks are actually called
- [Migration Guide](MIGRATION_0.2_to_0.3.md) — if you are upgrading an old mod

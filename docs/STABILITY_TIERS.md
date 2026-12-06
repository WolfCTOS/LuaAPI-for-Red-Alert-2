# API Stability Tiers in LuaAPI 0.3.0

> **Last updated:** 2026-12-06
> **Status:** Accurate for 0.3.0 (commit `87aaad8`)

## Overview

This document classifies the stability of the LuaAPI 0.3.0 surface. Use it to
decide which functions are safe for production mods and which may change or
disappear.

The registration counts at 0.3.0 are: **40** Techno methods, **9** House
methods, **3** House namespace functions, **9** World functions, **2** AI
functions, **1** Input function, **1** Game function and **6** Engine
functions/fields.

> This document supersedes `PROJECT/API_FREEZE_AUDIT.md`, which was written
> before 0.3.0 and is now archived under `archive/milestones/`.

Tier meanings:

| Tier | Meaning |
|---|---|
| **Stable** | Safe to build on; signature and behavior are expected to hold within 0.3.x. |
| **Experimental** | Implemented and usable, but may change; verify in your own match. |
| **Internal** | Exists for diagnostics or the loader; not a public mod API. |
| **Blocked / Unregistered** | Documented or present in source, but not usable from Lua. |
| **Removed (Historical)** | Existed before 0.3.0; no longer available. |

## Tier 1: Stable

These functions are implemented, have runtime evidence, and are safe for
production use. They will not be removed or have their signatures changed in
minor 0.3.x updates.

- **Techno methods:** `GetTypeName`, `GetHealth`, `GetMaxHealth`, `GetOwner`,
  `GetPosition`, `IsAlive`, `GetDistanceTo`, `GetId`, `GetKind`, `GetMission`,
  `GetTarget`, `IsIdle`, `MoveTo`, `Attack`, `Stop`, `Hunt`.
- **House methods:** `GetName`, `IsHuman`, `IsAlliedWith`, `GetCredits`,
  `AddCredits`.
- **House namespace:** `House.GetPlayer`, `House.GetCount`, `House.GetByIndex`.
- **World functions:** `GetUnits`, `GetBuildings`, `GetAllUnits`,
  `GetUnitsInRadius`, `GetWaypoint`.
- **Input functions:** `Input.WasKeyPressed`.
- **Engine functions:** `Engine.PrintMessage`.

See [API Reference](../API.md) for signatures.

## Tier 2: Experimental

These functions are implemented but may have edge cases, performance
implications, or incomplete live verification. Use with caution.

- **Techno methods:** `GetVeterancy`, `GetCost`, `GetAmmo`, `GetBaseSpeed`,
  `GetSight`, `GetHarvestLocation`, `HarvestAt`, `ChronoWarpTo`, `ForceHarvestAt`,
  `Sell`, `Scatter`, `Unload`, `Return`, `IsAttacking`, `IsOnFloor`, `IsInAir`,
  `IsLanding`, `Deploy`, `TryToDeploy`, `Undeploy`, `CanDeployNow`, `IsDeployed`,
  `IsDeploying`, `IsUndeploying`.
- **House methods:** `GetPowerOutput`, `GetPowerDrain`, `GetAIDifficulty`,
  `SpawnUnit`.
- **World functions:** `GetAircraft`, `GetSelectedUnits`, `GetSelectedTechnos`,
  `GetAITeams`.
- **AI functions:** `AI.CountUnit`.

## Tier 3: Internal

Registered in the C++ bindings but **not intended for public mod use**. They
may be removed without notice or lack a stable contract.

- `Engine.version` — version string field (`"0.3.0"`).
- `Engine.WeaponExists` / `Engine.WarheadExists` — rules lookups.
- `Engine.ListOverlayTypes` — overlay census (`index=Name|img=|ai=` lines).
- `Engine.SetHudMuted` / `Engine.IsHudMuted` — global HUD flag.
- `Game.GetDebugHudText` — debug HUD helper.
- `OnTick(frame)` — loader-owned dispatcher; do not define it in a mod.
- `OnDebugCommand(text)` — development callback.
- `Engine.__SmartAILose` — internal surrender bridge.

## Tier 4: Blocked / Unregistered

These exist in source or in documentation but are **not usable** from Lua in
0.3.0.

- `Techno_GetSpeedFactor` — implemented in `src/bindings_techno.cpp` but
  deliberately excluded from the `kTechnoMethods` registration table. Do not
  attempt to use.
- `OnPreDamage` — collected but never invoked (no invocation site).
- `OnUnitDestroyed` — never dispatched (unreachable branch).
- `AI.QueueUnit` — accepted but produces no live output (BLOCKED).
- `Framework.*` aggregate and `UnitController` module — do not exist in-tree.
- `unit_created` / `unit_destroyed` events — never emitted.

**Never promise these in a mod design.**

**Not available at all:** fog of war, radar, superweapons, alliance switching,
order lease, production-complete events.

## Tier 5: Removed (Historical)

These functions were available in 0.2.x but were **completely removed** in
0.3.0 to enforce the "see + decide + command" paradigm (no direct state
mutation).

- `Techno:SetAmmo`, `Techno:SetSpeedPercent`, `Techno:TakeDamage`,
  `Techno:SetHealthRatio`, `Techno:Disable`, `Techno:AttachParticleSystem`,
  `Techno:IronCurtain`
- `house:SetCredits`
- `Techno:MarkBounty`, `Engine.ClearBountyMarks`
- `WeaponOverride.*`, barrel-pitch/turret-frame bindings, fog/RadSite bindings,
  `game.*` namespace.

*For migration paths, see the [Migration Guide](MIGRATION_0.2_to_0.3.md).*

## How to Request a Tier Change

If you believe a function should be promoted (e.g., Experimental → Stable) or
demoted, open a GitHub Issue with:

1. The function name.
2. A concrete use case from your mod.
3. Evidence of stability (e.g., "used in 3 live matches without desync").

Promotion requires evidence at the project's grades: **Harness** (logic only)
→ **Static** (source) → **Runtime** (fresh log) → **User-observed**. A tier is
never upgraded from documentation alone.

## Related Documentation

- [API Reference](../API.md) — full method signatures
- [Event Model](EVENT_MODEL.md) — callback reliability
- [Lifecycle](LIFECYCLE.md) — VM/session behavior and savegames
- [Migration Guide](MIGRATION_0.2_to_0.3.md) — upgrading from 0.2.x

# Migration Guide: 0.2 → 0.3.0

> **Target audience:** Mod developers upgrading from LuaAPI 0.2.x to 0.3.0
> **Last updated:** 2026-12-06

> **Naming note:** "0.2" here means the pre-0.3.0 public surface. Older builds
> used several labels (`v1.0.0`, `v1.1.0`, `v2.0.0`) before the `0.3.0`
> renumbering; see `PROJECT/CHANGELOG.md` and `BUILD_INFO.md`.

## Overview

Version 0.3.0 removed the mechanics/effects/visual surface to focus on the
core paradigm: **"see + decide + command" in real-time**. This guide helps you
migrate your mods.

The rule behind most removals: **World reading (`Get*` / `Is*`) stays; state
setters, effects and visuals go.** If your mod only observes and issues orders,
it should keep working.

## Removed API

The following functions were removed in 0.3.0:

| Removed function | Replacement | Notes |
|---|---|---|
| `Techno:SetAmmo(amount)` | None | Design decision: no setters for unit state. `GetAmmo()` remains read-only. |
| `Techno:SetSpeedPercent(percent)` | None | `GetBaseSpeed()` remains read-only. |
| `Techno:TakeDamage(amount, [warhead])` | None | No Lua damage injection in 0.3.0; let combat resolve naturally. |
| `Techno:SetHealthRatio(percent)` | None | No setters for unit state. Note: it took 0–100, not 0–1. |
| `Techno:Disable(frames)` | None | No Lua EMP/blackout primitive. |
| `Techno:AttachParticleSystem(name)` | None | Visual effects moved to Ares/Phobos. |
| `Techno:IronCurtain(frames)` | None | No native invulnerability binding. |
| `house:SetCredits(amount)` | `house:AddCredits(delta)` | Absolute set removed; delta remains. |
| `Techno:MarkBounty(...)` | None | Bounty overlay removed. |
| `Engine.ClearBountyMarks()` | None | Bounty system removed. |
| `WeaponOverride.Set/Get/Clear` | None | Weapon override module removed. |
| `game.*` namespace | `World.*` | `game.GetWaypoint` → `World.GetWaypoint`; `game.GetUnitsInRadius` → `World.GetUnitsInRadius` (same implementations). |
| Fog/RadSite bindings | None | Fog-of-war and radiation helpers removed; use Ares/Phobos for fog effects. |
| `dynamic_fow` mod | Ares/Phobos | Dynamic fog of war moved to external mods. |
| Barrel-pitch and turret HVA bindings | None | `Engine.*BarrelPitch*`, `Get/SetTurretAnimFrame`, `GetTurretAnimFrameCount` removed. |
| `Engine.SetModHudText` / `GetModHudText` | `Engine.PrintMessage` / `Game.GetDebugHudText` | Use the remaining HUD helpers. |

## Code Examples

### Before (0.2.x)

```lua
-- Direct state manipulation
unit:SetHealthRatio(50)      -- percent scale, not 0.5
unit:SetAmmo(100)
house:SetCredits(5000)
local nearby = game.GetUnitsInRadius(100, 100, 15)
local wp = game.GetWaypoint(5)
```

### After (0.3.0)

```lua
-- Read-only access + commands
local health = unit:GetHealth()        -- read only
local maxHealth = unit:GetMaxHealth()  -- read only
local ammo = unit:GetAmmo()            -- read only
local credits = house:GetCredits()     -- read only
local nearby = World.GetUnitsInRadius(100, 100, 15)
local wp = World.GetWaypoint(5)

-- To modify state, use commands or let game mechanics resolve
unit:MoveTo(x, y)
unit:Attack(target)
-- Combat, resource gathering, etc. happen naturally
```

> There is no `GetHealthRatio()` in 0.3.0: use `GetHealth()` / `GetMaxHealth()`.

## Event Model Changes

In 0.3.0, the event model is simplified:

**Called:**

- `Update(frame)` — every logical frame (the only reliably dispatched
  mod-table callback)
- `OnTick(frame)` — loader-owned
- `OnScenarioStart()` — once at logical frame 1
- `OnDebugCommand(text)` — manual trigger

**NOT called (no invocation site in engine):**

- `OnPreDamage` — collected but never invoked
- `OnUnitDestroyed` — never dispatched

**Migration:** If your 0.2.x mod relied on `OnPreDamage` or `OnUnitDestroyed`,
you must now use polling in `Update()`:

```lua
-- Before (0.2.x) - global callback, never a mod-table method
function OnPreDamage(unit, damage)
    return damage * 0.5
end
```

```lua
-- After (0.3.0)
local lastHealth = {}

function MOD.Update(frame)
    for _, unit in ipairs(World.GetUnits()) do
        local id = unit:GetId()
        local currentHealth = unit:GetHealth()
        if lastHealth[id] and currentHealth < lastHealth[id] then
            local damage = lastHealth[id] - currentHealth
            -- Handle damage event manually
        end
        lastHealth[id] = currentHealth
    end
end
```

> `Update` is a method on the table returned by `main.lua`. `OnScenarioStart`,
> `OnDebugCommand` and the not-called callbacks are globals.

## Lifecycle Changes

In 0.3.0, the Lua VM is recreated per match:

- `ResetSession()` is called on match end and scenario change
- VM is closed (`lua_close`) and recreated on the next in-match frame
- `init.lua` is re-run for each new match

**Migration:** Do not rely on global state persisting across matches. Use file
I/O or external storage if you need persistence (`io`/`os` are available via
`luaL_openlibs`; the framework ships `scripts/framework/persist.lua` for small
cross-match scalars).

> Savegame loads inside one scenario do not trigger `OnScenarioStart` and may
> rewind the frame counter. Keep a frame-backwards guard.

## Active Mods

The default mod stack in 0.3.0:

- `smart_ai` — tactical AI with Officer/Commander cycles
- `cmin_probe` — chrono-miner with retreat/return cycle

To check active mods: see `scripts/active_mods.txt`.

## Removed Mods

These mods shipped with earlier builds and are not in the 0.3.0 tree:

| Mod | Status in 0.3.0 | What to do |
|---|---|---|
| `dynamic_fow` | Removed | Use Ares/Phobos fog features. |
| `bounty_hunter` | Removed | Payout logic removed; restore from git only by a separate decision. |
| `command_authority` | Removed | Restore from git only by a separate decision. |
| `tesla_mcv` | Removed | No replacement. |
| `double_harvester_deploy` | Removed | No replacement. |
| `heli_repair_test` | Removed | Diagnostic only; no replacement. |
| `barrel_elevation_diag` | Removed | Barrel pitch module removed. |
| `radiation` | Removed | Use engine radiation or Ares/Phobos. |

## Further Reading

- [`API.md`](../API.md) — full API documentation
- [`TUTORIAL.md`](TUTORIAL.md) — how to write mods
- [`FRAMEWORK.md`](FRAMEWORK.md) — Lua gameplay framework
- [`../archive/showcases/`](../archive/showcases/) — historical showcase records
  (mods are not in the 0.3.0 tree)

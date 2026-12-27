# LuaAPI for Red Alert 2 — API Reference

> **Version:** `0.3.0` (Beta)
> **Milestone:** `11`  
> **Target:** `gamemd.exe` — Yuri's Revenge 1.001  
> **Last Updated:** `0.3.0 release cleanup` — public API reduced to see/order/decide; removed mechanics/effects/visuals listed in PROJECT/CHANGELOG.md [0.3.0].

This document is the reference for the **currently implemented LuaAPI interface**.

> ⚠️ **Important:** This file documents implemented bindings. Planned or experimental systems must not be presented as stable API.

---

## 🏗️ API Architecture

LuaAPI exposes native Yuri's Revenge objects through Lua namespaces and userdata bindings.

| Namespace / Object | Purpose |
|---|---|
| `House` | Access to player/house objects and economy |
| `World` | Global unit/building queries and map queries |
| `Engine` | Engine/HUD functions |
| `Game` | Currently exposes the debug HUD text helper |
| `Techno` object | Validated units, infantry, aircraft, and buildings |

LuaAPI is designed around a native C++ safety layer with Lua controlling gameplay behavior.

> 🧩 **Lua Gameplay Framework** — On top of the native bindings below, LuaAPI
> ships a small **Lua-side gameplay framework** (`scripts/framework/` leaf
> modules): an EventBus, frame-based Timer, Query helpers, a Task primitive,
> CombatState and a ForceGroup. There is **no** `Framework.*` aggregate table
> and **no** `UnitController` module in the tree. It composes the native
> methods and adds **no** native bindings. See [`docs/FRAMEWORK.md`](docs/FRAMEWORK.md).
> Events are **not dispatched**: do not build on `OnPreDamage`,
> `OnUnitDestroyed`, `unit_created`/`unit_destroyed` or `AI.QueueUnit`
> (see Callback Model) — detect creation/death by ID-diff scans in `Update`.

---

## 🛡️ Pointer Safety

Engine objects are represented by native pointers wrapped in Lua userdata. Objects can become invalid when destroyed or when the game session changes.

Bindings therefore validate native objects before using them. Lua scripts should still treat engine objects as short-lived references.

A safe pattern is:

```lua
local units = World.GetUnits()
local unit = units[1]

if unit and unit:IsAlive() then
    local hp = unit:GetHealth()
end
```

> ⚠️ `IsAlive()` is a validity/liveness check at the time of the call. It does not make a previously stored pointer permanently safe.

---

# 🎖️ Techno / Unit API

The following methods are registered on the `LuaAPI.Techno` userdata.

## `unit:GetTypeName()`

Returns the object's INI type identifier.

```lua
local typeName = unit:GetTypeName()
-- "DRED", "APOC", "E1", etc.
```

**Returns:** `string` or no Lua value when validation fails.

---

## `unit:GetHealth()`

Returns current health.

```lua
local hp = unit:GetHealth()
```

**Returns:** `number`.

---

## `unit:GetMaxHealth()`

Returns the object's configured maximum health.

```lua
local maxHp = unit:GetMaxHealth()
```

**Returns:** `number`.

---

## `unit:GetOwner()`

Returns the house that owns the object.

```lua
local owner = unit:GetOwner()
```

**Returns:** `House` userdata or `nil`.

---

## `unit:GetPosition()`

Returns the object's position in map-cell coordinates.

```lua
local pos = unit:GetPosition()
print(pos.x, pos.y, pos.z)
```

**Returns:** table containing `x`, `y`, and `z`.

Coordinates are converted from the engine's 256-lepton cell representation.

---

## `unit:IsAlive()`

Checks whether the object passes the native liveness validation.

```lua
if unit:IsAlive() then
    -- object is currently usable
end
```

**Returns:** `boolean`.

---

## `unit:GetDistanceTo(other)`

Returns Euclidean distance between two techno objects in map cells.

```lua
local distance = unit:GetDistanceTo(enemy)
```

**Returns:** `number`, or `nil` when the second object is invalid.

---

## `unit:GetId()`

Returns the engine-wide unique object ID.

```lua
local id = unit:GetId()
```

**Returns:** `number`.

---

## `unit:GetKind()`

Returns the native object category.

```lua
local kind = unit:GetKind()
```

Possible values include:

```text
building
unit
infantry
aircraft
other
```

**Returns:** `string`.

---

## `unit:Scatter([x, y])`

Orders a mobile techno to scatter from its current position, optionally using a supplied cell position.

```lua
unit:Scatter()
unit:Scatter(100, 100)
```

**Returns:** no value.

Only mobile `FootClass`-derived objects can perform the movement operation.

---

## `unit:MoveTo(x, y)`

Queues a movement order to the specified map cell.

```lua
local ok = unit:MoveTo(100, 120)
```

**Returns:** `boolean`.

---

## `unit:ChronoWarpTo(x, y)`

**What it does.** Native chrono jump through `FootClass::ChronoWarpTo` —
the same virtual the engine itself uses for chrono units. The unit is
instantly repositioned to the given map cell instead of driving there.

**Why you need it.** Some orders cannot wait for travel time: a Chrono
Miner caught by an enemy tank next to its ore field dies long before it
drives home. `ChronoWarpTo` gets it to the refinery *now* — no route to
intercept, no pathing through the attacker. It only works for unit types
with a teleport locomotor (Chrono Miner, Chrono Commando, …); everything
else reports failure instead of faking a move.

**How to use it.**

```lua
local ok = unit:ChronoWarpTo(80, 85) -- e.g. a CMIN fleeing to its refinery
```

Typical retreat pattern (from the `cmin_probe` showcase): remember the
unit's current harvest location *before* warping, warp next to your
refinery, then poll whether the old place is safe again and send the
unit back with `ForceHarvestAt` (below). Guard the call — not every unit
can warp:

```lua
if type(unit.ChronoWarpTo) == "function" then
    local ok = unit:ChronoWarpTo(refineryX + 3, refineryY + 1)
end
```

**Returns:** `boolean` (`true` if the jump was performed; `false` for
non-`FootClass` objects, unit types without a teleport locomotor, invalid
objects, and off-map cells).

**Caveats.** The warp itself takes a few frames to visually settle (the
unit's harvest location may read `nil` briefly); the destination is
readable back from the next position read. Warping does not unload or
dock the unit by itself — after a miner warps home, the normal engine
harvest cycle takes it into the refinery.

---

## `unit:ForceHarvestAt(x, y)`

**What it does.** Like `unit:HarvestAt(x, y)` (destination + `Mission::Harvest`),
but additionally sets the harvester's `ArchiveTarget` — the ore field the
engine remembers for this harvester — and registers native forced-return
enforcement: a signature-checked MinHook on `UnitClass::Mission_Harvest`
(`0x73E5E0`, module `src/harvester_return.cpp`) plus a per-frame enforcer
that re-asserts the commanded field whenever the engine retargets the
harvester to closer ore or straight to the refinery.

**Why you need it.** Vanilla harvesters constantly re-decide where to
mine. If your logic has chosen *this* field — e.g. "return to the place
this miner was driven from" — a plain `HarvestAt` is a suggestion the
engine may quietly replace. `ForceHarvestAt` makes the choice stick while
you keep refreshing it, which is what makes retreat-and-return miner
behavior (see `cmin_probe`) actually hold together instead of drifting.

**How to use it.**

```lua
local ok = unit:ForceHarvestAt(60, 80) -- pin this harvester to (60, 80)
```

Refresh periodically while you want enforcement alive (the showcase
reissues roughly every 60 frames); enforcement expires ~300 frames after
the last call for that unit. Once the harvester is within ~10 cells of
the field, enforcement stops overriding its destination so normal
collect/unload cycles run — it only fights retargeting from afar.

**Returns:** `boolean`.

**Caveats.** Best-effort: if the `Mission_Harvest` signature mismatches,
the binding still orders the harvest and only the enforcement degrades.
It does not create ore, does not interrupt an in-progress
refinery Enter/Unload, and is keyed by engine `UniqueID` — reissue the
order after the unit dies/respawns rather than assuming stale state.

> Live consumer: `cmin_probe` (retreat-and-return showcase). Both bindings
> above were ported from the `feature/yrpp-bindings` (0.4.0) branch into
> 0.3.0 on 2026-12-05; see `PROJECT/CHANGELOG.md` [0.3.0].

---

## `unit:Hunt()`

Queues the native Hunt mission for a mobile unit.

```lua
unit:Hunt()
```

**Returns:** no value.

---

## `unit:Attack(target)`

Orders a mobile unit to attack a specific target object.

```lua
local ok = unit:Attack(enemy)
```

Uses the native `SetTarget` + `QueueMission(Attack)` path (not the
player-click path). Only works for mobile `FootClass`-derived objects;
returns `false` for buildings and invalid targets. The assigned target
can be read back with `unit:GetTarget()`.

**Returns:** `boolean`.

---

## `unit:IsIdle()`

Checks whether a mobile unit is currently in `Guard`, `Stop`, or `Sleep` mission state.

```lua
if unit:IsIdle() then
    -- idle
end
```

**Returns:** `boolean`.

---

## `unit:IsAttacking()`

Checks whether the object's current mission is `Attack`.

```lua
if unit:IsAttacking() then
    -- attacking
end
```

**Returns:** `boolean`.

---

## `unit:GetMission()`

Reads the object's current native mission (`TechnoClass::CurrentMission`).

```lua
local mission = unit:GetMission()
-- "Guard", "Move", "Attack", "Stop", ... (or a numeric code when no name resolves)
```

**Returns:** `string` or `number` (`nil` when validation fails).

---

## `unit:IsOnFloor()`

Checks whether the object is currently on the ground (landed).

```lua
if unit:IsOnFloor() then
    -- unit is on the ground
end
```

For aircraft: returns `true` when landed on a helipad or airfield; `false` when airborne.
For ground units: typically always `true`.

**Returns:** `boolean`.

---

## `unit:IsInAir()`

Checks whether the object is currently airborne.

```lua
if unit:IsInAir() then
    -- unit is flying
end
```

For aircraft: returns `true` when flying; `false` when landed.
For ground units: typically always `false`.

**Returns:** `boolean`.

---

## `unit:IsLanding()`

Checks whether an aircraft is currently in the landing descent phase.

```lua
if unit:IsLanding() then
    -- aircraft is descending to land
end
```

Only meaningful for `AircraftClass` with `FlyLocomotionClass`. Returns `false` for non-aircraft.

**Returns:** `boolean`.

---

## `unit:Return()`

Orders an aircraft to return to the nearest airfield/helipad and land (native `Mission::Return`).

```lua
local ok = unit:Return()
```

Only works for `AircraftClass`. Returns `true` if the mission was queued successfully.

**Returns:** `boolean`.

---

## `unit:GetTarget()`

Returns the object's current native target when available.

```lua
local target = unit:GetTarget()
```

**Returns:** a `Techno` object or `nil`.

---

## `unit:Sell()`

Sells a building through the native `ObjectClass::Sell` path (virtual
dispatch, no hardcoded address — the same call the engine makes for the
player sell action). Buildings only; the engine honors per-type
`Unsellable` and settles occupants/repair state itself.

```lua
local sold = base:Sell()
```

**Returns:** `boolean` (`false` for non-buildings and invalid objects).

> ⚠️ Live consumer: SmartAI surrender liquidation (sells the surrendered
> house's base so the surrender is visible). Refund follows standard
> engine rules.

---

# 🔫 Sub-Turret API — REMOVED 2026-09-21

> The native `SubTurretManager` sidecar (`src/sub_turret.*`), its Lua
> bindings (`AddSubTurret` / `GetSubTurretCount` / `GetSubTurret` /
> `SetSubTurretTarget` / `FireSubTurret` / `ClearSubTurrets` /
> `SetSplitTargets` / `FireSplitSalvo`), the spawned-missile decoupling,
> the `BulletHook` Detonate hook (`src/bullet_hook.*`), the `EventHook`
> spawner-target module (`src/event_hook.*`), and `FireProjectile` were
> removed — zero live consumers in `scripts/`, per-frame full-array sweep
> and per-detonation hook overhead on the game thread. History preserved in
> git and in `PROJECT/ROADMAP.md` (Milestone 10). `IronCurtain` was removed in 0.3.0 (see CHANGELOG).

---

# 💰 House API

## `House.GetPlayer()`

Returns the current human player's house.

```lua
local player = House.GetPlayer()
```

**Returns:** `House` userdata or `nil`.

---

## `House.GetCount()`

Returns the number of houses in the engine house array.

```lua
local count = House.GetCount()
```

**Returns:** `number`.

---

## `House.GetByIndex(index)`

Returns a house by engine-array index.

```lua
local house = House.GetByIndex(0)
```

**Returns:** `House` userdata or `nil`.

Indexes are **0-based**.

---

## `house:GetCredits()`

Returns current available money.

```lua
local credits = house:GetCredits()
```

**Returns:** `number`.

---

## `house:AddCredits(amount)`

Adds or subtracts credits.

```lua
house:AddCredits(500)
house:AddCredits(-100)
```

**Parameters:**

- `amount` — credit delta

**Returns:** no value.

---

## `house:GetPowerOutput()`

Returns total power production.

```lua
local output = house:GetPowerOutput()
```

**Returns:** `number`.

---

## `house:GetPowerDrain()`

Returns total power consumption.

```lua
local drain = house:GetPowerDrain()
```

**Returns:** `number`.

---

## `house:GetName()`

Returns the engine house ID/name.

```lua
local name = house:GetName()
```

**Returns:** `string`.

---

## `house:GetAIDifficulty()`

Returns this house's AI difficulty level as selected in the game lobby
(read-only). One of `"easy"`, `"normal"`, or `"hard"`. The engine stores the
value reversed (`HouseClass::AIDifficulty`: hard = 0, normal = 1, easy = 2);
this binding normalizes it, so Lua code never sees the raw enum.

```lua
local level = house:GetAIDifficulty()
if level == "hard" then
    -- pick aggressive runtime decisions
end
```

**Returns:** `string` (`"easy" | "normal" | "hard"`), or `nil` when the read
fails (callers should fall back to a default instead of treating a failure as
a difficulty). Read-only: Lua cannot change the engine difficulty through this
binding.

---

## `house:IsHuman()`

Checks whether the house is controlled by a human.

```lua
if house:IsHuman() then
    -- human-controlled
end
```

**Returns:** `boolean`.

---

## `house:IsAlliedWith(otherHouse)`

Checks alliance status between two houses.

```lua
if house:IsAlliedWith(enemyHouse) then
    -- allied
end
```

**Returns:** `boolean`.

---

## `house:SpawnUnit(typeId, count, x, y, facing, force, action)`

Development/gameplay helper for creating units.

```lua
local created = player:SpawnUnit(
    "APOC",
    5,
    100,
    100,
    0,
    false,
    "hunt"
)
```

| Parameter | Description |
|---|---|
| `typeId` | INI unit type identifier |
| `count` | Number of units; defaults to `1` |
| `x` | X map cell |
| `y` | Y map cell |
| `facing` | Direction `0–255`; defaults to `0` |
| `force` | Force-spawn flag; defaults to `false` |
| `action` | Optional action; `"hunt"` queues Hunt |

When normal spawning is used, the implementation searches for a nearby valid cell within its configured radius. The current implementation uses a radius of **3 cells** for the fallback search.

**Returns:** `number` — successfully created units.

---

# 🌍 World API

## `World.GetBuildings()`

Returns building objects from the engine building array.

```lua
local buildings = World.GetBuildings()
```

**Returns:** Lua table of `Techno` objects.

---

## `World.GetUnits()`

Returns mobile technos: vehicles, infantry, and aircraft.

```lua
local units = World.GetUnits()
```

**Returns:** Lua table of `Techno` objects.

---

## `World.GetAllUnits()`

Returns every supported techno in the engine techno array, including buildings.

```lua
local objects = World.GetAllUnits()
```

**Returns:** Lua table of validated `Techno` objects.

> 💡 Use this for global scans. It does not depend on an arbitrary spatial radius.

---

## `World.GetAITeams()`

Returns vanilla AI attack-wave teams (`TeamClass::Array`) as plain data
tables — read-only visibility, no userdata, no engine writes (SmartAI M1-A).
Each entry:

```lua
local teams = World.GetAITeams()
-- teams[1] = {
--   index = 0,               -- scan-local TeamClass::Array position (NOT
--                             -- stable across scans: TeamClass instances are
--                             -- never assigned engine UniqueIDs — live-verified
--                             -- 2026-09-23. Track via teamtype + creationFrame
--                             -- + member set instead)
--   teamtype = "0A8B4CAX",   -- TeamType id (skirmish AI uses generated ids)
--   owner = "Russians",      -- house id (same space as house:GetName())
--   targetHouse = "Germans", -- or nil (nil until the engine assigns one)
--   scriptMission = 2,       -- current script step index; -1/nil = no mission
--   totalObjects = 3,
--   isFullStrength = true, isUnderStrength = false, isHasBeen = true,
--   creationFrame = 5400,
--   members = { 101, 102 },  -- member UniqueIDs (cross-reference with
--                             -- World.GetUnits() snapshot ids)
-- }
```

**Returns:** Lua table (possibly empty, e.g. no teams yet built).

> Read-only team *visibility* only: Lua cannot create, recruit, retarget,
> or disband vanilla teams through this API. Orders to members use the
> regular `MoveTo`/`Attack` primitives (vanilla may re-task them — no
> order lease, see CnCNet/Multiplayer notes).

## `World.GetWaypoint(id)`

Returns the coordinates of a map waypoint, read live from the scenario's
waypoint table (`ScenarioClass`, engine range `[0..701]`).

```lua
local pos = World.GetWaypoint(5)

if pos then
    print(pos.x, pos.y)
end
```

**Returns:** position table `{x, y}` in map-cell coordinates, or `nil`
when the id is out of range (negative or `>= 702`), the waypoint is not
defined on the current map, or no scenario is loaded.

Waypoint IDs are **0-based** engine indices. The lookup reads live
scenario state on every call (nothing cached), so it is safe across
match resets.

---

## `World.GetUnitsInRadius(x, y, radius)`

Returns techno objects within a specified radius in map cells.

```lua
local units = World.GetUnitsInRadius(100, 100, 15)
```

**Parameters:**

- `x` — center X cell
- `y` — center Y cell
- `radius` — radius in cells

**Returns:** Lua table of matching `Techno` objects.

### ⚠️ Integer-width warning

RA2 uses **256 leptons per cell**. Native squared-distance calculations must use sufficiently wide arithmetic for large radii.

For whole-map searches, prefer `World.GetAllUnits()` instead of using an unnecessarily large radius.

---

# 🔧 `game` namespace — REMOVED in 0.3.0

The lowercase `game.*` duplicates were removed. Use `World.GetWaypoint(id)` and `World.GetUnitsInRadius(x, y, radius)` instead — same implementations and contracts.

---

# 💬 Engine API

## `Engine.PrintMessage(text)`

Displays a message through the game's message-list system.

```lua
Engine.PrintMessage("Hello, Commander!")
```

**Parameters:**

- `text` — UTF-8 message string

**Returns:** no value.

> ⚠️ The current native implementation does **not** expose a `colorIndex` argument.

---

# 🎮 Game API

## `Game.GetDebugHudText()`

Returns the current text used by the debug-console HUD indicator.

```lua
local text = Game.GetDebugHudText()
```

**Returns:** `string`.

This is a development/debug helper. It is not the logical frame API.

---

# 🧰 Implemented Extras (undocumented until 2026-09-20)

The following capabilities exist in the current build but were previously
absent from this reference. They are **implemented and source-verified**
(`src/lua_engine.cpp`, `src/bindings_techno.cpp`);
unless a live-game consumer is on record they are graded UNVERIFIED LIVE, and
all of them are **dev/diagnostic helpers first** — treat stability and exact
behavior as experimental.

### `Engine.WeaponExists(id)` → `boolean`

Checks whether a weapon ID exists in rules (`WeaponTypeClass::Find`). SEH-wrapped;
returns `false` on error or empty id.

```lua
if Engine.WeaponExists("ZeusTrail") then
    -- safe to reference the weapon
end
```

### `Engine.WarheadExists(id)` → `boolean`

Checks whether a warhead ID exists in the loaded rules
(`WarheadTypeClass::Find`). SEH-wrapped; returns `false` on error or empty id.
Mirrors `Engine.WeaponExists` — note that `WeaponExists` only looks up
**weapons** and cannot answer this question.

Useful as a guard before referencing a warhead ID from Lua.
that wants a radiation death animation and misspells the warhead gets infantry
burning to death with nothing in its own output to indicate the name was wrong.

```lua
if Engine.WarheadExists("RadBeamWarhead") then
    -- safe to reference the warhead ID in rules-driven logic
end
```

Related: the infantry death animation is selected by the **warhead's**
`InfDeath` field, not by the caller. Values are
`0 None, 1 Die1, 2 Die2, 3 Explode, 4 Flames, 5 Electro, 6 HeadPop, 7 Nuked,
8 Virus, 9 Mutate, 10 Brute`. Warheads observed carrying `InfDeath=7` (the
radiation/nuke look) include `NUKE`, `RadSite`, `RadBeamWarhead` and
`RadEruptionWarhead`; which of them exist depends on the loaded ruleset, hence
the existence check.

### `Engine.SetHudMuted(bool)` / `Engine.IsHudMuted()` → `nil` / `boolean`

Mutes/unmutes LuaAPI HUD output globally (affects `Engine.PrintMessage`
display); state is also logged. Use to silence a mod's HUD without touching
the game's own messages.

```lua
Engine.SetHudMuted(true)
if Engine.IsHudMuted() then ... end
```

### `World.GetAircraft()` → table of airborne technos

Returns airborne technos (same object contract as `World.GetUnits()`).

### `World.GetSelectedUnits()` / `World.GetSelectedTechnos()` → table

Returns the player's currently selected objects (reads
`ObjectClass::CurrentObjects`). `GetSelectedUnits` returns `UnitClass` objects;
`GetSelectedTechnos` the general set. Consumers must re-validate per use
(`IsAlive`) — selection contents change with player input at any moment.
Used live by the `dynamic_objective_defense` showcase (Gate 12.2).

> These entries completed the docs-vs-source sweep for Gate 1 (2026-09-20).
> The 2026-09-21 sweep below reopens the list: it found ~25 further
> implemented-but-undocumented bindings. If you find an implemented binding
> missing from this reference, record it rather than relying on it silently.

### Implemented Extras-2 (sweep 2026-09-21 — source-verified, mostly UNVERIFIED LIVE)

Source of truth: `src/bindings_techno.cpp` (`kTechnoMethods`,
`RegisterTechnoBindings`), `src/lua_engine.cpp` (`CreateEngine`),
`src/bindings_production.cpp`.
Grading: implemented + source-verified; UNVERIFIED LIVE unless a live
consumer is named. Dev/diagnostic framing — stability not promised.

#### `Techno` info / economy reads

```lua
local vet  = unit:GetVeterancy() -- "rookie" | "veteran" | "elite" (pcall-guarded by mods)
local cost = unit:GetCost()       -- rules price, number (reward math base)
```

#### `Techno` ammo / speed / sight (read-only since 0.3.0)

```lua
local ammo = unit:GetAmmo()      -- read-only since 0.3.0 (no setter)
local speed = unit:GetBaseSpeed()
local sight = unit:GetSight() -- INI Sight= in cells (0 on failure); == final
                              -- See radius for ground units (SHROUD_RCA §2.4)
```

#### `Techno` orders beyond `MoveTo/Attack/Hunt` (no `Stop` section existed before)

```lua
unit:Stop()        -- native Stop mission; the mission name checked by IsIdle
unit:Unload()      -- transport unload primitive
unit:Scatter()     -- documented above; listed here for completeness
```

#### `Techno` harvest primitives (no live consumer on record)

```lua
local loc = unit:GetHarvestLocation() -- harvest anchor query
unit:HarvestAt(x, y)                  -- harvest order primitive
```

#### `Techno` deploy family (consumer: Smart AI `IsDeployed`; heli diagnostic removed)

```lua
unit:Deploy()          -- returns boolean
unit:TryToDeploy()
unit:Undeploy()
unit:CanDeployNow()    -- -> boolean (gate before Deploy)
unit:IsDeployed()      -- -> boolean
unit:IsDeploying()     -- -> boolean
unit:IsUndeploying()   -- -> boolean
```

#### `Input.WasKeyPressed(vk)` -> `boolean` (live consumer: Yuris-Echo deploy key)

Edge-triggered (pressed-now AND not-pressed-before), per
`src/bindings_techno.cpp:1678`. State in `g_keyPrevState[256]`.

```lua
if Input.WasKeyPressed(0x54) then -- T, once per press
end
```

#### Global `AI` table — production (BLOCKED live, do not design on it)

Registered in `src/bindings_production.cpp:120-124`; absent from this
reference until now. `PROJECT/GATES.md` Gate 2 records
`AI.QueueUnit` as accepted-but-no-output live (2 runs) — BLOCKED.

```lua
AI.QueueUnit(house, "APOC") -- -> boolean (accepted, not produced live)
AI.CountUnit(house, "APOC") -- -> integer (factory queue counts)
```

#### `AI` construction control (SmartAI v1, dev/experimental)

Gives a mod ownership of a house's **base-construction decisions**. While
control is refreshed (300-frame TTL), `HouseClass::AI_BaseConstructionUpdate`
is skipped for that house; the engine still progresses the building factory
and places the finished structure itself. Inert until a mod enables it.

```lua
AI.SetConstructionControl(house, true)   -- -> previous boolean; refresh each scan
AI.IsConstructionControlled(house)       -- -> boolean
AI.GetBuildableBuildings(house)          -- -> array of type IDs passing HouseClass::CanBuild
AI.GetPrerequisiteGroups(house, "GATECH") -- -> array of groups (each: array of type IDs)
AI.QueueBuilding(house, "GAPOWR")        -- -> boolean (queue through primary building factory)
AI.GetConstructionProgress(house)        -- -> { ok, busy, done, suspended, progress, buildTime, type }
AI.CancelBuilding(house)                 -- -> boolean
```

Smart AI's `CONSTRUCTION DIRECTOR` uses these to build by prerequisites:
the engine's own `CanBuild` decides what is legal, the mod's role plan
decides priority, and vanilla no longer picks buildings for the house.

#### `Engine` extras beyond §Engine API

```lua
Engine.version -- string field on the Engine table (project version, `"0.3.0"`; single source: CMake PROJECT_VERSION)
```

---

# 📡 Callback Model

LuaAPI uses a mod-table callback model for the per-frame gameplay callback. Mods return a table and the loader dispatches its `Update` method.

A typical mod has the form:

```lua
local MyMod = {}

function MyMod.Update(frame)
    -- logical-frame gameplay logic
end

return MyMod
```

Engine event callbacks (`OnPreDamage`, `OnScenarioStart`,
`OnUnitDestroyed`) are looked up as **globals**, not mod-table methods:
defining `MyMod.OnPreDamage` alone never fires. Define a global
function instead.

> **Events are not called in 0.3.0.** `OnPreDamage` is never invoked and
> `OnUnitDestroyed` is never dispatched; there is no `game_RegisterEvent`,
> no dispatched `unit_created`/`unit_destroyed`, and `AI.QueueUnit` is
> accepted-but-no-output live. Detect creation/death yourself with ID-diff
> scans in `Update`/`OnTick`.

### `OnPreDamage(...)` (NOT WIRED — intended contract only)

> ⚠️ Status: the engine collects the global `OnPreDamage` reference
> every frame but currently never invokes it with damage arguments —
> no `ReceiveDamage` hook is installed in this build. Live engine
> damage does NOT reach Lua. The contract below describes the intended
> design for when interception is wired, not working behavior. Do not
> build a reactive-armor mechanic on this callback yet.

Intended form:

```lua
function OnPreDamage(attacker, target, damage, dmgType, frame, subc)
    if dmgType == "energy" then
        return damage * 0.5
    end

    return nil
end
```

Intended return semantics (unverified live):

- `nil` — leave damage unchanged
- non-negative number — replace the damage value
- `0` — cancel the damage

> ⚠️ Never return negative damage. Avoid recursively generating additional damage from inside the callback without a re-entrancy guard.

### `OnScenarioStart()`

Dispatched as a global once when the logical frame counter reaches 1.

```lua
function OnScenarioStart()
    -- post-scenario initialization
end
```

> ⚠️ Do not assume this callback runs when a saved game is loaded. Runtime systems that require persistent state must account for the savegame lifecycle.

### `OnUnitDestroyed(...)` (NOT DISPATCHED — contract without invocation)

Defined as a global, but in the current build it is **never invoked**: the
C++ dispatch block (`lua_engine.cpp`, Gate 7.2) only fires when callback refs
are already queued, and nothing ever queues them — the branch is unreachable.
There is currently no destruction detection behind it. Do not build
death-reactive logic on this callback; use ID-diff death detection instead.
When (and if) a native death hook lands, the intended form is:

```lua
function OnUnitDestroyed(victim, killer)
    if victim == nil then return end
    -- not dispatched in the current build; intended form only
end
```

### `Update(frame)`

Runs on the game's logical-frame dispatch path.

```lua
function MyMod.Update(frame)
    if frame % 30 ~= 0 then
        return
    end

    -- periodic logic
end
```

> ⏱️ Gameplay timing should use the logical game frame rather than render FPS.

### `OnTick(frame)` — loader-owned (Internal)

Global dispatcher owned by the loader (`scripts/init.lua`), not by mods.
The C++ frame handler calls it once per logical frame with the current
engine frame number; it fans out to every loaded mod's `Update(frame)`
inside per-mod error isolation.

Mods must define `Update` on their returned table — never replace the
global `OnTick` (the loader defines it after loading mods, so a
mod-defined `OnTick` would be overwritten and would break dispatch for
every other mod).

### `OnDebugCommand(text)`

Global development callback.

```lua
function OnDebugCommand(text)
    -- parse development command
end
```

Unlike normal mod callbacks, `OnDebugCommand` is global.

---

# 🌐 CnCNet / Multiplayer Notes

LuaAPI's main loop hook dispatches gameplay logic only when `Unsorted::CurrentFrame` changes.

Conceptually:

```text
Render / engine calls
        ↓
   MainLoop hook
        ↓
Current logical frame changed?
        ↓
       yes
        ↓
   LuaAPI dispatch
```

This prevents the same logical-frame gameplay state from being advanced multiple times merely because the process executes the main loop at a different render rate.

CnCNet may launch `gamemd-spawn.exe`; integrations must therefore resolve the actual game module/process rather than assuming the executable name is always `gamemd.exe`.

---

# 📐 Engineering Rules

1. **C++ manages native state; Lua controls gameplay behavior.**
2. **Validate engine-backed objects before use.**
3. **Do not retain stale native pointers across destruction or session transitions.**
4. **Defer container cleanup when iteration can trigger object destruction.**
5. **Invalidate references to destroyed targets immediately.**
6. **Account for savegame lifecycle; scenario-start initialization is not sufficient for loaded saves.**
7. **Use 64-bit or floating-point arithmetic where squared spatial values can exceed 32-bit range.**
8. **Drive gameplay timing from logical frames, not render FPS.**
9. **Treat hook/signature mismatches as compatibility conditions to investigate, not automatically as fatal errors.**

---

# 🔭 Barrel Elevation — REMOVED in 0.3.0

The barrel-pitch draw detour, `Engine.*BarrelPitch*` bindings and turret HVA frame bindings were removed. History remains in git and `PROJECT/CHANGELOG.md`.

---

# 📚 Related Documentation

- [`README.md`](README.md) — Project overview and installation
- [`docs/FRAMEWORK.md`](docs/FRAMEWORK.md) — Lua Gameplay Framework reference (Milestone 14)
- [`docs/TUTORIAL.md`](docs/TUTORIAL.md) — Beginner tutorial
- [`PROJECT/CAPABILITIES.md`](PROJECT/CAPABILITIES.md) — Verified capabilities and case studies
- [`PROJECT/ENGINEERING_LESSONS.md`](PROJECT/ENGINEERING_LESSONS.md) — Engineering lessons and debugging history
- [`PROJECT/ROADMAP.md`](PROJECT/ROADMAP.md) — Architecture roadmap
- [`PROJECT/CHANGELOG.md`](PROJECT/CHANGELOG.md) — Project history

---

## Fog of war — REMOVED in 0.3.0

`World.GetFogState` / `GetFogRegion` / `IsLocationShrouded` / `IsCellLit` /
`SetCellShrouded` / `FlushShroudRedraw` / `NativeReshroud`, the `DynamicFow`
namespace and the `dynamic_fow` mod were removed: fog of war is engine /
Ares/Phobos territory and does not belong to the LuaAPI identity
(observe units -> decide -> order). See `PROJECT/CHANGELOG.md` [0.3.0].

---

## `unit:GetSight()` → `number`

Base sight radius in cells (`TechnoTypeClass::Sight`, INI `Sight=`). For
ground units this equals the final `See` radius
(`radius = Sight * (0.01 * height + 1.0)` — `SHROUD_RCA.md` §2.4, second-source
confirmed via OpenTS `TechnoClass::Look`, §9.1 row 7). Aircraft see farther
with height; Lua sees the base value. SEH-wrapped; `0` on validation failure.

```lua
local r = unit:GetSight()  -- e.g. 7 for a Grizzly
```

---

## 🎯 Recommended Workflow

```text
Read the API
    ↓
Build a small Lua prototype
    ↓
Verify it in Yuri's Revenge
    ↓
Move unsafe native work into C++
    ↓
Expose a safe Lua binding
    ↓
Document the verified behavior
```

> **Build small. Test frequently. Verify before documenting.**

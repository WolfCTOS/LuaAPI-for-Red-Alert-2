# 🚀 LuaAPI for Red Alert 2 — Yuri's Revenge
Note: **CnCNet development is currently paused. Singleplayer and Skirmish remain the primary development targets. Further CnCNet work will resume only if project adoption increases enough to justify the additional development and testing effort.**

It means LuaAPI is probably for singleplayer. Don't forget I always test my mods in CnCNet, they are always successful, so you can play in CnCNet. 
> **Lua scripting API for Command & Conquer: Red Alert 2 — Yuri's Revenge 1.001**

## 🎮 For players (download → play in 5 minutes)

**1. Download.** Get the release archive here (pick one):
- ModDB: <https://www.moddb.com/mods/luaapi-for-red-alert-2-yuris-revenge>
- GitHub Releases: <https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2/releases>

**2. Extract** the archive into your Yuri's Revenge directory (where `gamemd.exe` lives).
You should end up with `LuaAPI.dll`, `injector.exe` and a `scripts/` folder next to it.

**3. Enable a mod.** Open `scripts/active_mods.txt` and make sure it lists the mod
you want (one ID per line, `#` starts a comment). Default stack:

```text
smart_ai
```

**4. Launch.** Run `injector.exe` and press **Launch** — it starts the game
with LuaAPI loaded.
The injector is a small launcher: it starts the game and loads LuaAPI into it —
LuaAPI does not load itself, the game must go through the injector. (If the
game is already running, the injector picks up `gamemd.exe` — or
`gamemd-spawn.exe` under CnCNet — instead.)

**5. Verify it worked.** Open `LuaAPI.log` (next to `LuaAPI.dll`): you should see
mod-loading lines such as `[LuaAPI] [+] Mod active: 'smart_ai'`. If a mod's
`Update` throws, the error lands in the same log with the mod name — no debugger
needed.

> Ares / Phobos / Syringe / CnCNet players: see
> [Compatibility](#ares--phobos--syringe--cncnet-compatibility) below —
> no extra steps for the standard setup.

---

LuaAPI is a native x86 Lua 5.4 runtime injected into `gamemd.exe`. It exposes selected Red Alert 2 engine functionality to Lua so modders can build gameplay systems without implementing every mechanic directly in C++.
The project follows three core principles:

- 🧠 **C++ handles engine integration, runtime state, and safety**
- 🎮 **Lua controls gameplay behavior**
- 🛡️ **Only implemented and tested functionality is documented as verified**

> **Project Stage:** **Beta** (`0.3.0`; Alpha history: see `archive/FSM/MODDB_ALPHA_RELEASE.md`)
> **Current Release Tag:** `v0.3.0` — *Beta release (`v0.1.0` was a historical milestone tag, not a production claim)*
> **Current Focus:** Documentation/gate reset (`PROJECT/GATES.md`); research: Dynamic Unit Behavior
> **Development API Line:** `0.3.0`
> **Target:** Yuri's Revenge `1.001`
> **Primary targets:** Singleplayer and Skirmish  
> **CnCNet:** compatible environment and tested in practice; active CnCNet development is currently paused

---

## ✨ Key Features

- 🎯 **Unit Control & Tactical AI** — issue runtime orders
  (`MoveTo`/`Attack`/`Stop`) and observe missions and targets. The framework
  components are harness-verified; live tactical verification is still pending
  for the archived `tactical_patrol` showcase.
- 👤 **House & Player API** — query players and access supported house state such as credits.
- 🌍 **World Queries** — inspect units, buildings, and aircraft; spatial and selection queries.
- 🚜 **Runtime Unit Spawning** — create units directly from Lua.
- 🎮 **Input & Selected Units** — hotkey-driven mods via `Input.WasKeyPressed` and `World.GetSelectedUnits`.
- 📨 **Engine Messaging** — display messages through the game's message system.
- ⚠️ **Damage interception (`OnPreDamage`) is documented as a contract only — it is NOT wired in the current build.** See [`API.md`](API.md) (Callback Model) before building anything damage-reactive.
- 🛡️ **Pointer & Lifecycle Safety** — C++ protects Lua-facing engine access against invalid runtime objects where supported.
- 🌐 **CnCNet Environment Support** — injection and hook handling account for the CnCNet process environment; active CnCNet development is currently paused.
- ⏱️ **Logical-Frame Callbacks** — gameplay logic can be tied to logical game frames rather than render FPS.

---

## 📦 Project Version

| Property | Value |
|---|---|
| **Project Stage** | Beta (`0.3.0`) |
| **Current Release Tag** | `v0.3.0` (Beta; earlier tags historical — see `archive/FSM/MODDB_ALPHA_RELEASE.md`) |
| **Current Focus** | Gate reset — `PROJECT/GATES.md` |
| **Development API Line** | `0.3.0` |
| **Game** | Yuri's Revenge `1.001` |
| **Primary Process** | `gamemd.exe` |
| **CnCNet Process** | `gamemd-spawn.exe` |
| **Lua Runtime** | Lua 5.4 |
| **Architecture** | Native x86 |
| **Hooking** | MinHook |

> ⚠️ LuaAPI is actively developed. Always use the documentation matching the current API version.

---

## 🧩 Architecture

```text
┌─────────────────────────────────────┐
│              Lua Mods               │
│                                     │
│   Gameplay logic / AI / mechanics   │
└──────────────────┬──────────────────┘
                   │
                   ▼
┌─────────────────────────────────────┐
│             LuaAPI SDK              │
│                                     │
│  House / World / Engine / Game      │
│  Events / Object access / Safety    │
└──────────────────┬──────────────────┘
                   │
                   ▼
┌─────────────────────────────────────┐
│          C++ Engine Layer           │
│                                     │
│ Hooks / pointers / runtime state    │
│ Lifecycle / MinHook integration     │
└──────────────────┬──────────────────┘
                   │
                   ▼
┌─────────────────────────────────────┐
│       Red Alert 2 / YR Engine      │
│             gamemd.exe              │
└─────────────────────────────────────┘
```

### 🧠 Design Principle

> **C++ manages engine state. Lua decides gameplay behavior.**

C++ provides the bridge to the Westwood engine and handles unsafe or engine-specific operations. Lua determines what the mod actually does.


## 🧠 Why LuaAPI?

LuaAPI is not intended to replace Ares or Phobos, or to duplicate their existing mechanics for the sake of having Lua equivalents.

Ares and Phobos can provide powerful engine-level capabilities. LuaAPI makes the **gameplay logic around those capabilities programmable**.

This means a modder can take an existing mechanic, unit, or engine capability and rethink how it works at runtime:

```text
Existing mechanic
      ↓
Ares / Phobos / Engine capabilities
      ↓
LuaAPI runtime logic
      ↓
Custom rules, state, targets, timers, conditions
      ↓
New gameplay behavior
```

For example, a basic bounty mechanic can simply reward the player for destroying an enemy unit. With LuaAPI, the same concept can become a larger gameplay system: a hidden target, a specific hunter faction, a time limit, kill streaks, changing rewards, temporary buffs, or even a reinforcement delivered to the hunter.

The goal is therefore not to reinvent every existing mechanic. It is to give modders a programmable layer for **combining, extending, and rethinking existing capabilities into new gameplay systems**.

> **Ares / Phobos provide capabilities. LuaAPI makes the gameplay logic programmable.**

This principle also guides API development: a new LuaAPI primitive should provide a meaningful runtime capability, rather than simply duplicate an existing engine, Ares, or Phobos feature.

---

## 📁 Installation Structure

A typical LuaAPI installation looks like:

```text
Yuri's Revenge/
├── gamemd.exe
├── LuaAPI.dll
├── injector.exe
│
└── scripts/
    ├── init.lua
    ├── active_mods.txt
    │
    └── mods/
        ├── smart_ai/
        └── cmin_probe/
```

> **Active mods:** the single source of truth is `scripts/active_mods.txt`
> (currently `smart_ai` and `cmin_probe`). Documentation must not duplicate
> this list; link to the file instead.

---

## 🚀 Quick Start

### 1. Install LuaAPI

Extract the release into your Yuri's Revenge directory.

The installation should contain:

```text
LuaAPI.dll
injector.exe
scripts/
```

### 2. Enable a mod

Edit:

```text
scripts/active_mods.txt
```

Add one mod ID per line (use mods that exist under `scripts/mods/`):

```text
smart_ai
```

Lines beginning with `#` are comments.

The loader reads the active mod list and loads each module as:

```text
mods.<mod_id>.main
```

### 3. Create a mod

Create:

```text
scripts/mods/my_first_mod/main.lua
```

A standard LuaAPI mod returns a table:

```lua
local MyMod = {}

function MyMod.Update(frame)
    -- Gameplay logic. Update is the one reliably dispatched mod-table method.
end

return MyMod
```

> Engine event callbacks (`OnScenarioStart`, `OnPreDamage`,
> `OnUnitDestroyed`) are **globals**, not mod-table methods — defining
> `MyMod.OnScenarioStart` never fires. See Event Model below.

### 4. Launch the game

Same as [For players](#for-players-download--play-in-5-minutes) step 4:
run `injector.exe` and start Yuri's Revenge (LuaAPI loads itself only
through the injector, never on a plain game start).

Check `LuaAPI.log` (written next to `LuaAPI.dll`) for initialization and mod-loading messages.

If a mod's `Update` throws, the error is reported in the same log with
the mod name (`[LuaAPI] Mod '<name>' Update error: ...`) without
stopping the other mods — no separate debugging setup needed.

---

## 🧱 Mod Anatomy

Each mod lives under `scripts/mods/<mod_id>/`.

```text
scripts/mods/my_first_mod/
└── main.lua
```

A mod may also contain additional files as required by the implementation.

The important contract is that `main.lua` returns a Lua table containing the callbacks and state used by the mod.

---

## 📡 Event Model

LuaAPI currently supports two callback mechanisms.

### Lifecycle callbacks — mod-table methods

Callbacks such as `Update` are methods on the table returned by the mod.
Engine event callbacks (`OnScenarioStart`, `OnPreDamage`, `OnUnitDestroyed`)
are looked up as **globals**, not mod-table methods — see [`API.md`](API.md),
Callback Model. Note that `OnPreDamage` is additionally **not wired** in the
current build (collected, never invoked).

```lua
local MyMod = {}

-- Engine event callbacks are looked up as GLOBALS in the current build.
-- Defining them as mod-table methods does NOT wire them.
function OnScenarioStart()
    -- Scenario initialization.
end

function MyMod.Update(frame)
    -- Per-logical-frame logic (the one reliably dispatched mod-table method).
end

function OnUnitDestroyed(victim, killer)
    -- ⚠️ Never dispatched in the current build (contract without invocation).
    -- Mods must use ID-diff death detection instead; see API.md.
end

return MyMod
```

### Global debug callback

`OnDebugCommand(text)` is a global callback rather than a mod-table method.

```lua
function OnDebugCommand(text)
    Engine.PrintMessage("Command: " .. text)
end
```

Only one active definition should normally provide this global callback.

---

## 💥 Damage Interception — `OnPreDamage` (NOT WIRED)

> ⚠️ **Status in the current build:** the engine collects the global
> `OnPreDamage` reference every frame but never invokes it with damage
> arguments — no `ReceiveDamage` hook is installed. Live engine damage does
> **not** reach Lua. The contract below is the intended design, kept for
> when interception is wired; do not build damage-reactive mechanics on it yet.

The intended contract (global callback, not a mod-table method):

```lua
function OnPreDamage(attacker, target, damage, dmgType, frame, subc)
    if dmgType == "energy" or dmgType == "explosive" then
        return damage * 0.5
    end

    return nil
end
```

Intended return values:

| Return value | Result |
|---|---|
| `nil` | Original damage is preserved |
| `number` | Incoming damage is replaced |
| `0` | Damage is cancelled |

Do not return negative damage values. Authoritative status: [`API.md`](API.md), Callback Model; evidence: `archive/FSM/CAPABILITIES.md` conflict note.

---

## 👤 House & Player API

Query the current player through the `House` namespace:

```lua
local player = House.GetPlayer()

if player then
    local name = player:GetName()
    local credits = player:GetCredits()
end
```

Supported house operations can also modify game state:

```lua
player:AddCredits(500)
```

---

## 🌍 World Queries

Query units and buildings through the `World` namespace:

```lua
local units = World.GetUnits()
local buildings = World.GetBuildings()
```

Spatial queries are also available:

```lua
local nearby = World.GetUnitsInRadius(x, y, radius)
```

Example unit inspection:

```lua
for _, unit in ipairs(World.GetUnits()) do
    if unit:IsAlive() then
        local typeName = unit:GetTypeName()
        local owner = unit:GetOwner()
        local health = unit:GetHealth()
        local position = unit:GetPosition()
    end
end
```

---

## 🚜 Runtime Unit Spawning

House objects can spawn units through Lua:

```lua
local count = player:SpawnUnit(
    "APOC",
    5,
    100,
    100,
    0,
    false,
    "hunt"
)

Engine.PrintMessage("Spawned " .. count .. " APOC")
```

## 📨 Engine Messaging

Display messages through the `Engine` namespace:

```lua
Engine.PrintMessage("Hello, Commander!")
```

This can be used for HUD feedback, development tools, and gameplay notifications.

---

## 🌐 CnCNet Compatibility

CnCNet may launch the game through:

```text
gamemd-spawn.exe
```

rather than the standard:

```text
gamemd.exe
```

LuaAPI's injector must therefore resolve the actual game module from the running process rather than assuming a fixed executable name.

LuaAPI may also encounter an existing hook at a function already modified by Ares, Phobos, or another engine modification. A signature mismatch should be treated as a condition requiring evaluation, not automatically as an injection failure.

### 🧩 Ares / Phobos / Syringe / CnCNet compatibility

The game folder ships (or can ship) alongside the usual community stack:

- `Syringe.exe` + `Ares.dll` + `Phobos.dll` — the Syringe/Ares/Phobos
  extension chain many mods and the CnCNet client rely on;
- `run_syringe_game.bat` / `run_syringe_cncnet.bat` — launch the game
  through Syringe (`Syringe.exe gamemd.exe CnCNet-Spawner.dll`).

LuaAPI works next to this stack: the injector looks for the **live**
game process (`gamemd.exe`, then `gamemd-spawn.exe`), so both the plain
start and the CnCNet start are covered. Order of operations that is verified
in practice:

1. Run `injector.exe` and press **Launch** (starts the game with LuaAPI),
   or start the game the way you normally do (plain shortcut, Syringe
   batch file, or the CnCNet client) and let the injector pick the
   running process up.
2. Confirm `LuaAPI.log` shows the DLL loaded and your mods active.

If Ares/Phobos already hook a function LuaAPI also hooks, the log
records a signature note — that is diagnostic information, not an
automatic failure. Tested configurations are singleplayer/skirmish;
CnCNet play works in practice but is not under active development
(see the note at the top).

---

## ⏱️ Logical Frames & Multiplayer

Gameplay logic should be tied to logical game frames rather than render FPS.

```lua
function MyMod.Update(frame)
    if frame % 300 ~= 0 then
        return
    end

    -- Execute every 300 logical frames.
end
```

Avoid using wall-clock functions for deterministic gameplay decisions:

```lua
os.time()
os.clock()
```

Different clients may have different wall-clock timing and render rates.

---

## 🛡️ Engine Safety

Red Alert 2 relies heavily on raw engine pointers. Objects may become invalid after destruction, map transitions, scenario changes, or other lifecycle events.

Never assume that an engine-backed object remains valid indefinitely.

Prefer validity checks before accessing object methods:

```lua
if unit and unit:IsAlive() then
    local position = unit:GetPosition()
end
```

The C++ layer is responsible for providing safe access to engine-backed state wherever possible.

---

## 🧹 Runtime State Management

Systems that maintain references to engine objects must handle object destruction correctly.

```text
Object created
      ↓
Runtime state registered
      ↓
Object used
      ↓
Object destroyed
      ↓
Reference invalidated
      ↓
Runtime state cleaned up
```

When maintaining C++ containers, avoid erasing entries in a way that invalidates the active iterator. Deferred cleanup is preferred.

### 🔁 Session lifecycle

Each match starts with a fresh Lua state: when you return to the menu,
the session resets (mod state, house cache, timers, and marks are
cleared) and the next match re-initializes everything. Mods therefore
do not need restart guards for match transitions — but savegame loads
are a different lifecycle (see limitations below).

---

## 📊 Performance

LuaAPI is designed to keep the engine-facing layer lightweight, but performance claims should be evaluated against the current build and workload.

For empirical measurements and reproduction methodology, see [`BENCHMARK.md`](BENCHMARK.md).

Do not interpret benchmark results from an older release as a permanent guarantee for every future build or mod workload.

---

## 📚 Documentation

Full index: [`docs/README.md`](docs/README.md).

### 📖 API Reference

[`API.md`](API.md) — Complete LuaAPI reference, namespaces, objects, methods, callbacks, and contracts.

### 🎓 Tutorial

[`TUTORIAL.md`](docs/TUTORIAL.md) — Beginner guide for creating and testing a LuaAPI mod.

### 🔁 Migration

[`MIGRATION_0.2_to_0.3.md`](docs/MIGRATION_0.2_to_0.3.md) — Upgrading mods from the pre-0.3.0 API.

### 📡 Event Model

[`EVENT_MODEL.md`](docs/EVENT_MODEL.md) — Which callbacks are called in 0.3.0 and what to use instead.

### ♻️ Lifecycle

[`LIFECYCLE.md`](docs/LIFECYCLE.md) — VM per match, scenario changes, savegames and multiplayer determinism.

### 🧪 Stability Tiers

[`STABILITY_TIERS.md`](docs/STABILITY_TIERS.md) — Which API is Stable, Experimental, Internal, Blocked or Removed.

### 🗂️ Showcases

[`SHOWCASES_INDEX.md`](docs/SHOWCASES_INDEX.md) — Active, inactive, archived and removed mods.

### 🔧 Troubleshooting

[`TROUBLESHOOTING.md`](docs/TROUBLESHOOTING.md) — Common injector, loading, log, desync and crash issues.

### ❓ FAQ

[`FAQ.md`](docs/FAQ.md) — Design decisions, multiplayer, performance and mod management.

### 🖼️ Media

[`docs/media/0.3.0/README.md`](docs/media/0.3.0/README.md) — Screenshot/GIF asset checklist for 0.3.0.

### 💡 Capabilities & Cookbook

[`CAPABILITIES.md`](PROJECT/CAPABILITIES.md) — Verified capabilities, case studies, reusable recipes, and engineering lessons.

### 🔧 Project Documentation

[`PROJECT/`](PROJECT/) — Architecture, roadmap, milestones, and engineering documentation.

### 📊 Benchmark

[`BENCHMARK.md`](BENCHMARK.md) — Performance measurements and benchmark methodology.

---

## 🧪 Verification Policy

LuaAPI distinguishes between theoretical engine possibilities and functionality that has actually been implemented and tested.

A capability should only be described as **VERIFIED** when it has been tested against the current LuaAPI implementation.

If an API name, callback contract, or behavior changes, the related documentation should be updated together.

---

## 🗺️ Development Workflow

```text
Identify engine capability
          ↓
Research engine behavior
          ↓
Implement C++ integration
          ↓
Expose safe Lua interface
          ↓
Build Lua prototype
          ↓
Test in-game
          ↓
Test lifecycle & edge cases
          ↓
Verify behavior
          ↓
Document the proven capability
```

The goal is not to expose every engine feature immediately. The goal is to expose useful functionality incrementally while keeping the boundary between unsafe engine internals and Lua gameplay logic well defined.

---

## 🛠️ For developers (build from source)

Players stop here — this is only for building LuaAPI itself.
MSVC-only, 32-bit x86:

```text
cmake -S . -B build -A Win32
cmake --build build --config Release
```

The build auto-deploys `LuaAPI.dll` + `injector.exe` next to the game. Full
instructions, submodule setup and iteration workflow: [`AGENTS.md`](AGENTS.md).

---

## 🤝 Contributing

When developing or contributing to LuaAPI:

1. Reproduce the behavior.
2. Identify the actual engine boundary.
3. Keep unsafe engine work inside C++.
4. Expose the smallest useful Lua interface.
5. Test destruction and lifecycle edge cases.
6. Test savegame behavior where relevant.
7. Consider multiplayer determinism.
8. Document only verified behavior.

See [`CONTRIBUTING.md`](CONTRIBUTING.md) for the full guide (mod layout,
`luac -p` checks, API registration, evidence rules and the PR checklist).

---

## ⛔ What Should Users NOT Expect Yet?

- **No live damage interception** — `OnPreDamage` is collected but never
  invoked (no `ReceiveDamage` hook). No reactive-armor/shield mechanics.
- **No death event with payload** — `OnUnitDestroyed` is never dispatched.
  Detect deaths with ID-diff polling in `Update`.
- **No production-complete events** — factory queues expose counts only;
  `AI.QueueUnit` requests are accepted but produce zero attributable output
  live (**BLOCKED** for production-director designs).
- **No radar/fog API, alliance switching, or superweapon API.** Fog of war is engine/Ares/Phobos territory and is not exposed by LuaAPI.
- **Multiplayer:** powers lock with 2+ humans by design; two-client behavior
  otherwise unverified. Never use wall-clock time for gameplay decisions.
- **Savegame loads** do not fire `OnScenarioStart`; Lua-state restore across
  loads is unverified. Restart-guard your runtime state.
- **No order lease:** Lua orders compete with vanilla AI re-selection;
  a permanent override primitive does not exist.

Evidence grades for every claim: [`PROJECT/GATES.md`](PROJECT/GATES.md),
[`archive/FSM/VERIFICATION.md`](archive/FSM/VERIFICATION.md).

## ⚠️ Project Status

LuaAPI is a **Beta-stage** project under active development.

The API and internal architecture may change as engine integration becomes safer and more complete.

Project gates and their current statuses: [`PROJECT/GATES.md`](PROJECT/GATES.md).
Evidence ledger (what is actually verified, at which level): [`archive/FSM/VERIFICATION.md`](archive/FSM/VERIFICATION.md).

Use the documentation corresponding to the current API version.

---

## 📌 Minimal Example

A minimal LuaAPI mod:

```lua
local MyMod = {}

function MyMod.Update(frame)
    if frame % 300 ~= 0 then
        return
    end

    local player = House.GetPlayer()

    if not player then
        return
    end

    player:AddCredits(100)

    Engine.PrintMessage("+$100")
end

return MyMod
```

This demonstrates the core LuaAPI model:

```text
Lua Mod
   ↓
Returned Mod Table
   ↓
Lifecycle Callback
   ↓
LuaAPI Namespace / Object
   ↓
Red Alert 2 Engine
```

---

## 🎓 Where to Start

If you are new to LuaAPI:

**1.** Read [`TUTORIAL.md`](docs/TUTORIAL.md)  
**2.** Use [`API.md`](API.md) as the technical reference  
**3.** Study [`CAPABILITIES.md`](PROJECT/CAPABILITIES.md) for verified examples  
**4.** Explore the sample mods under `scripts/mods/`

> For Beta scope, check the stability tiers in [`API.md`](API.md)
> (Stable / Experimental / Internal / Blocked) — build new mods on the
> Stable surface; treat everything else as unsupported until proven
> otherwise.

> 🛠️ **Build small. Test frequently. Verify before documenting.**

---

## 📜 License & Credits

LuaAPI is licensed under the **MIT License**.

Copyright (c) 2026 NiTeMind

Third-party components distirbuted with or used by LuaAPI are distributed under their respective licenses. See the relevant license files and notices for details.

Red Alert 2 and Yuri's Revenge are proprietary software and trademarks of Electronic Arts. LuaAPI is an independent community project and is not affiliated with or endorsed by Electronic Arts.

Developed for the C&C modding community.

For engineering history and debugging notes, see [`ENGINEERING_LESSONS.md`](docs/ENGINEERING_LESSONS.md).

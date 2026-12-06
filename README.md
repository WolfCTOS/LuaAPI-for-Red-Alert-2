# LuaAPI for Red Alert 2: Yuri's Revenge

Lua scripting API for Command & Conquer: Red Alert 2 — Yuri's Revenge 1.001.

Write gameplay logic in Lua on top of the engine: read world state, make decisions, issue unit orders in real time. Does not duplicate Ares/Phobos mechanics.

**Project stage:** Beta (0.3.0)

**Target:** Yuri's Revenge 1.001

CnCNet: compatible, tested in practice; active development paused

**Download:** https://www.moddb.com/mods/luaapi-for-red-alert-2-yuris-revenge

**Releases:** https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2/releases

**Source:** https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2

## For players

1. Download the release archive (ModDB or GitHub Releases).
2. Extract into your Yuri's Revenge directory (where gamemd.exe lives).

You should have `LuaAPI.dll`, `injector.exe`, and `scripts/` next to it.

Open `scripts/active_mods.txt` — it should list the mod you want (one ID per line, `#` for comments). The file is the single source of truth (currently `smart_ai` + `cmin_probe`).

Run `injector.exe` and press **Launch**. LuaAPI loads through the injector, not on plain game start.

Check `LuaAPI.log` (next to `LuaAPI.dll`) — you should see `[LuaAPI] [+] Mod active: 'smart_ai'`. If a mod's `Update` throws, the error lands in the same log with the mod name.

Ares/Phobos/Syringe/CnCNet: see Compatibility below. Standard setup needs no extra steps.

## What LuaAPI does

**See:** read units, buildings, aircraft, HP, position, mission, target, owner, type, distance, veterancy, ammo, sight, speed, passengers, deployment state, waypoints, AI teams, cells, house credits/power/name/difficulty/alliance/production counts

**Order:** MoveTo, Attack, Stop, Hunt, Scatter, Return, Unload, Deploy, HarvestAt, ChronoWarpTo, ForceHarvestAt

**Decide:** SpawnUnit, Sell, AddCredits

**Service:** Input.WasKeyPressed (edge-triggered), Update per logical frame, Engine.PrintMessage

## What it doesn't do (honestly)

- No OnPreDamage/OnUnitDestroyed events — declared but not wired. Use ID-diff polling in Update
- No fog/radar API — engine/Ares/Phobos territory
- No superweapon API, alliance switching
- No AI.QueueUnit — accepted but no output (BLOCKED)
- No order lease — Lua orders compete with vanilla AI re-selection
- Savegame loads don't fire OnScenarioStart; Lua-state restore unverified

## Two showcases

**Smart AI** — tactical AI that makes runtime decisions. Default mod.

**CMIN Probe** — smart chrono-miner. Mines, enemy comes, warps to refinery, waits, checks if old spot is safe, returns. Full cycle verified in-game.

Both in `scripts/active_mods.txt` by default.

## Quick start for modders

Create `scripts/mods/my_first_mod/main.lua`:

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

Add `my_first_mod` to `scripts/active_mods.txt`. Run `injector.exe`. Check `LuaAPI.log`.

Engine event callbacks (OnScenarioStart, OnPreDamage, OnUnitDestroyed) are globals, not mod-table methods. Defining `MyMod.OnScenarioStart` never fires — define a global function instead. OnPreDamage and OnUnitDestroyed are not wired in the current build.

## Architecture

C++ handles engine integration, runtime state, and safety. Lua controls gameplay behavior.

```text
Lua Mods (gameplay logic / AI / mechanics)
    ↓
LuaAPI SDK (House / World / Engine / Game / Events / Object access / Safety)
    ↓
C++ Engine Layer (Hooks / pointers / runtime state / Lifecycle / MinHook)
    ↓
Red Alert 2 / YR Engine (gamemd.exe)
```

## Compatibility

Works alongside Syringe/Ares/Phobos/CnCNet. Injector resolves actual game module from running process (gamemd.exe or gamemd-spawn.exe).

If Ares/Phobos already hook a function LuaAPI also hooks, the log records a signature note — diagnostic, not automatic failure.

Tested: singleplayer/skirmish. CnCNet works in practice, not under active development.

## Limitations

- Multiplayer: powers lock with 2+ humans by design; two-client behavior unverified
- Never use wall-clock time (`os.time()`, `os.clock()`) for gameplay decisions — use logical frames
- Engine objects can become invalid after destruction/session changes. Validate before use: `if unit and unit:IsAlive() then ...`
- C++ layer provides safe access where possible; liveness validator wrapped in SEH (stale pointer returns nil, doesn't crash)

## Documentation

- **[API.md](API.md)** — complete reference
- **[docs/README.md](docs/README.md)** — documentation index
- **[docs/TUTORIAL.md](docs/TUTORIAL.md)** — beginner guide
- **[docs/MIGRATION_0.2_to_0.3.md](docs/MIGRATION_0.2_to_0.3.md)** — upgrade from the pre-0.3.0 API
- **[docs/EVENT_MODEL.md](docs/EVENT_MODEL.md)** — which callbacks are called
- **[docs/LIFECYCLE.md](docs/LIFECYCLE.md)** — VM per match, savegames, determinism
- **[docs/STABILITY_TIERS.md](docs/STABILITY_TIERS.md)** — Stable / Experimental / Internal / Blocked
- **[docs/SHOWCASES_INDEX.md](docs/SHOWCASES_INDEX.md)** / **[docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)** / **[docs/FAQ.md](docs/FAQ.md)**
- **[CONTRIBUTING.md](CONTRIBUTING.md)** — mod and API guidelines
- **[PROJECT/CAPABILITIES.md](PROJECT/CAPABILITIES.md)** — verified examples
- **[PROJECT/GATES.md](PROJECT/GATES.md)** — project gates and status
- **[BENCHMARK.md](BENCHMARK.md)** — performance measurements
- **[archive/README.md](archive/README.md)** — historical records

Use documentation matching current API version (0.3.0).

## Build from source

MSVC-only, 32-bit x86:

1. `cmake -S . -B build -A Win32`
2. `cmake --build build --config Release`

Full instructions: [AGENTS.md](AGENTS.md).

## What honestly not here
Bindings are hand-picked, not generated wholesale. 0.3.0 ships ~52 curated bindings (observe/decide/order). The full generated YRpp surface (~1,400 entries) lives on the feature/yrpp-bindings branch and is intentionally not shipped — most of it duplicates engine/Ares/Phobos capabilities or exposes raw fields outside LuaAPI's identity.

## License

GNU General Public License v3.0. Copyright (c) 2026 NiTeMind. See [LICENSE](LICENSE). You may use, study, modify and redistribute LuaAPI — including selling copies or support — only under GPLv3: derivatives distributed to others must keep this license and make their source available. It cannot be incorporated into a closed/proprietary product.

Red Alert 2 and Yuri's Revenge are trademarks of Electronic Arts. LuaAPI is independent, not affiliated with or endorsed by EA.

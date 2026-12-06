# LuaAPI 0.3.0 — Release Notes

> **Release Date:** December 2026
> **Tag:** `v0.3.0` (commit `87aaad8`; documentation updated in the post-release cleanup)
> **Target:** Mod developers for Command & Conquer: Red Alert 2 — Yuri's Revenge

## Overview

LuaAPI 0.3.0 focuses on a strict **"see + decide + command"** paradigm for
real-time tactical AI. The release removes the mechanics/effects/visual
surface that duplicated Ares/Phobos or had no consumer. Mods read the world
(`Get*` / `Is*`), issue commands (`MoveTo`, `Attack`, `ChronoWarpTo`) and let
the game's mechanics resolve state naturally.

## What's New

### Core Paradigm

- **Read-only access + commands:** no more `SetAmmo`, `SetHealthRatio`,
  `TakeDamage`. Use `GetHealth()`, `GetAmmo()`, then issue commands.
- **Per-match VM lifecycle:** the Lua VM is closed by `ResetSession()` on
  match end or scenario change and recreated on the next in-match frame.
  Savegame loads do not reset it.
- **Simplified event model:** only `Update(frame)` is reliably dispatched as a
  mod-table callback; `OnScenarioStart()` fires once at logical frame 1;
  `OnTick` is loader-owned; `OnDebugCommand(text)` is a manual global trigger.
  `OnPreDamage` and `OnUnitDestroyed` are not invoked (use polling workarounds).

### API Surface (0.3.0)

- **Techno methods:** 40 (`GetHealth`, `GetAmmo`, `MoveTo`, `Attack`,
  `ChronoWarpTo`, …)
- **House methods:** 9 (`GetCredits`, `AddCredits`, `IsAlliedWith`, …) plus
  3 namespace functions (`House.GetPlayer`, `GetCount`, `GetByIndex`)
- **World functions:** 9 (`GetUnits`, `GetBuildings`, `GetUnitsInRadius`, …)
- **AI functions:** 2 (`QueueUnit` is blocked, `CountUnit` is unverified)
- **Engine functions:** 6 internal/diagnostic (`PrintMessage`,
  `ListOverlayTypes`, …) plus the `Engine.version` field
- **Input functions:** 1 (`WasKeyPressed`)
- **Game functions:** 1 (`GetDebugHudText`)

### Active Showcases

- **Smart AI** (`scripts/mods/smart_ai/`): tactical AI with Officer/Commander
  cycles, target reassessment and threat response.
- **CMIN Probe** (`scripts/mods/cmin_probe/`): Chrono Miner behavior —
  monitors CMIN units, orders retreat under attack, returns to the original
  harvest location.

### Documentation

- **Migration Guide** (`docs/MIGRATION_0.2_to_0.3.md`): upgrade path from the
  pre-0.3.0 API.
- **Event Model** (`docs/EVENT_MODEL.md`): which callbacks work and which do
  not, with polling workarounds.
- **Lifecycle** (`docs/LIFECYCLE.md`): VM per match, savegame behavior,
  multiplayer determinism.
- **Stability Tiers** (`docs/STABILITY_TIERS.md`): Stable / Experimental /
  Internal / Blocked / Removed.
- **Troubleshooting** (`docs/TROUBLESHOOTING.md`): common issues and solutions.
- **FAQ** (`docs/FAQ.md`): answers to core design questions.
- **Contributing** (`CONTRIBUTING.md`): guidelines for adding mods and API
  changes.

## What's Removed

The following APIs were removed in 0.3.0:

- `Techno:SetAmmo`, `SetSpeedPercent`, `SetHealthRatio`, `TakeDamage`,
  `Disable`, `AttachParticleSystem`, `IronCurtain`
- `house:SetCredits`
- `Techno:MarkBounty`, `Engine.ClearBountyMarks`
- `WeaponOverride.*`, barrel-pitch/turret-frame bindings, fog/RadSite bindings
- `game.*` namespace (replaced by `World.*`)
- `dynamic_fow` mod (moved to the Ares/Phobos ecosystem)

See the [Migration Guide](docs/MIGRATION_0.2_to_0.3.md) for detailed
replacement paths.

## Installation

1. Download the release archive.
2. Extract it into your Red Alert 2 — Yuri's Revenge directory (where
   `gamemd.exe` lives).
3. You should end up with `LuaAPI.dll`, `injector.exe` and a `scripts/` folder.
   Lua 5.4 is embedded in `LuaAPI.dll` (static `/MT`); no separate
   `lua54.dll` is needed.
4. Run `injector.exe` and press **Launch** (or start the game normally and let
   the injector attach to `gamemd.exe` / `gamemd-spawn.exe`).
5. Check `scripts/active_mods.txt` to see which mods are enabled.

## Compatibility

- **Ares / Phobos:** supported coexistence. LuaAPI handles high-level
  behavioral logic; Ares/Phobos handle low-level engine extensions. If both
  hook the same function, a signature note is logged and chaining is attempted;
  a mismatch is a compatibility condition to investigate, not an automatic
  failure.
- **CnCNet:** works in practice; active CnCNet development is currently paused.
- **Multiplayer:** deterministic if mods follow the rules (no `os.time`,
  `os.clock`, unseeded `math.random`, or file I/O in `Update()`).

## Known Issues

- `OnPreDamage` and `OnUnitDestroyed` are not invoked by the engine. Use
  polling workarounds (see [Event Model](docs/EVENT_MODEL.md)).
- No Fog of War API. Use Ares/Phobos for fog manipulation.
- `AI.QueueUnit` is accepted but produces no live output.

## Documentation

Full documentation is available in the `docs/` directory:
- [API Reference](API.md)
- [Showcases Index](docs/SHOWCASES_INDEX.md)
- [Troubleshooting](docs/TROUBLESHOOTING.md)
- [FAQ](docs/FAQ.md)

## Credits

- **Project Owner:** Ja'far (Operations Manager)
- **Development:** AI-assisted development with strict audit discipline
- **Community:** Thanks to the C&C modding community for feedback and testing

## License

GNU General Public License v3.0. Copyright (c) 2026 NiTeMind.
See the [LICENSE](LICENSE) file for details.

---

**Questions or Issues?**
Open a GitHub Issue: https://github.com/WolfCTOS/LuaAPI-for-Red-Alert-2/issues

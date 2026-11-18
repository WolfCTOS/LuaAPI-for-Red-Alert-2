# Changelog

All notable changes to LuaAPI for Red Alert 2 are documented here.

The changelog follows the project's verified milestone history. Features are listed as released or implemented only when supported by project documentation and runtime validation.

---

## [Unreleased] — Crate lifetime API + Yuris-Echo crate timer (2026-11-01)

### Added — native bindings

- **`World.GetCrates()`** (`src/bindings_techno.cpp`) walks every map cell and
  returns `{x, y, typeName}` for each cell whose overlay type has `Crate=yes`.
  Crates are `CellClass` overlays, not `TechnoClass` objects, so they never
  appeared in `World.GetUnits()`/`GetAllUnits()` before this.
- **`World.RemoveCrate(x, y)`** clears the crate overlay on that cell and
  returns `true`. It refuses to touch any non-crate overlay (ore, gems,
  tiberium, walls), so a mistaken call cannot delete a resource or a wall.
  Both functions are SEH-guarded; an invalid cell returns `nil`/`false`.

### Added - cell labels (visible crate countdown)

- **`Engine.SetCellLabel(x, y, text [, color [, dy]])`**,
  **`Engine.ClearCellLabel(x, y)`**, **`Engine.ClearCellLabels()`** and
  **`Engine.GetCellLabelCount()`** (`src/cell_labels.cpp` / `.h`) draw short
  text labels anchored to map cells. The module hooks
  `CellClass::DrawOverlay` (`0x47F6A0`) and, after the engine draws the
  overlay, paints the label on `DSurface::Composite` with a black outline
  (same technique as the veterancy XP popup). Draw-only and client-local:
  no simulation state is written, so it is CnCNet-safe. A label is skipped if
  the cell no longer holds a crate overlay, and the whole map is dropped on
  session reset so `CellClass*` keys never leak between matches.

### Changed - `mods/Yuris-Echo`

- **CrateTimer**: crates are scanned through `World.GetCrates()` on a frame
  throttle, tracked per cell, and removed through `World.RemoveCrate(x, y)`
  after `CRATE_LIFETIME_SEC` (30 s) of active play. Age uses wall-clock deltas
  clamped to 1 s per tick, so pausing or alt-tabbing does not fast-forward the
  timer; crates picked up by a player are dropped from the registry without a
  removal call. Fixed a syntax error that prevented `main.lua` from loading.
- **Visible countdown**: each tracked crate gets an
  `Engine.SetCellLabel(x, y, "N", 0xFFD700, -34)` label that is refreshed once
  per second and removed when the crate is picked up, expires or the session
  resets. The label is drawn by the native `CellClass::DrawOverlay` hook, so it
  follows the crate as the view scrolls.

### Verified

- Lua logic exercised offline in Lua 5.4 with stubbed `World` bindings:
  registration, no early removal, removal at 30 s, picked-up crate dropped,
  pause jump ignored.
- `World.GetCrates()` confirmed live in `LuaAPI.log`: crates were reported at
  `30,92` (`WCRATE`), `83,34`, `31,75`, `84,59`; each was picked up by a unit
  or the engine after 17-23 s, before the 30 s removal timer.
- `CellClass::DrawOverlay` hook target and `CellClass::OverlayTypeIndex` offset
  (`0x44`) verified against `gamemd.exe` disassembly; the function is called
  from the tactical draw loop for every visible overlay cell.
- **Visible label rendering still UNVERIFIED LIVE** — needs a game restart so
  the rebuilt `LuaAPI.dll` is loaded.

---

## [Unreleased] — Exclude CARRIER and HORNET from participation XP (2026-11-01)

### Added — gameplay logic

- **`src/veterancy_xp.cpp`**: `CARRIER` (aircraft carrier building) and `HORNET`
  (its spawned aircraft) are excluded from receiving participation XP. The
  carrier is a building and does not gain veterancy; its hornets no longer
  accumulate XP from kills, so only the planes themselves benefit from their
  own combat, not the carrier fleet as a whole.

---

## [Unreleased] — Chrono Miner jump home + `unit:ChronoWarpTo` (2026-10-31)

### Added — gameplay logic

- **`unit:ChronoWarpTo(x, y)`** (`src/bindings_techno.cpp`) wraps the native
  `FootClass::ChronoWarpTo` virtual, so Lua can perform the engine's own chrono
  jump instead of teleporting by moving coordinates. Returns `false` for
  non-`FootClass` objects, off-map cells, or a refused jump.
- **`mods/Yuris-Echo`: Chrono Miner** now matches the Alliance table row:
  at `<=50% HP` it fires the emergency EMP (unchanged), then jumps to the
  owner's nearest refinery (`GAREFN`/`NAREFN`/`YAREFN`, falling back to any own
  building) and re-tasks the harvester at the landing cell, so it works a field
  near the base instead of driving back to the field where it was ambushed.
  Landing cells are tried on expanding rings (radius 2 → 3 → 4, eight
  directions each) and the engine's refusal is detected from the
  `ChronoWarpTo` return value, so a crowded base still finds a free cell.
- Cooldown is **wall-clock 60 s** (`os.time`), not a frame count: the engine
  frame counter follows the render FPS, so a frame-based minute shrank to
  several seconds at high frame rates.

### Verified

- Far-field case (the reported one): miner spawned next to the farthest enemy
  unit at `(61,108)` — **80 cells** from `GAREFN` at `(71,26)` — damaged to
  280/1000 HP. Same tick: EMP disabled a nearby enemy (`E2`), the jump was
  accepted for `(73,26)`; the position reads back as `(73,26)` after the warp-in
  animation (~0.9 s), and the miner then harvested near the base (`(63,34)`).
- Live mission (Alliance): miner damaged to 300/1000 HP at `(85,45)` jumped to
  `(73,26)` next to `GAREFN` at `(71,26)` on the next logic tick, then docked
  (`Enter` → `Unload`), healed above 50% and resumed harvesting near the base.
- No repeat jump from the same miner within 75 s; the second jump in the log
  was a different miner that was also below 50% HP.

### Not committed

- Built/deployed locally; not committed or pushed.

---

## [Unreleased] — Participation XP for multi-attacker kills (2026-10-31)

### Added — gameplay logic

- The engine normally awards kill XP only to the final hitter
  (`ObjectClass::RegisterDestruction`). `src/veterancy_xp.cpp` hooks the two
  `ReceiveDamage` wrappers that feed the shared damage path:
  - `BuildingClass::ReceiveDamage` `0x442230`
  - `FootClass::ReceiveDamage` `0x4D7330` (units/infantry/aircraft)
- Damage is recorded per victim/attacker (UniqueID keys). On death, every
  **other** hostile attacker gets:

  ```text
  victimCost * (attackerDamage / totalDamage)
  / (attackerCost * VeteranRatio)
  ```

  normalized XP, capped by `VeteranCap`. The last hitter keeps the engine's
  full award and is excluded from the share, so it is never double-paid.
- Lua toggle: `Engine.SetParticipationXp(true/false)`,
  `Engine.GetParticipationXp()`.
- `VeterancyXp::ClearAll()` and `VeterancyBar::ClearAll()` run on session
  reset so damage/popup state does not leak across missions.

### Research notes

- `rulesmd.ini`: `VeteranRatio=3.0`, `VeteranCap=2`.
- A kill adds `victimCost / (killerCost * 3.0)` to the killer's 0..2 float;
  each rank costs 3x the unit's own value.
- Phobos hooks the shared `TechnoClass::ReceiveDamage` at `0x701900`, so
  LuaAPI hooks the class wrappers instead to avoid chaining over Phobos's
  entry hook.

### Verified

- Hooks install under Ares + Phobos without a crash.
- Live combat log shows a 1400-cost victim with 4 attackers: the killer was
  excluded, 3 participants received `+22.61`, `+20.70`, and `+4.54` XP.
- XP popup now clamps a real gain to at least `+1 XP` (it previously showed
  `+0 XP` for sub-0.5 gains).

### Not committed

- Per user request, these changes are built/deployed locally but **not**
  committed or pushed. GitHub `WolfCTOS/Yuris-Echo` remains at `ca62035`.

---

## [Unreleased] — Veterancy XP popups (2026-10-31)

### Added — draw-only overlay

- `+N XP` labels above own units when `TechnoClass::Veterancy` grows. The
  label is gold with a black outline, floats up for ~1.5 s, and accumulates
  multiple gains while active.
- Scale: **100 XP = one full rank**. This matches the bar, so a kill that
  fills 1/3 of the bar shows `+33 XP`.
- Research: `VeteranRatio=3.0` and `VeteranCap=2` in this mod's
  `rulesmd.ini`. A kill adds `victimCost / (killerCost * VeteranRatio)` to
  the killer's 0..2 veterancy value, so each rank requires destroying
  `3.0 ×` the unit's own cost. Example: a 200-cost unit killing another
  200-cost unit gains `200 / (200 * 3) = 0.333` → `+33 XP`; three such kills
  reach veteran, six reach elite.
- Lua API: `Engine.SetVeterancyXpPopups`, `Engine.GetVeterancyXpPopups`.
- Draw-only and client-local; no simulation state is written.

### Verified

- Temporary forced-progress probe rendered the `+33 XP` label above own
  units; final build removes the probe and only fires on real Veterancy
  growth. Hook installs and the game runs without a crash.

---

## [Unreleased] — Per-unit veterancy progress bar (2026-10-31)

### Added — draw-only overlay

- New `src/veterancy_bar.cpp` hooks `TechnoClass::DrawHealthBar`
  (`0x6F5190`, YR 1.001) and draws a two-stage progress bar below the unit.
- Progress is read from `TechnoClass::Veterancy.Veterancy` (0..2):
  - first full bar → **veteran** (bar resets);
  - second full bar → **elite** (bar stays full, gold).
- Colours: cyan for rookie→veteran, violet for veteran→elite, gold at elite.
- Visibility modes: all / own only / selected only (**default**) / own or
  selected. By default the bar is drawn only on the selected unit.
- The bar is skipped for types that do not need veterancy tracking:
  `CMIN`/`CMON`, `PDPLANE`/`CARGOPLANE`, `ENGINEER`/`SENGINEER`/
  `YENGINEER`, `OILDERRECK`/`CAOILD`, `CAAIRP`/`GAAIRC`, and every
  `AbstractType::Building`.
- Placement: below the unit, clear of the vanilla health bar above it.
  The empty dark track is drawn for the selected unit even at 0 XP, so the
  scale never disappears before the first kill.
- Lua API: `Engine.SetVeterancyBar`, `Engine.GetVeterancyBar`,
  `Engine.SetVeterancyBarMode`, `Engine.GetVeterancyBarMode`.
- Draw-only and client-local; no simulation state is written (CnCNet-safe).

### Fixed during verification

- The YRpp declaration lists a third `bool` argument for `DrawHealthBar`, but
  the binary ends with `ret 8` (two stack arguments). Hooking it as a
  three-argument function corrupted the stack and crashed the game after ~20 s;
  the detour now uses the correct two-argument signature.

### Verified

- Compiles and deploys with the existing CMake target.
- Runtime: hook installs under Ares + Phobos. With a temporary forced-progress
  build, an unselected group showed no XP bars, `Ctrl+A` selected the group and
  each unit showed the cyan bar below it while the green HP bars stayed visible;
  the final build (probe removed) ran without a crash.

---

## [Unreleased] — LMM launches Ares/Phobos without CnCNet (2026-10-31)

### Added — launcher

- **Launch** starts `gamemd.exe` through `Syringe.exe` with every installed
  plugin (`Ares.dll`, `Phobos.dll`) in the CnCNet spawner order, then waits
  for those modules before injecting LuaAPI. Ares/Phobos now work without
  the CnCNet client, including when the player normally starts `RA2MD.EXE`.
- `RA2MD.EXE` is only a launcher stub and Ares/Phobos cannot be attached to
  a live process. **Inject** now detects that mismatch, explains it once per
  game process, and lets the user continue with a LuaAPI-only injection or
  cancel and relaunch from LMM.
- Settings shows an `Ares/Phobos:` status line: plugins present on disk,
  whether `Syringe.exe` can load them, and whether they are loaded in the
  running game.

### Verified

- Compiles: `injector` target (`LMM.exe`).
- Runtime: `Syringe.exe -i=Ares.dll -i=Phobos.dll gamemd.exe --args=-CD`
  (the exact command LMM now builds) logged `Recognized DLL: "Ares.dll"`,
  `Recognized DLL: "Phobos.dll"`, 2548 hooks, and the game reached its main
  menu. The full LMM Launch path (including the LuaAPI injection that follows
  those modules) was not re-run in this pass.

---

## [Unreleased] — Passenger/bomb bindings for Battle Fortress logic (2026-10-30)

### Added — LuaAPI bindings

- `Techno:GetPassengerCount()` - passenger count for transports.
- `Techno:GetPassengers()` - table of limboed `Techno` passengers.
- `Techno:HealPassengers(amount)` - heals passengers while they are in limbo.
- `House:SpawnInfantry(typeId, count, x, y)` - creates `InfantryClass` units;
  `House:SpawnUnit` only resolves vehicle types.
- Restored the missing `dynamic_fow_poc.h` and added a disabled
  `fog_gap_probe` stub so the DLL can be built from this worktree.

---

## [Unreleased] — LMM no longer freezes after the game closes (2026-10-22)

### Fixed — launcher state

- After quitting a game launched from LMM (RA2MD.EXE or the CnCNet client),
  the dashboard could stay in its "injected / launching" state until the app
  was restarted, leaving Launch/Inject disabled.
- `IsPidAlive()` treated any `OpenProcess` failure other than an invalid PID
  as "still running", so a game the launcher could not open (elevated) pinned
  the state forever. It now falls back to the system process list.
- `FindTargetProcess()` took a `TH32CS_SNAPMODULE` snapshot for every candidate
  process; that call can block while a process is still loading, freezing the
  launch worker. The process image name alone identifies the game.
- The CnCNet launch worker now stops as soon as the client exits without
  spawning the game instead of waiting the full 120 s, and a watchdog
  re-enables the UI if a launch never reports back at all.

---

## [Unreleased] — Mods live in `mods\`, not `scripts\mods\` (2026-10-22)

### Changed — on-disk layout (no DLL change)

- Mods now live in **`<game>\mods\<id>\`** (`main.lua`, optional
  `mod.json`, `active_mods.txt` next to them). The engine is untouched: the
  DLL still loads exactly one file, `<game>\scripts\init.lua`, so the layout
  change lives entirely in Lua and in the manager.
- `scripts/init.lua` searches `mods\` first and falls back to
  `scripts\mods\`, so old installs and new ones load the same way; a
  `mods\<id>` folder wins over a `scripts\mods\<id>` with the same name.
  Both roots are on `package.path`, so `require("mods.<id>.main")` and
  `require("mods.<id>.<module>")` resolve in either layout.
- LMM (`src/injector_gui.cpp`) scans both roots in one pass and lists every
  mod exactly once; the folder name is the mod ID, so `mod.json` can no
  longer make two folders share a toggle. New mods and `active_mods.txt` are
  written to `mods\`.
- Per-mod timing and `Update` errors are now keyed by the mod's own ID
  instead of its index in the active list: a mod that fails to load no
  longer shifts the error/timing labels of the mods after it.
- Installations migrated in place (game folder and the Desktop package); the
  sample/test mods in this repository stay in `scripts\mods\` and load
  through the legacy fallback.
- Docs updated: `README.md`, `AGENTS.md`, `docs/AGENTS.md`,
  `docs/FRAMEWORK.md`, `docs/TUTORIAL.md`, `docs/MOD_MANAGER.md`.

---

## [Unreleased] — API version renumbered `2.0.0` → `0.2.0` (2026-10-22)

### Changed — version strings only (no behavior change)

- The LuaAPI interface version is now **`0.2.0`**: `Engine.version`
  (`src/lua_engine.cpp`), in-game watermark, `API.md`, `docs/FRAMEWORK.md`,
  `PROJECT/CAPABILITIES.md`, `PROJECT/AI_CONTEXT.md`,
  `PROJECT/API_FREEZE_AUDIT.md`, `PROJECT/ROADMAP.md`, `README.md`, and the
  bundled mod manifests (`"requires": ["LuaAPI 0.2.0"]`).
- Rationale: the engine has never made a compatibility promise, so `0.x`
  states that honestly, matching the launcher line (`0.4.0`). A future `1.0.0`
  is the first release that promises stability.
- Deliberately unchanged: historical entries below keep the old `2.0.0`
  wording, the git tag `v2.0.0` keeps its name (tags are immutable; it predates
  the renumber), and mod versions such as `bounty_hunter` `2.0.0` are a
  different namespace.

---

## [Unreleased] - `World.DetonateAt` added: a radiation bullet detonation binding (2026-09-30)

### Added - the engine can now be asked to build a radiation site

- `World.DetonateAt(weaponId, x, y, ownerUnit?) -> boolean, message`
  (`Bullet_DetonateAt`, `src/bindings_techno.cpp`). Creates the weapon's
  projectile through the engine's own `BulletTypeClass::CreateBullet`, sets the
  weapon, places the bullet at the cell's coords and calls `Explode(true)`. The
  engine - and Phobos - then build a complete, correctly initialised
  `RadSiteClass`, which is the only thing that ever draws the vanilla green.
- This is deliberately **not** a reinstated `FireProjectile`. It has no
  per-detonation hook, no bullet array, no missile decoupling and no
  multi-projectile behaviour. One call, one detonation, at one cell.

### Why this is a re-add, and why that is legitimate

`FireProjectile` was deleted on 2026-09-21 with Milestone 10, on the
"no consumer + no unique capability + existing engine alternative" test
(`PROJECT/ROADMAP.md`, `AGENTS.md` API surface discipline). The first criterion
no longer holds: the `radiation` mod is a live consumer, and it has no other way
to reach a real `RadSiteClass` - the engine builds one only on a radiation
bullet detonation, and nothing in the remaining API can cause one. Criteria 2
and 3 are deliberately preserved by keeping the binding as narrow as possible.

### The four conditions, all enforced rather than assumed

Phobos `v0.4.0.2` routes the effect through
`DEFINE_HOOK(0x469150, BulletClass_Detonate_ApplyRadiation)`. Missing any one of
these makes the call a silent no-op, which is precisely how every previous
attempt failed:

1. `GetWeaponType()` must be set - hence the explicit `SetWeaponType`.
2. `RadLevel > 0` on that weapon - checked, and a `RadLevel=0` weapon is
   reported in the log instead of doing nothing.
3. Coordinates inside the usable map area - checked.
4. The bullet needs its Phobos `BulletExt`; the real engine ctor allocates it.

### Lifecycle: `Explode(true)`, not a bare `Detonate`

Disassembled in gamemd 1.001: `Explode` (0x468D80) contains `call 0x4690B0`
(`Detonate`) at 0x469033 and then continues into the removal path. So `Explode`
is the wrapper that detonates and destroys. A bare `Detonate` would leave the
bullet in the engine's array - one leak per call. There is no double-detonation
risk, because the call order is `Explode` -> `Detonate` and never the reverse.
`SetLocation` before `Explode` is required, because `Explode` detonates at the
bullet's own coords.

Status: **IMPLEMENTED and COMPILED** (`729EF1B8`, 13:41:14). Not yet
**RUNTIME VERIFIED** - no match has been played against it.

## [Unreleased] — Forced `HouseClass::Lose()` leaves the game loop (2026-09-26)

### Changed — consumer no longer calls the internal defeat bridge

- `smart_ai` no longer calls `Engine.__SmartAILose` on a house that
  satisfies its surrender condition. New mod flag
  `SmartAI.SURRENDER_ENGINE_CALL`, default **false**; the call is gated,
  not deleted. The C++ bridge (`House_SmartAILose`,
  `src/bindings_house.cpp`) is **unchanged and still compiles** — it is
  simply no longer invoked. It was never public API and has no `API.md`
  entry.
- Rationale: forcing `Lose(false)` on a non-player house made the engine
  leave the game main loop ~90 frames later, at `BorrowedTime` expiry,
  ending the whole match and the process (exit code 0, no crash) with
  every other house alive and undefeated. Reproduced 3/3 in 1-human +
  3-AI matches. `ShortGame` excluded by a separate `shortgame=0` run that
  terminated identically.

### Added — engine finding, recorded for reuse

- `Yuris-Echo/HOUSE_LOSE_FORCED.md` (new): full record, including what is
  explicitly NOT proven. Evidence row in `Yuris-Echo/VERIFICATION.md`.
- Reusable conclusion: **`HouseClass::Lose()` (and by extension
  `FlagToDie` / `Win` / `AcceptDefeat` / `ForceEnd`) must not be called
  from Lua.** These are engine-internal defeat transitions that expect the
  engine's own evaluator to drive them. Forcing one externally duplicates
  the transition with the wrong calling context. This is a standing
  caution for anyone extending the bridge, and it is consistent with the
  pre-existing note in `SURRENDER_PHASE2_SAFETY_SPIKE.md` §2 about
  `DestroyAll*()` producing a "zombie house".
- Control-flow evidence (stronger than correlation, still not a mechanism):
  PRE/POST detour-invocation counters show `max(pre - post) = 1`, final
  `pre == post == 3630`, no PRE heartbeat at 3660, and `POST_STALLED`
  never firing — therefore `g_originalMainLoop()` **returned every time it
  was called**, and the detour was then never entered again
  (classification `HOOK_NOT_ENTERED`).

### Not changed / still open

- No production C++ behaviour changed. The temporary
  `LOSE-PROBE-REMOVE-ME` diagnostic is **still installed** in
  `src/bindings_house.cpp`, `src/lua_engine.cpp` and
  `include/LuaAPI/bindings_house.hpp`; it costs one increment and one
  branch per `MainLoop` invocation and must be removed.
- **Engine mechanism UNKNOWN.** The repository contains no engine
  disassembly and no xref data (YRpp is header-only: 336 `.h` + 1 `.cpp`;
  `HouseClass` exposes no `Update`/`Think`). `CountOtherUndefeatedHumanHouses`
  (`0x5E2BA0`), `ForceEnd` (`0x4FCDC0`), `AcceptDefeat` (`0x4FC0B0`),
  `FlagToDie` (`0x4FC980`) and `Win` (`0x4FC9E0`) have **zero** callers in
  this repository; absence here is not absence in the executable. Naming
  the responsible function requires external analysis of `gamemd.exe`.
- **No new LuaAPI milestone.** Per `AGENTS.md` Milestone Architecture this
  is a mod-side defect; it does not prove an API/framework gap, and the
  affected surface was never a public API.
- Separate open SmartAI bug, unrelated to surrender: the `econSeen`
  belief store is not namespaced per house, so any 2+ AI match logs false
  "killed" events for intact economy and saturates `grudge` to its cap.

---

## [Unreleased] — Beta M1: `house:GetAIDifficulty()` (2026-09-25)

### Added — first Beta-namespace milestone (API only)

- `house:GetAIDifficulty()` (read-only, `src/bindings_house.cpp`):
  returns the house's lobby AI difficulty as `"easy"|"normal"|"hard"`.
  Engine ground truth is reversed (`HouseClass::AIDifficulty`:
  hard=0/normal=1/easy=2) — the binding normalizes it. Returns `nil` on
  read failure so callers fall back. SEH-wrapped; documented in
  `API.md`. Decision record: `PROJECT/DECISIONS.md` (2026-09-25).
- Evidence: IMPLEMENTED + BUILT (Release build deploys
  `LuaAPI.dll`). Live verification pending (needs a fresh match on
  the rebuilt DLL).

---

## [Unreleased] — dynamic_fow v0.9.25 native Reshroud driver (2026-09-29)

### Added — mod + binding (shipped in commit `1f38812`)

- New binding `World.NativeReshroud() -> boolean`
  (`src/bindings_techno.cpp`): SEH-wrapped call of the engine's own
  `MapClass::Reshroud(CurrentPlayer)` (YRpp 0x577AB0). POD-only frame;
  returns `false` when the player house is absent or the call faults.
- `dynamic_fow` native driver mode (`NATIVE_RESHROUD=true`,
  `NATIVE_INTERVAL=150`): whole-map `Reshroud` on a frame timer instead
  of per-cell Lua writes; vanilla reveal restores sighted ground.
  Guard/hysteresis/trail machinery keeps running as observation
  (meters still validate); without the binding the mod falls back to
  the per-cell path (`World.SetCellShrouded` +
  `World.FlushShroudRedraw`) unchanged.

### Verification status — headless only; live match PENDING

- Headless (fresh, 2026-09-29): `dynamic_fow_test.lua` 39/39 —
  driver fires on its frame timer, per-cell writes stay OFF while the
  driver is bound, mock `Reshroud` blackens unseen ground, failure
  re-arms next interval, fallback intact; evidence line
  `[DFOW] NATIVE f=1200 reshroud=true`. Harness pins updated from the
  pre-v0.9.14 crisp-default behavior to shipped semantics (6 stale
  failures fixed).
- Docs aligned to the shipped feature: `mod.json` 0.9.14 → 0.9.25
  (+ RU description), mod README (native-driver section, knob row,
  `NATIVE` meter, pending-live note), `API.md` reference entry for
  `World.NativeReshroud` (extras-style verification disclosure).
- Probe run (pre-commit, 2026-09-29 01:49): `NATIVE-PROBE mode=1
  under=(54,85):0->0 far=(64,82):0->1 fault=0` — binding works in
  engine, effect persists, no fault.
- **Live match on the committed driver mode: NOT RUN → INCONCLUSIVE.**
  The only available `LuaAPI.log` predates the final v0.9.25 edit and
  contains no `NATIVE f=` driver lines.

## [Unreleased] — Project version 2.0.0 Beta (2026-09-22)

### Changed — version references only (no behavior change)

- One public version `2.0.0`: in-game watermark
  (`src/lua_engine.cpp`), `Engine.version`, `API.md`,
  `docs/FRAMEWORK.md`, `PROJECT/CAPABILITIES.md`,
  `PROJECT/AI_CONTEXT.md`, `README.md` (stage Beta, release tag,
  API line), `PROJECT/ROADMAP.md` header, freeze-audit
  `Engine.version` row. `v1.0.0`/`1.1.0` remain cited only as
  history. Untouched: launcher UI `1.3`, mod-manifest defaults,
  mod versions, YR `1.001`, Ares/Phobos refs, third-party code.

---

## [Unreleased] — E1 mod Update errors surfaced (2026-09-22)

### Fixed — loader only (`scripts/init.lua`, no C++/API/lifecycle change)

- Root cause: per-mod `pcall` `err` discarded — broken mods failed
  silently, contradicting the documented log-debugging workflow.
- Fix: first occurrence per distinct message logs
  `[LuaAPI] Mod '<name>' Update error: <msg>` through the existing
  `print`→`LuaAPI.log` path (dedup prevents per-frame log floods);
  pcall isolation and dispatch order unchanged.
- Verification: HARNESS 10/10 (`loader_update_error_test.lua`;
  pre-fix loader fails exactly the error asserts) + STATIC + syntax.
  No native rebuild (Lua-only; game reads `scripts/` live).
  **Resolution — E1: PASS (log-verified + user-observed):** live log
  shows exactly one named `E1_RUNTIME_PROBE` error line with healthy
  mods continuing to session end. E1 CLOSED.

## [Unreleased] — Beta documentation audit (2026-09-22)

### Fixed — documentation only (no code)

- Tutorial: SpawnUnit example used non-firing table-method
  `MyFirstMod.OnScenarioStart` → global form + warning; Quick
  Reference `TakeDamage(amount, [warhead])` optional arg,
  `SetHealthRatio(percent)` 0–100 note; log-path stated
  (`LuaAPI.log` next to `LuaAPI.dll`) in README + tutorial.
- Freeze-audit corrections: `OnScenarioStart`/`GetWaypoint`
  Blocked→Experimental (M1/M2 user-observed); stale F6-strip and
  Gate-1.3-pending qualifiers updated.
- Full report: `PROJECT/DOC_AUDIT_BETA.md` (PASS/FIXED/GAPS/
  classification/blockers/BETA-ready).

### Found, not fixed (implementation blocker E1)

- Per-mod `Update` errors are swallowed by `scripts/init.lua`
  (`pcall` `err` discarded) — contradicts the documented
  log-debugging workflow. One-line fix recorded in the audit;
  loader code untouched per documentation-audit scope.

## [Unreleased] — M3/M4 API documentation fixes (2026-09-22)

### Fixed — documentation only (`API.md`, no code)

- M3: `game:GetWaypoint` / `game:GetUnitsInRadius` headers corrected
  to dot form (plain C functions — colon calls error). Full-header
  scan: the only two wrong headers; `house:`/`unit:` colons verified
  correct (metatable methods).
- M4: `OnTick(frame)` added to the Callback Model as a loader-owned
  Internal dispatcher (C++ → global `OnTick` → per-mod `Update`);
  mods must not replace the global.
- Same-class scan (Scatter/TakeDamage/SpawnUnit/MarkBounty/IronCurtain
  signatures, param counts, return shapes, examples): no further
  mismatches found.

## [Unreleased] — M2 real GetWaypoint lookup (2026-09-22)

### Fixed — stub replaced with engine lookup (`src/bindings_techno.cpp`)

- Root cause (API Freeze Audit M2): `game_GetWaypoint` ignored its id
  and returned constant origin `{0,0}`.
- Fix: real lookup via YRpp-pinned `ScenarioClass::IsDefinedWaypoint`
  (`[0..701]`) + `GetWaypointCoords` (established interface, no new
  reverse-engineering). Returns `{x, y}` map cells, or `nil` for
  out-of-range/undefined ids or no live scenario. Engine contact in a
  tiny SEH helper (C2712); no caching, so inherently reset-safe. The
  phantom `cell` field of the stub is gone — the documented `{x, y}`
  shape holds. Same function serves `World.` and `game.` twins.
- Scaffolding: `scripts/mods/waypoint_probe/` (inactive by default;
  logs one `[WPPROBE]` block per match, incl. invalid ids and a
  menu → second-match re-probe).
- Verification: BUILT (Release, exit 0) + STATIC + probe syntax. No
  headless harness possible (native Scenario state unmockable — same
  class as QueueUnit). **Resolution 2026-09-22 — M2 GetWaypoint: PASS
  (user-observed):** `waypoint_probe` verified in two in-process
  matches; valid waypoint coordinates matched the map; invalid IDs
  returned nil. No log on disk — user-observed, not log-verified.

### Fixed — loader order only (`scripts/init.lua`, no C++/API/gameplay change)

- Root cause (API Freeze Audit M1, confirmed in source): empty global
  defaults for `OnScenarioStart`/`OnUnitDestroyed` were defined AFTER
  the mod require loop, wiping any file-scope handler a mod set. C++
  frame-1 dispatch then called the loader's empty default.
- Fix: defaults moved BEFORE the require loop (last-write-wins = mod
  wins). `OnTick` stays loader-owned after the loop. Documented
  file-scope pattern now works as taught; no usage change.
- Scaffolding: `tools/tmp/loader_scenario_start_test.lua` (6/6 PASS on
  fixed loader; 4/6 with exactly the M1 asserts failing on the pre-fix
  loader — sensitivity proven) and `scripts/mods/scenario_start_probe/`
  (live marker mod, NOT in `active_mods.txt`).
- Verification: HARNESS (6/6) + STATIC + syntax. **Resolution
  2026-09-22 — M1: PASS (user-observed):** `scenario_start_probe`
  fired per match across three in-process matches (menu returns
  between); no crash, no stale state. No log on disk — user-observed,
  not log-verified.

## [Unreleased] — Gate 1.3 per-match session reset (2026-09-22)

### Fixed — session lifecycle (`src/lua_engine.cpp`, `src/bindings_techno.cpp`)

- Root causes (source audit, this session): `ResetSession()` had zero
  callers (VM created once per process via `std::call_once`), so
  `g_houseCache` and all mod/callback/native-registry state leaked
  across matches. Wiring it as-is would have broken Lua permanently:
  the consumed `once_flag` could never re-fire, leaving `g_L == nullptr`
  forever after the first reset.
- Fix (lifecycle only, no gameplay/API/framework changes):
  - `Hooked_MainLoop` tracks `s_wasInMatch` + `s_lastScenario`
    (`ScenarioClass::Instance`) and calls `ResetSession()` on
    match → menu transition or mid-session scenario swap. Savegame
    loads within one scenario do NOT reset native state (mods keep
    their frame-backwards guards).
  - Lazy VM init is re-initializable (`if (!g_L)` replaces
    `std::call_once`): the next in-match frame rebuilds the VM and
    re-runs `scripts/init.lua`, so each match starts fresh.
  - `ResetSession()` now also clears the scenario-start /
    unit-destroyed ref vectors (were pre-damage only), timed-disable
    entries `ClearDisabledObjects()` (raw `TechnoClass*` + stale
    expiry frames), and key edge state `ClearKeyPrevState()`.
    Reset body touches no live engine objects (registry clears +
    `lua_close`; type-field restores are SEH-guarded).
- Verification: BUILT (Release, MSVC Win32, only pre-existing YRpp
  C4731 warnings) + STATIC (grep: `g_engineOnce` gone, two live
  reset call sites, both clears wired). RUNTIME PENDING — Gate 1.3
  stays OPEN until the multi-match protocol below produces a fresh log:
  Match 1 → menu → Match 2 → menu → Match 3 → exit → relaunch →
  Match 4, checking fresh VM/init per match, clean house cache, no
  cross-match mod/callback/mark state, no stale userdata access, Lua
  functional throughout.

## [Unreleased] — Bounty-overlay crash fix (2026-09-22)

### Fixed — `src/barrel_pitch.cpp` (draw path only, no gameplay change)

- Root cause (confirmed by user observation + code inspection): the bounty
  overlay painted on BOTH Primary and Composite surfaces — the "two
  rectangles" seen at crash time. The 2026-09-22 crash session faulted
  with our Primary surface pointer in `EBX` (`0x0D5A3570`).
- Fix: Composite-only painting (Primary solely as null-fallback) + one
  paint per unit per logical frame (double-draw ghost guard,
  `s_paintedFrame`, pruned with the mark). Belt-and-braces comments
  updated. `DrawText`/`DrawRect` signatures verified against
  `third_party/YRpp/Surface.h`; detour reads remain SEH-guarded.
- Verification: clean Release rebuild + redeploy (BUILT + STATIC).
  Live confirmation pending: one rectangle expected, no crash on the
  bounty session. Gate 1 item 4 stays OPEN until then.

## [Unreleased] — Milestone 10 removal (2026-09-21)

### Removed — multi-turret & advanced combat stack

- Deleted `src/sub_turret.h/.cpp` (`SubTurretManager`: sidecar state,
  split-targets, split-salvo, spawned-missile decoupling, tracer fire,
  primary-target management, draw-hook stub).
- Deleted `src/event_hook.h/.cpp` (disabled `ActiveClickWith`
  interception; override map always empty, `Update()` no-op).
- Deleted `src/bullet_hook.h/.cpp` (`Detonate` hook; impact events were
  TRACE-logged only, zero Lua consumers).
- Removed Lua bindings: `AddSubTurret`, `GetSubTurretCount`,
  `GetSubTurret`, `SetSubTurretTarget`, `FireSubTurret`,
  `ClearSubTurrets`, `SetSplitTargets`, `FireSplitSalvo`,
  `FireProjectile`, `game.GetEventHookOverrideCount`,
  `game.ClearEventHookOverrides`.
- Unwired per-frame work: `SubTurretManager::UpdateAll()` (full-array
  `SpawnManager` sweep every logical frame), `EventHook::Update()`,
  `BulletHook` impact drain, `BulletHook::Install()` /
  `EventHook::Install()`; `ResetSession()` entries dropped.
- Kept: `IronCurtain` (standalone, synchronous), `WeaponOverride`,
  `BarrelPitch`/bounty overlay, all traps in `docs/AGENTS.md` + §9 of
  `docs/ENGINEERING_LESSONS.md` (engine facts + do-not-rehook guard).
- Reason: zero consumers in `scripts/` (verified by repo-wide grep);
  per-frame sweep + per-detonation hook overhead on the game thread.
  History preserved in git; docs (`API.md`, `README.md`, `TUTORIAL.md`,
  `CAPABILITIES.md` Case Study 4, `ROADMAP.md` M10) carry REMOVED banners.
- Verification: STATIC (code inspection) + BUILD (below). No live-match
  run for a deletion; affected Lua surface had no consumers to regress.

## [Unreleased] — Full documentation synchronization pass (2026-09-20)

### Fixed — documentation now matches source; no runtime behavior changed

- `OnUnitDestroyed`: corrected everywhere from "dispatched every frame with
  `(nil, nil)`" to never-dispatched (contract without invocation —
  unreachable C++ dispatch branch, no native death hook). Touched: `API.md`
  (Callback Model), `scripts/init.lua` comment, `docs/TUTORIAL.md` (2×),
  `README.md` (Event Model), `PROJECT/ROADMAP.md` (M7 audit note, Gates
  7.1/7.2), `PROJECT/GATES.md` (items 1/6, Gate 2 gaps), `Yuris-Echo/MODDB_ALPHA_RELEASE.md`
  (2×), `Yuris-Echo/FEASIBILITY_TRIAGE.md`.
- `OnScenarioStart` accuracy: it DOES fire (global, logical frame 1) —
  corrected the lumped "not wired" wording in `docs/FRAMEWORK.md`.
- Absent-module honesty: `scripts/framework/init.lua`
  (`Framework.update`/`enableUnitEvents`/`unit_created`/`unit_destroyed`)
  does not exist; actual emitters are `combat_unit_invalidated` /
  `combat_state_changed`. Corrected in `docs/FRAMEWORK.md`,
  `PROJECT/ROADMAP.md` (M14 context, Gate 14.6), `PROJECT/CAPABILITIES.md`
  (Case Study 6 recipe now uses leaf requires; no UnitController module —
  `unit_controller.lua` returns the TacticalPatrol demo).
- Absent-mod honesty: `multi_turret_battleship`, `miner_safety`,
  `tesla_overload`, `patrol_demo`, `dynamic_objective_defense`,
  `debug_console` are not under `scripts/` (stale copies of three survive
  under `build/`). Annotated in `PROJECT/CAPABILITIES.md` (Case Studies
  4/5), `PROJECT/ROADMAP.md` (Gates 10.4/12.1/12.2/14.7/14.8),
  `Yuris-Echo/FEASIBILITY_TRIAGE.md`, `Yuris-Echo/MODDB_ALPHA_RELEASE.md` (Small 3),
  `Yuris-Echo/MODS.md` (new catalog entries), showcase docs (current-status
  notes; history preserved, nothing rewritten).
- `smart_ai` accuracy: 232-line rally + capture-guard MVP (restart guard
  present), NOT squads/officers/escorts — rewrote
  `scripts/mods/smart_ai/HOW_TO_USE.txt`; synced
  `Yuris-Echo/FEASIBILITY_TRIAGE.md`, `Yuris-Echo/MODDB_ALPHA_RELEASE.md` exclusions.
- README: Quick Start no longer enables inert `bounty_hunter` /
  archived `shield_overload`; table-method `OnScenarioStart` examples
  fixed to dispatched forms; `PrintMessage` color-arg removed; added an
  explicit "What Should Users NOT Expect Yet?" section.
- `PROJECT/CAPABILITIES.md` Case Study 3: recipe fixed to global callback
  + percent-scale `SetHealthRatio(35)` + archive path.
- `PROJECT/GATES.md` Gate 2: the third live-verified system is the
  (archived) `multi_force` squads, not current SmartAI.
- `docs/AGENTS.md` status: Milestone-10 record replaced with the Gate 1
  PARTIAL / feature-freeze / DU-1-next state per `PROJECT/GATES.md`.
- `PROJECT/AI_CONTEXT.md`: current research → DU-1 audit.
- `IDEAS.md` created (did not exist): Events/Queries/Lua hypothesis as
  Status IDEA / COMMUNITY REVIEW REQUIRED / Implementation NONE, with a
  created-now provenance note; no invented history.
- Verification: docs-only. Gate statuses unchanged (no PASS invented).
  `git status` shows documentation/comment/config-note edits only —
  no C++, Lua runtime, EventBus, mod-logic, or hook changes.

---

## [Unreleased] — injector.exe launcher reskin (v1.3)

### Changed — `src/injector_gui.cpp` (+`CMakeLists.txt`: msimg32), launcher only

- Brand: drawn λ monogram + `LUA ENGINE` wordmark + `v1.3` chip in the
  sidebar (was: flat bar + plain text).
- Hero: flat surface card (cover art removed per feedback — it fought the
  headline for attention); status + icon buttons kept.
- Hero actions: icon+label buttons (play / inject-arrow / CnCNet diamond
  vector glyphs, hand-drawn — no icon font dependency).
- Stat tiles: 24pt bold numbers + uppercase micro-labels.
- Mod rows (64px): hash-colored initial avatar, two-line name +
  description, version text, ВКЛ/ВЫКЛ pill, amber conflict dot on the
  avatar; author moved to the inspector.
- Inspector: 40px avatar header, version·author line, status + problems
  chips, power-glyph toggle button.
- Empty states: circled `?` / `×` marks + centered copy (mods list,
  no-results, inspector).
- Disabled buttons explain themselves: hover tooltip with the reason
  (no DLL / launch first / already injected / no unsaved changes),
  600 ms dwell, auto-hide on leave/click/wheel.
- Perf: conflict pairs computed once per list paint and passed into rows
  (was: recomputed per row).
- Verification: clean Release build, GUI startup + Dashboard/Mods
  screenshots reviewed (art, glyphs, avatars, chips, inspector all render;
  no crashes, process killed cleanly). No gameplay code touched.

## [Unreleased] — injector.exe launcher bugfix pass (v1.3)

### Fixed — `src/injector_gui.cpp` (launcher only, no gameplay impact)

- Dashboard "Problems" tile ignored mod conflicts (`return n + 0`); now
  counts conflict pairs + missing `main.lua`. Added "+N more" overflow line.
- Hero layout: the third (CnCNet) button overlapped the headline by ~150px
  even at default width. Headline now spans full width; the three actions
  share one responsive row. Taller hero, default window 1100x740, min 840x600.
- `DoLaunchGame` injected synchronously on the UI thread when the game was
  already running (visible freeze + unused handle); now reuses the async
  attach path. Launch result (incl. process name) travels in a heap
  `LaunchResult`, replacing the cross-thread `g_pendingGameName` global.
- Headless modes were broken: the GUI async launch was fired and the process
  exited ~500ms later, killing the worker before injection; `--noinject`
  (`g_skipInjection`) was parsed but never read, and `--withcncnet` behaved
  like a vanilla launch. New synchronous `RunHeadlessLaunch` /
  `RunHeadlessCnCNet` block until game exit and honour both flags.
- `SetProcessDpiAwarenessContext` was resolved from shcore.dll (always
  failed, silent fallback to system-DPI); now resolved from user32.dll.
  `g_hwnd` is set in `WM_CREATE` (first layout used fallback DPI before)
  and layout is recomputed after font creation.
- `WM_PAINT` crashed/garbled when minimized (0x0 bitmap); now guarded.
- `InjectDllIntoProcess`: null `LoadLibraryW` check, access-denied hint
  (run as administrator), and no `VirtualFreeEx` on injection timeout
  (the remote thread may still read the path buffer — freeing it risked
  crashing the game).
- `LogLine` is now thread-safe (SRWLOCK); tick counters are `ULONGLONG`
  (32-bit truncation broke the 120s/15s waits at tick wrap).
- Inspector bottom/middle buttons ran the identical "open main.lua" action;
  now bottom toggles enable/disable, middle opens `main.lua`, top opens the
  folder. Context menu deduplicated to the same three distinct actions.
- Cursor: hand shown for the CnCNet button and language switch; search /
  apply / inspector hover gated to the Mods view; mouse wheel no longer
  scrolls the hidden Mods list from other views.
- Keyboard: Up/Down move mod selection, Space toggles enable (with
  scroll-into-view), Ctrl+V pastes into search (128-char cap also applies
  to typing). Drag-reorder keeps selection on the dragged mod.
- Stale failure banners are cleared when a new launch/inject starts; failed
  launches now show the injection error text.
- Verification: `cmake --build build --config Release --target injector`
  clean, `injector.exe` redeployed to game dir, GUI startup smoke-tested
  (process alive, killed cleanly). No gameplay code touched — no match
  verification required.

## [Unreleased] — Command Authority Neutral/Special exclusion (Fix A)

### Fixed — Command Authority no longer treats Neutral/Special as combat houses

- `scripts/mods/command_authority/main.lua`: new `NON_COMBATANT =
  { Neutral = true, Special = true }` set with `isCombatHouseName` /
  `isCombatHouse` helpers, enforced at CP seeding, kill-earner selection
  (`nearestHostileUnit`), fallback kill-split, the Director spend loop, and
  retaliation schedule + execute. Neutral/Special can no longer earn CA
  command points, receive Director reinforcements/repairs, or source
  retaliation. Human/AI combat-house behavior unchanged.
- Verification: existing harness `tools/tmp/command_authority_test.lua`
  44/44 PASS unchanged; new `tools/tmp/command_authority_neutral_test.lua`
  36/36 PASS. Status: code verification only — live-game verification
  pending a real match (harness PASS is not a live-game claim).

### Fixed — Command Authority frontline spawn validation (placement fix)

- `scripts/mods/command_authority/main.lua` (`powerReinforce` + helpers):
  `lastKillPos` stays the primary frontline source, but the victim cell is
  validated before use. Enemy eco contact (harvesters `SMIN/HARV/CMIN`,
  refineries `YAREFN/NAREFN/GAREFN` within 5 cells), any enemy building
  within 2 cells, or 3+ enemy combat mobiles within 5 cells displaces the
  point ~8 cells toward own forces (existing `force=true` + terrain spiral
  handle passability); if still contested, the own-force centroid is used.
  Normal contested frontline (1–2 enemies, no eco contact) still spawns
  exactly at `lastKillPos`. Deterministic (ID-ordered, pure arithmetic, no
  RNG/clock). No `Attack`/move/teleport after spawn; `SpawnUnit`,
  targeting, LuaAPI/C++ untouched.
- Verification: new `tools/tmp/command_authority_frontline_test.lua`
  30/30 PASS (safe point, eco displacement, army displacement, normal
  frontline preserved, centroid fallback, symmetric Human case); existing
  44/44 and 36/36 suites still green. Status: code verification only —
  live-game verification pending a real match.

## [Unreleased] — SmartAI capture-aware valuables guard (MVP)

### Implemented (Lua-only, `scripts/mods/smart_ai/main.lua`)
- New guard section: high-value own units (`VALUABLE_TYPES`, default
  `APOC` + `HTNK` — the latter added after a live-observed capture)
  avoid lone exposure to observable vanilla mind-control threats
  (`CAPTURE_THREATS`: `MIND` live-observed earlier, `YURIPR` confirmed
  live this session in census, `YURI` rules/wiki ID; Hijacker ID
  unconfirmed and Chaos Drone (frenzy, not capture) excluded).
- Rule shape `valuable + hostile capturer-type within 9 cells +
  exposed (>4 from own centroid)` → single `MoveTo` toward own group
  (transition-only + 600f refresh, never yanks engaged units); threat
  clearance releases silently. Owner flips by tracked ID are logged as
  observations only (possible vanilla capture/mind-control) and drive
  no decisions. Frame-backwards restart guard included (mod-local;
  C++ `ResetSession` untouched).
- Vanilla mechanics untouched and unimplemented: no capture logic,
  no new bindings, no Ares/Phobos changes. Formulation: LuaAPI lets
  SmartAI reason about and react to existing vanilla mechanics.
- `Nuclear Truck` / `Livya` IDs do not exist anywhere in this repo
  (verified by repo-wide search) — treated as external/custom context;
  the guard is type-parameterized so those IDs slot into
  `VALUABLE_TYPES` when supplied by their defining mod.

### Verification
- Harness `tools/tmp/smartai_capture_test.lua`: 15/15 PASS (no-threat
  preservation, type-specificity incl. close-Rhino negative,
  with-group exemption, churn-free repetition, flip observation w/o
  decisions, restart reset, flank-rally regression, engaged-unit and
  out-of-envelope exemptions).
- Live (11-min headless Dannath match, SmartAI enabled, stack
  otherwise default): Scenario A PASS — zero pullback lines, match
  normal, rally intact; flip observer fired ×4 live
  (`HTNK`/`HTK`/`HTNK`/`E2` Africans→YuriCountry); `YURIPR` confirmed
  live in census. Scenario B (pullback decision) NOT triggered —
  no lone idle valuable co-visible with a capturer in-window.
- Status: implemented + source verified + harness verified; live
  PARTIAL (detection/observation live, decision live-pending). NOT
  claimed verified/live-ready. No ForceGroup exists in SmartAI
  (stability question moot); zero guard orders issued live (zero
  churn by construction); mod stack restored after the run.

## [Unreleased] — Milestone 16: Dynamic Barrel Elevation (logic complete)

### Added 2026-09-20 — automatic barrel elevation runtime (M16 logic closed)

- `src/barrel_pitch.h/.cpp`: `UnitClass::DrawAsVXL` (0x73B470) MinHook detour
  with draw-time `TechnoTypeClass::FireAngle` swap-and-restore (single-draw,
  unconditional restore); distance-based AUTO pitch (8–55° over 4–14 cells)
  computed natively per draw for player AND AI units; global switch
  `Engine.SetBarrelPitchAutoAll`, per-unit `SetBarrelPitchAuto`, manual
  `SetBarrelPitchOverride`, diagnostic `GetBarrelPitchAutoCount`;
  persistent type-field write path used for the decisive static experiment.
- `scripts/mods/barrel_elevation_diag`: fully automatic mode (user request,
  zero hotkeys) — global AUTO enabled at match start and re-asserted per
  second, per-second heartbeat with live angle samples, plus a keyless HVA
  frame-cycler walking every multi-frame-turret unit through its pose frames
  every 2 s (TS elevation mechanism via `SetTurretAnimFrame`).
- Techno bindings (Gate 1): `unit:GetTurretAnimFrame`,
  `unit:SetTurretAnimFrame`, `unit:GetTurretAnimFrameCount`; one-shot
  turret-HVA FrameCount scan logged per session (`[M16] HVA scan`).

### Verified 2026-09-19/20 — M16 evidence trail (5 sessions)

- Gate 1: HVA scan measured all 85 stock unit types — 15 voxel turrets,
  exactly ONE multi-frame (YTNK, 2 frames); key-driven frame control accepted
  and held against engine rewrites.
- Gate 2B: per-draw FireAngle swap executed 86+ times with correct values and
  zero SEH; persistent 45° type-field hold across 16+ s — **no visible effect
  on stock HTNK in either case**.
- **Root cause identified (2026-09-20):** stock YR vehicles fuse turret and
  barrel into one voxel; `FireAngle` only rotates a separate barrel voxel
  (ModEnc; Cranium [CCO]). Negative results are asset-explained, not an
  engine limit — M16 logic is complete and re-activates automatically on an
  asset with a separate barrel voxel / multi-frame turret HVA.

---

## [Unreleased] — Milestone 14: Lua Gameplay Framework + Runtime Research

### Verified 2026-09-10 — M14.1 live proof (victim-centric v2)

- `target_reselect` rewritten attacker-centric to victim-centric: HP drop on
  a player harvester/refinery triggers evaluation; AA threat scanned around
  the victim; each attacker holding it is redirected via native
  `unit:Attack` with `GetTarget` read-back; one evaluation per siege phase
  (150-frame cooldown).
- Live trail: VICTIM (hp drop) → SCAN (threat 2.00, HTK/+1.0 x2) → AA →
  8x RESELECT (HARV→SCHP, then HARV→HTNK tank), all `accepted=true` with
  matching read-back, zero errors. Cooldown spacing (160 frames) respected.
- AA table corrected against community docs + live logs: Flak Track = HTK,
  Flak Trooper = FLAKT, Flak Cannon = NAFLAK (art/UI names are not TypeIDs).
- M14.1 research half closed; M14.2 (Ares/Phobos comparison) and M14.5
  (community challenge) still open. Milestone 14 stays open.

### Fixed 2026-09-10 — match-restart freeze

- Root cause: `seekSquads` re-issued `MoveTo` to every squad member every 5
  frames with per-order INFO logging (46K+ lines/session), starving the game
  thread. Fix: destination-memory throttle + per-order `[Nav]` logs demoted
  to DEBUG + `g_lastFrame` resync on frame-counter restart. Verified: log
  stays small, no freeze across matches.
- Drive-by: 64-bit distance math in `GetUnitsInRadius` (lepton overflow).

### Added 2026-09-11 — launcher CnCNet support

- Multi-name game detection (`gamemd.exe`, `gamemd-spawn.exe`) across GUI
  detection/inject paths; vanilla launch flow unchanged.
- New hero button **CnCNet**: launches the CnCNet client/package entry
  (`CnCNetYRLauncher.exe`, `Resources/clientdx|clientxna|clientogl.exe`),
  waits for the spawned game plus hook-host modules (Ares/Phobos/
  CnCNet-Spawner, bounded, headless policy), then auto-injects.
- Verified live under Syringe + Ares + Phobos + spawner: all signatures OK,
  all hooks `MH_OK`, both mods loaded.

### Changed — runtime verification environment

- From 2026-09-11, live verification runs under the CnCNet spawner only
  (Syringe/Ares/Phobos coexistence verified 2026-09-10).

### Changed — runtime research direction (upstream, 2026-09-06)

- **Milestone 14 direction:** shifted from building a general Lua-side gameplay framework toward finding the real runtime boundary between LuaAPI and Ares/Phobos.
- **Research focus:** programmable runtime decision-making is now the primary hypothesis.
- **AI research:** target selection, information and memory, multi-AI coordination, dynamic alliances, and event-driven behaviour are candidate areas.
- **Comparison rule:** candidate behaviour must first be tested against Ares/Phobos and classified as naturally supported, workaround-heavy, or lacking a suitable existing model.
- **API strategy:** defer broad API cleanup or removal until a real runtime capability boundary is established.
- **Community validation:** concrete runtime examples should be challenged against experienced Ares/Phobos modders instead of relying on theoretical comparisons.

### Research Candidates (not verified capabilities)

- AI target selection that reacts to changing game state.
- Runtime observations with timestamps and changing confidence.
- Several AI controllers operating as one coordinated side.
- AI alliance changes during a match.
- Runtime systems such as Empowerment-style accumulation.

### Verified 2026-09-09 — Gate 14.8 SHOWCASE VERIFIED

- **Multi-force squads live:** 4 sessions, 245 recruits, 166 CONTINUE,
  125 CHANGETARGET, 138 RETREAT, 26 DISENGAGE; independent per-squad decisions,
  movement tracks, wipe-and-refill. Zero `FRAMEWORK-ERR` after the integer-cell
  centroid fix; zero neutral/civilian targets; zero MCV drafts. Consumer:
  Smart AI squads. Accepted caveat: base defense off (balance decision).

### Added — framework + first experiment (2026-09-04)

- **Runtime AI target-reselection experiment** under
  `scripts/mods/target_reselect/`: tests the architecture
  `Game state → Lua observes → Lua decides → engine executes` by reselecting an
  AI unit's target based on a live anti-air-threat signal near its current
  target, then reading back `unit:GetTarget()` to confirm the engine accepted
  the new target. Signal computed only from existing primitives (no new native
  binding); decision is generic (no unit-name branch).
  - **Verified (deterministic harness 8/8):** observe → decide → act → read-back.
  - **Remains a hypothesis (live YR pending):** whether the vanilla AI house does
    not immediately re-select its own target afterward. See
    `PROJECT/RUNTIME_BOUNDARY.md`.

- **Lua Gameplay Framework** under `scripts/framework/` — a composable,
  Lua-side abstraction layer on top of the existing native bindings (no new C++).
  - `event_bus.lua` — callback-safe pub/sub (M14.1): multi-listener,
    insertion-ordered dispatch, error isolation, safe mid-dispatch mutation,
    no retained engine references.
  - `timer.lua` — logical-frame scheduler (M14.2): `after`/`every`/`at`,
    cancellation, idempotent isolation, no native hooks.
  - `query.lua` — gameplay query helpers (M14.3): `enemies_in_range`,
    `friendlies_in_range`, `nearest_enemy`, `nearest_friendly`,
    `units_by_house`, `units_by_type`, `units_matching`, `is_enemy`, `is_ally`.
  - `task.lua` — minimal multi-step primitive (M14.4): `MoveTo`/`Attack`/`Wait`/
    `Fn` nodes, `Sequence`/`Loop` composites, task lifecycle states.
  - `unit_controller.lua` — one-unit control (M14.5): `move_to`/`attack`/
    `patrol`/`stop`/`task`/`update`, tracks the unit by id and re-resolves it.
  - `init.lua` — integration entry point (M14.6): `Framework.update(frame)`
    driver + opt-in unit event tracker emitting `unit_created` (valid userdata)
    and `unit_destroyed` (id + value snapshot).
  - `util.lua` — shared safe predicates/logging.
- **`tactical_patrol`** showcase (M14.7) demonstrating framework composition:
  patrol → detect (Query) → attack (UnitController) → resume patrol.

### Notes

- Framework logic verified with a deterministic Lua 5.4 harness (event ordering,
  timer cadence, query filtering, task lifecycle, controller engage/resume).
  In-game runtime verification against Yuri's Revenge 1.001 is pending.
- No native bindings were added, removed, or renamed; the framework is opt-in
  and additive, so existing mods are unaffected.
- M13 (native event restoration) remains open; the framework drives itself from
  `Update()` and does not rebuild the native event system.

---

## [0.2.0] — Milestone 2: Engine Hook & HUD Integration

### Changed

- Corrected the MainLoop hook target to `Unsorted::MainLoop` at `0x55D360`.
- Corrected the detour calling convention to `void __fastcall()`.

### Added

- `Engine.PrintMessage(text)` through `MessageListClass::PrintMessage`.
- First-fire hook verification logging and MinHook status reporting.

---

## [0.1.0] — Milestone 1: Runtime Foundation

### Added

- CMake Win32 build with static CRT (`/MT`) for all targets.
- `injector.exe` with remote-thread DLL injection and dynamic DLL path resolution.
- Rotating `LuaAPI.log` logging with 5 MB × 3 retention.
- Lua engine bootstrap on the main game thread.
- Redirected Lua `print` output to the project log.
- Automatic deployment of built binaries to the game directory.

---

## Versioning Notes

- `v1.0.0` remains the current **production release baseline**.
- `1.1.0` represents the current API/development line associated with Milestone 10 core, completed Milestone 11 tooling, and Milestone 12 development.
- Milestone 11 is engineering-complete, but full two-client online multiplayer validation is not claimed.
- Milestone 12 is development work and must not be described as production-complete until separately verified.
- `PROJECT/ROADMAP.md`, `PROJECT/CAPABILITIES.md`, and `API.md` should be updated alongside significant API or milestone changes to keep documentation synchronized.

## 2026-09-26 — read-only fog-of-war readout (LIVE VERIFIED) + `OnScenarioStart` defect confirmed

**Added**
- Three **read-only** fog bindings in `src/bindings_techno.cpp`, registered on
  `World`: `GetFogState(x,y)`, `IsLocationShrouded(x,y)`,
  `GetFogRegion(x,y,w,h)` (packed byte-per-cell string; 512×512 cap).
  Ground truth is `MapClass::IsLocationShrouded` @ `0x00586360`, i.e. the exact
  bit the engine itself tests. No setter, by design — granting vision is
  "fake vision" and is out of scope per `Yuris-Echo/FEASIBILITY_TRIAGE.md:268`.
- New mod `scripts/mods/fow_overlay/` — character-map HUD, per-region
  ever-seen memory, hotspot estimate. HUD off by default (`V` toggles) because
  a 19-line block at the scan cadence would flood the message list.
- `API.md` § "World — Fog of War / Shroud"; `docs/research/SHROUD_RCA.md`;
  `scripts/mods/README.md` §9; `scripts/active_mods.txt` entry.

**Verified**
- Harness `tools/tmp/fow_overlay_test.lua` 44/44; no regression across the other
  21 harnesses.
- **Live 2026-09-26 15:31–15:38**: 390 scans, 0 errors, 0 warnings. Shroud/visibility
  read is LIVE VERIFIED, including that a cell never re-shrouds (0/213 at fixed
  origin). `fog%`/fog-layer fields remain INCONCLUSIVE.

**Fixed**
- `fow_overlay` no longer depends on the `OnScenarioStart` global (v0.1.1). It
  initialises lazily from the first `Update`.

**Found, NOT fixed — needs a decision**
- `OnScenarioStart` is **never dispatched**: `src/lua_engine.cpp:1046-1048` requires
  `g_scriptReady && Unsorted::CurrentFrame == 1`, and scripts become ready a
  frame or two later, with no retry and no `ResetSession` caller. Live-confirmed
  (0 START lines in a 7.5 min session). `scripts/init.lua:67` additionally
  installs an empty global stub before the `require` loop. No milestone created
  — reporting only.

### Follow-up, second live session (2026-09-26 16:06–16:12)

- **Reproduced** the shroud read independently: 352 scans, 0 errors, 0 warnings;
  shroud rose **0/189** times at a fixed origin. Live status confirmed twice.
- **`[FOW] START` now prints** — the v0.1.1 lazy-init fix works in a real match.
- **`V` toggle exercised live** (`[FOW] TOGGLE on`).
- **Fixed a defect of mine:** `F5` force-scan was documented in `HOW_TO_USE.txt`
  and `mod.json` since v0.1.0 but never implemented (only the `V` handler
  existed). Implemented in **v0.1.2** and covered by 5 new harness tests
  (44/44 → **49/49**).
- **Refined a finding:** `fog% = 0` in both matches is *expected* — no shipped map
  INI contains a `Fog` key, so the persistent fog layer those fields describe is
  not configured. The fog-layer fields are therefore **untested, not suspect**.
- **Cannot be closed from logs:** whether the HUD block is legible on screen.
  HUD output goes to the in-game message list, not `LuaAPI.log`. Needs a
  screenshot or a human report.

### Follow-up, the player's "###" question (2026-09-26)

- **The behaviour the player spotted is correct.** `#` is shroud (never explored),
  and it shrinking as the camera moves is the readout working. Measured on the HUD
  art itself: **`#` grew 0/188 times at a fixed origin**, and all 56 times it did
  grow the region had just moved onto fresh ground. Geometry clean: 351 blocks, all
  9-of-17 rows x 33 cells. The dot share matches the scan's `visible%` in 266/351
  blocks exactly, which is what proves `.` is rendered for *currently visible*.
- **Second defect of mine, found via that observation - the HUD legend lied.** It
  printed `#shroud +fog .seen` while the renderer uses `.` for **visible** and `+`
  for seen-but-not-visible. `HOW_TO_USE.txt` was worse: a five-symbol alphabet
  including a non-existent `o` and `a`. Fixed in **v0.1.3**; legend now reads
  `#shroud  .visible  +seen-not-visible`.
- **New harness guard for this defect class:** build a known 11/11/11 region, read
  the legend back, and assert the legend's character per state is the character the
  renderer used. 49/49 -> **58/58**.
- **Corrected a false claim I had made:** the HUD block *is* in `LuaAPI.log`
  (3 159 art rows this session). It is one `PrintMessage` containing newlines, so
  only the first line carries the `[HUD]` tag. Log analysis can verify the rendered
  characters, but still not on-screen legibility.
- `+` was rendered **0** times all session, consistent with no shipped map
  configuring a fog layer.

### Community research on fog of war (2026-09-26)

- Asked the community instead of re-deriving. **A real per-observer fog of war
  does not exist in RA2/YR and is not coming from INI.** Ares' "Fog of War
  logic" blueprint has sat at *Not started* since 2013; CnCNet consensus is
  "FoW was completely removed as of Tiberian Sun"; `FogOfWar`, `ShroudGrow`,
  `ShroudRate`, `FogRate` in `rulesmd.ini` are all dead TibSun/RA1 leftovers.
- **Corrected my own reasoning:** I had attributed `fog% = 0` to map INIs lacking
  a `Fog` key. The real reason is structural - there is no working fog layer to
  configure. Those API fields are permanently dead weight in RA2/YR.
- **Ares 3.0p1 and Phobos 0.4.0.2 are installed in the game folder** (with
  Syringe and a live `[Phobos]` section in `RA2MD.INI`). The only
  community-sanctioned shroud manipulation is Phobos' one-shot warhead pair:
  `SpySat` (reveal whole map, **owner only**) and `BigGap` (shroud whole map,
  owner's enemies). Note Phobos can already do per-house reveal even though the
  fog layer cannot.
- **No "Dynamic FOW" mod exists by that or any similar name.** The closest
  community substitutes are a semi-transparent `shroud.shp` (see terrain, not
  units), Phobos `SpySat` on a periodic weapon, and a spy-uplink re-shroud hack.
- Noted `Ritanlisa/RA2YR_ReSource` (full decompiled gamemd.exe, 19 059
  functions) as a better RE reference than further manual byte-pattern work.
- Full write-up: `docs/research/SHROUD_RCA.md` section 7.
# History

## [1.1.0] — Milestone 10 Core / Milestone 11 Complete / Milestone 12 Development — 2026-08-31

### Added

- **Sub-turret state system** via the native `SubTurretManager` sidecar associated with `TechnoClass*` objects.
- **Independent turret state** including turret identity, facing, target references, ROF timers, weapon information, and spatial offsets.
- **Multi-turret Lua bindings** for adding turrets, querying turret state, assigning split targets, and explicitly firing split salvos.
- **Independent target allocation** for multi-turret showcase gameplay.
- **Passive native turret updates** for timer management and target-facing rotation.
- **Spawned missile interception and decoupling** for spawned projectiles, including native locomotor destination control.
- **CnCNet development tooling** including process attachment, debug spawning, and logical-frame callback gating.
- **Unit Control API vertical slice** with `GetMission`, `GetTarget`, `MoveTo`, `Attack`, `Stop`, and `IsIdle`.
- **`patrol_demo`** showcase for exercising the unit-control path.

### Fixed

- Prevented iterator invalidation during turret cleanup by using deferred removal.
- Prevented stale target references from surviving engine-object destruction.
- Corrected distance calculations that could overflow signed 32-bit integers when working in leptons.
- Corrected Lua binding usage to the verified `GetOwner()` and `GetTypeName()` interfaces.
- Prevented autonomous C++ multi-turret firing from producing unintended attacks while units were idle or moving.
- Added savegame-aware runtime reinitialization for systems whose state is not restored through `OnScenarioStart()`.
- Fixed ModLoader path resolution for the LuaAPI/DLL environment.

### Changed

- **Architecture boundary:** C++ manages native state, lifecycle, safety, and engine integration; Lua controls gameplay decisions and attack behavior.
- **Hook compatibility:** existing hooks at the main loop are treated as compatibility conditions rather than automatic injection failures.
- **Milestone 10 scope:** functional multi-turret combat is complete; voxel matrix rendering is deferred to Milestone 12.
- **Milestone 11 scope:** CnCNet compatibility and development tooling are complete. Full two-client online multiplayer validation remains separate.
- **Milestone 12 scope:** unit control and tactical AI work is now the active development line.

### Verification

- Milestone 10 core: verified through the `multi_turret_battleship` showcase and native combat infrastructure.
- Milestone 11 CnCNet/tooling work: verified through attach mode, hook compatibility, logical-frame gating, debug spawning/input, and ModLoader path resolution.
- Spawned missile decoupling: verified through the native interception path.
- Milestone 12 Gate 12.1: native implementation is complete; runtime showcase verification remains pending because the first `patrol_demo` run exposed Lua-side script errors.

---

## [1.0.0] — Milestone 9: Production Release — 2026-08

### Added

- Public production release of LuaAPI for the C&C modding community.
- Stable runtime package and injector/launcher components.
- Example and showcase mods.
- Production documentation and API reference.

### Verification

- Milestones 1–8 completed and verified before the production release.
- `v1.0.0` published as the stable production baseline.

---

## [0.6.0] — Milestone 8: Beta Hardening — 2026-08-24

### Added

- Tesla Overload interactive gameplay module (`scripts/tesla_overload.lua`) with pulsing EMP lock and electrical damage against enemy buildings.
- `DEBUG_MAP_WIDE` testing mode and proximity-based radius mode.
- Dynamic `package.path` resolution so `require()` works independently of the game's working directory.

### Fixed

- `ProcessDisabledObjects` dangling-pointer validation: disabled-object entries are verified against active engine arrays before dereferencing.
- `TakeDamage` zero-health clamping: already-dead objects no longer receive additional damage interactions.

---

## [0.5.0] — Milestone 7: Extended Gameplay API

### Added

- `house:IsAlliedWith(other_house)` via `HouseClass::IsAlliedWith`.
- `obj:GetDistanceTo(other_obj)` for Euclidean map-cell distance.
- `obj:TakeDamage(n)` for direct HP reduction with clamping at zero.
- `obj:Disable(frames)` for timed building/unit/infantry disabling with automatic re-enable tracking.

---

## [0.4.0] — Milestone 6: Lifecycle & Native Object Access

### Added

- Unified `LuaAPI.Techno` userdata handle.
- Techno methods including `GetTypeName`, `GetHealth`, `GetMaxHealth`, `GetOwner`, `GetPosition`, and `IsAlive`.
- Pointer-liveness validation for exposed Techno objects.
- Global `World` namespace with building and unit enumeration.
- Cross-module `PushHouse` export.
- Initial world scanner in `scripts/init.lua`.

---

## [0.3.0] — Milestone 5: House & Economy API

### Added

- Global `House` namespace with `GetPlayer`, `GetCount`, and `GetByIndex`.
- House methods including `GetCredits`, `SetCredits`, `AddCredits`, `GetPowerOutput`, `GetPowerDrain`, `GetName`, and `IsHuman`.
- Credit changes routed through the game's native `TransactMoney` path.

### Fixed

- Added the missing `byte` typedef required by YRpp headers in new translation units.

---


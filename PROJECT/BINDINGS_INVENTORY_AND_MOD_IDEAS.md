# Инвентарь LuaAPI после api-cleanup + идеи модов

Дата: 2026-11-23. Ветка `api-cleanup`. Грейд: **STATIC VERIFIED** по регистрационным таблицам в `src/*`. Рантайм-поведение без свежего матч-лога — **RUNTIME UNKNOWN**.

**0.3.0 — Breaking change:** удалено 43 функции (bounty, barrel_pitch, veterancy_bar, veterancy_xp, cell_labels, radiation, crates, `AttachParticleSystem`, `AI.QueueUnit`, `Engine.__SmartAILose`, `Techno:Disable`). Текущая поверхность: 113 функций + поле `version`.

## Итоговое число

**113 зарегистрированных функций + поле `Engine.version` = 114 публичных имени.**
До cleanup было 154 функции + version. Удалено 43, добавлено 2 (`World.GetWeaponType`, `World.GetWarheadType`). `World.GetTechnoType` расширен новыми ключами без нового имени.

## Глобальные таблицы

`print`, `Engine`, `Game`, `World`, `Input`, `game`, `House`, `AI`, `WeaponOverride`, `DynamicFow`.

Колбэки: `mod.Update(frame)`, `OnTick` (надёжно); `OnScenarioStart` (experimental); `OnPreDamage` и `OnUnitDestroyed` не диспатчатся; `OnDebugCommand` — диагностика.

## Engine (6 + version)

`version` (поле `"0.3.0"`), `PrintMessage`, `WeaponExists`, `WarheadExists`, `ListOverlayTypes`, `SetHudMuted`, `IsHudMuted`.

## Game (3)

`GetDebugHudText`, `SetModHudText`, `GetModHudText`.

## World (22)

`GetBuildings`, `GetUnits`, `GetAircraft`, `GetAllUnits`, `GetWaypoint`, `GetUnitsInRadius`, `GetSelectedUnits`, `GetSelectedTechnos`, `GetTechnoType`, `GetWeaponType`, `GetWarheadType`, `GetCell`, `GetAITeams`; FOW: `GetFogState`, `IsLocationShrouded`, `GetFogRegion`, `IsCellLit`, `SetCellShrouded`, `FlushShroudRedraw`, `NativeReshroud`; радиация через движок: `DetonateAt`, `DetonateAtFromUnit` (зависят от хука Phobos `0x469150`).

## Input / game

P0-ключи `World.GetTechnoType`: `Armor`, `MovementZone`, `SpeedType`, `BuildTimeMultiplier`, `OwnerFlags`, `RequiredHouses`, `ForbiddenHouses`, `Cloakable`, `Crusher`, `OmniCrusher`, `DetectDisguise`, `ResourceGatherer`, `OpenTopped`, `Prerequisite`, `VeteranAbilities`, `EliteAbilities`, `ValidWeaponCount`, `ValidEliteWeaponCount`, `Weapons`, `EliteWeapons`. `Weapons`/`EliteWeapons` содержат только непустые слоты; счётчики `Valid…` — не Ares `WeaponCount`.

## Input / game

`Input.WasKeyPressed`; `game.GetWaypoint`, `game.GetUnitsInRadius`.

## House (18)

Статические: `GetPlayer`, `GetCount`, `GetByIndex`.
Методы: `GetCredits`, `SetCredits`, `AddCredits`, `GetPowerOutput`, `GetPowerDrain`, `GetName`, `GetAIDifficulty`, `IsHuman`, `IsAlliedWith`, `SpawnUnit`, `SpawnInfantry`, `GetSupers`, `GetOwnedCount`, `GetActiveCount`, `GetProducedCount`.

## Techno (51)

`GetTypeName`, `GetHealth`, `GetMaxHealth`, `GetVeterancy`, `GetAmmo`, `SetAmmo`, `GetTurretAnimFrame`, `SetTurretAnimFrame`, `GetTurretAnimFrameCount`, `GetCost`, `GetBaseSpeed`, `GetSight`, `SetSpeedPercent`, `GetOwner`, `GetPosition`, `IsAlive`, `GetDistanceTo`, `GetId`, `GetKind`, `GetPassengerCount`, `GetPassengers`, `HealPassengers`, `Scatter`, `MoveTo`, `ChronoWarpTo`, `GetHarvestLocation`, `HarvestAt`, `ForceHarvestAt`, `Hunt`, `Attack`, `Stop`, `Unload`, `GetMission`, `IsIdle`, `IsAttacking`, `IsOnFloor`, `IsInAir`, `IsLanding`, `Return`, `Deploy`, `TryToDeploy`, `Undeploy`, `CanDeployNow`, `IsDeployed`, `IsDeploying`, `IsUndeploying`, `GetTarget`, `TakeDamage`, `SetHealthRatio`, `IronCurtain`, `Sell`.

## AI / WeaponOverride / DynamicFow

`AI.CountUnit`.
`WeaponOverride.Set/Get/Clear`.
`DynamicFow.SetCell`, `ClearCells`, `SetOverrideFrame`, `GetMarkCount`, `CameraTestEnabled`, `GetViewportCenterCell`.

## Что удалено в api-cleanup (43 функции)

barrel pitch 10 + bounty 4; veterancy bar 6; participation XP 2; cell labels 4; rad 11; crates 2; AttachParticleSystem, QueueUnit, `__SmartAILose` 3; Disable 1.

Сохранены намеренно: `DetonateAt`/`DetonateAtFromUnit`, `GetCost`, `GetVeterancy`, `WeaponExists`, `WarheadExists`, `TakeDamage`, все FOW-функции, `DynamicFow`, `WeaponOverride`, House, `mod.Update`/`OnTick`, `AI.CountUnit`.

## Идеи модов на оставшемся API

1. **cmin_probe** (существует) — `GetHarvestLocation`, `ForceHarvestAt`, `GetUnitsInRadius`, `GetHealth`.
2. **Perimeter audit (N1)** — `World.GetAITeams`, `House.IsHuman`, `House.GetProducedCount`, `House.GetSupers`.
3. **Phobos-aware targeting** — `WeaponOverride.Set/Get/Clear`, `GetVeterancy`, `GetCost`, `WeaponExists`, `TakeDamage`.
4. **Radiation on demand** — `DetonateAt`, `DetonateAtFromUnit`, `WarheadExists` (зелёную землю и урон применяет движок через Phobos).
5. **HUD-диагностика** — `Engine.PrintMessage`, `Game.SetModHudText`, `SetHudMuted`, `Input.WasKeyPressed`.
6. **Dynamic watch** — `GetFogState`, `IsLocationShrouded`, `GetFogRegion`, `SetCellShrouded`, `FlushShroudRedraw`, `DynamicFow.*` (single-player).
7. **Chrono evacuation** — `ChronoWarpTo`, `GetHealth`, `GetUnitsInRadius`.
8. **Passenger rescue** — `GetPassengers`, `GetPassengerCount`, `HealPassengers`, `Unload`.
9. **Team watcher** — `World.GetAITeams()` (только чтение).
10. **Production census** — `AI.CountUnit`, `GetProducedCount`, `GetOwnedCount`, `GetActiveCount`.
11. **Reinforcement drop** — `SpawnUnit`, `SpawnInfantry`, `World.GetWaypoint`, `GetCredits`.
12. **Harvester order enforcement** — `HarvestAt`, `ForceHarvestAt`, `GetHarvestLocation`.

## Оговорка по историческим документам

`Changelog.md`, `PROJECT/CHANGELOG.md`, `AGENTS.md`, `PROJECT/API_FREEZE_AUDIT.md`, `PROJECT/GATES.md`, `PROJECT/DECISIONS.md`, `PROJECT/MILESTONE_16.md`, `PROJECT/SHOWCASES/*`, `Yuris-Echo/*`, `LOSE_PROBE_REPORT.md` содержат упоминания удалённых имен как **исторические записи**. Они не являются живым API и не удалялись в рамках задачи.

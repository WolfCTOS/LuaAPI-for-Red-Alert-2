# Аудит дублирования LuaAPI ↔ Ares / Phobos

Дата: 2026-11-28. Релиз: LuaAPI **0.3.0** (ветка `api-cleanup`).
Объём: все **111** функций инвентаря + планируемые P0/P1 из
`PROJECT/YRPP_BINDINGS_PLAN_030.md`.

## Источники и версии

- **Ares 3.0p1**: полный корпус документации (239 HTML-страниц) —
  `A = https://ares-developers.github.io/Ares-docs/`; зеркало
  `https://deathfishatease.github.io/Ares-docs/`.
- **Phobos v0.4**: документация `P = https://phobos.readthedocs.io/en/v0.4/`;
  исходники тега `https://github.com/Phobos-developers/Phobos/tree/v0.4`.
  Локальные `Ares.dll`/`Phobos.dll` в игровой папке отсутствуют (`Test-Path` =
  `False`), поэтому аудит сделан **по документации и исходникам upstream**.
- Грейды: **VERIFIED** — подтверждено указанной страницей/файлом;
  **INFERRED** — вывод по косвенным признакам; **UNKNOWN** — проверить не удалось.
  Если в строке указано `UNKNOWN (ext)`, это означает: факт наличия тега
  VERIFIED, но внутреннее представление Ares/Phobos в ext-данных не документировано.

## Ключевой вывод

**Ни у Ares 3.0, ни у Phobos v0.4 нет Lua/скриптового интерфейса и нет
чтения состояния игры из скрипта.**

- Ares: во всём корпусе нет упоминаний Lua/LuaAPI/script interface; единственные
  «script» — это Team Scripts / Trigger Actions редактора карт
  (`A:new/scripts.html`, `A:new/triggeractions.html`, `A:new/triggerevents.html`).
- Phobos: `searchindex.js` содержит `"objects": {}`, в дереве тега v0.4 нет `.lua`
  файлов; `src/Ext/Script/*` — это расширение игрового `ScriptType`, не Lua.
  Скриптовый слой Phobos — только INI/картовые триггеры (`P:AIS`).

Поэтому **ни одна функция LuaAPI не является полным дублем**. Все совпадения —
INI-конфигурация, триггеры карты или display-only счётчики. Ни одну из 111
существующих функций удалять не предлагается.

## Таблица аудита

Обозначения: `A:path` = страница Ares по базовому URL выше; `P:Page#anchor` =
страница Phobos. Столбец «эквивалент» указывает статус отдельно для Ares и Phobos.

### Engine / Game / Input

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `Engine.PrintMessage` | выводит строку через игровую систему сообщений | Ares: частичный / Phobos: частичный | `A:new/superweapons/messages.html` (`Message.Launch/Detected/Abort` — CSF-метки); `P:UI#user-interface` / `P:AIS#503-print-variable-value` (только значение переменной) | оставить (нет script API) | VERIFIED |
| `Engine.WeaponExists` | проверка наличия WeaponType по ID | нет / нет | `A:new/weapons/weapontypes.html` (`[WeaponTypes]` — только объявление); `P:NEL#extra-warhead-detonations` (перечисление в `[Warheads]`, не запрос) | оставить | VERIFIED |
| `Engine.WarheadExists` | проверка наличия WarheadType по ID | нет / нет | `A:new/weapons/weapontypes.html`; `P:NEL#extra-warhead-detonations` | оставить | VERIFIED |
| `Engine.ListOverlayTypes` | перечисляет OverlayTypes строкой | нет / нет | Ares: тега нет; `P:NEL`, `P:FIL` (только `ZAdjust`, wall overlay) | оставить | VERIFIED |
| `Engine.SetHudMuted` / `IsHudMuted` | глушит HUD LuaAPI | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#disabling-keyboard-commands` (`DebugKeysEnabled` — не HUD); `P:WN#new-user-settings-in-ra2md-ini` | оставить | VERIFIED |
| `Game.GetDebugHudText` | читает текст отладочного HUD | нет / частичный | `A:ui-features/keyboardcommandshotkeys.html#debug-logging`; `P:MISC#dump-object-info` (пишет в лог, не читается скриптом) | оставить | VERIFIED |
| `Game.SetModHudText` | задаёт строку HUD | частичный / нет | `A:ui-features/releasenote.html` (`TXT_RELEASE_NOTE` — один раз через stringtable); `P:UI` | оставить | VERIFIED |
| `Game.GetModHudText` | читает строку HUD | нет / нет | Ares: геттера нет; `P:UI`, `P:AIS` | оставить | VERIFIED |
| `Input.WasKeyPressed` | edge-triggered состояние клавиши | нет / нет | `A:ui-features/keyboardcommandshotkeys.html` (назначение хоткеев); `P:UI#hotkey-commands` | оставить | VERIFIED |

### World — запросы и состояние

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetBuildings` / `GetUnits` / `GetAircraft` / `GetAllUnits` | перечисляет объекты | частичный / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82`, `#techno-type-doesn-t-exist-more-than-86` (булевы условия); `P:AIS#601-602` (аналогично) | оставить | VERIFIED |
| `World.GetWaypoint` | координаты по номеру WAYPOINT | нет / частичный | `A:new/triggerevents.html#super-weapon-near-waypoint-77`; `P:AIS#506-fire-super-weapon-at-specified-waypoint` (расширен диапазон индекса, но нет аксессора координат) | оставить | VERIFIED |
| `World.GetUnitsInRadius` | радиальный поиск юнитов | нет / частичный | `A:new/weapons/projectilerange.html` (`ProjectileRange` — конфиг, не запрос); `P:AIS#10000-10049`, `P:NEL#detonate-warhead-on-all-objects-on-map` | оставить | INFERRED |
| `World.GetSelectedUnits` / `GetSelectedTechnos` | выбранные объекты игрока | частичный / частичный | `A:new/typeselect.html` (`GroupAs=`), `A:new/triggeractions.html#set-group-149`; `P:MISC#dump-object-info` (только лог) | оставить | VERIFIED |
| `World.GetTechnoType` | ванильный снимок TechnoType | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#type-data-dumping` (дамп в `debug.log`); `P:FIL#technos`, `P:NEL#technos` (INI-теги, не API) | оставить; документировать «только ванильные поля YRpp» | VERIFIED |
| `World.GetCell` | ванильный снимок ячейки | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot` (экспорт YRM); `P:FIL`, `P:NEL` | оставить | VERIFIED |
| `World.GetAITeams` | снимок AI-команд | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#ai-base-plan-dumping` (дамп в лог); `P:AIS#script-actions` | оставить | VERIFIED |
| `World.GetFogState` / `IsLocationShrouded` / `GetFogRegion` / `IsCellLit` | чтение тумана войны | частичный / частичный | `A:new/buildings/spyeffects.html` (`SpyEffect.RevealRadar/RevealProduction`), `A:new/superweapons/types/psychicreveal.html`; `P:NEL#reveal-map-for-owner-on-impact`, `P:NEL#shroud-map-for-enemies-on-impact` (только вся карта) | оставить; документировать границу «per-cell чтение vs whole-map INI-эффект» | VERIFIED |
| `World.SetCellShrouded` / `FlushShroudRedraw` / `NativeReshroud` | re-shroud ячеек | нет / частичный | Ares: сеттера нет; `P:NEL#shroud-map-for-enemies-on-impact` (`BigGap` — вся карта, по БЧ) | оставить; write-глагол уже существует, новых не добавлять | VERIFIED |
| `World.DetonateAt` / `DetonateAtFromUnit` | детонация по координатам/от юнита | частичный / частичный | `A:new/animations.html` (`[Animation]►Weapon=`), `A:new/custommissiles.html` (`Missile.Weapon=`); `P:NEL#warhead-or-weapon-detonation-at-target-cell` (`Detonate.Warhead/Weapon`, INI) | оставить; документировать «рантайм-примитив, не INI-конфиг» | VERIFIED |
| `game.GetWaypoint` | легаси-псевдоним `World.GetWaypoint` | нет / частичный | те же источники | оставить | VERIFIED |
| `game.GetUnitsInRadius` | легаси-псевдоним радиального запроса | нет / частичный | те же источники | оставить | INFERRED |

### House

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `House.GetPlayer` / `GetCount` / `GetByIndex` | доступ к домам | нет / нет | `A:new/triggerevents.html` (ID в событиях, но нет геттера); `P:AIS#505-fire-super-weapon-at-specified-location` (`HouseIndex` — параметр действия) | оставить | VERIFIED |
| `house:GetCredits` | читает кредиты | нет / частичный | `A:new/buildings/spyeffects.html` (`StolenMoney*` — кража, не чтение); `P:NEL#generate-credits-on-impact` (`TransactMoney`) | оставить | VERIFIED |
| `house:SetCredits` / `AddCredits` | меняет кредиты | частичный / частичный | `A:new/buildings/spyeffects.html`, `A:new/bounty.html`; `P:NEL#generate-credits-on-impact` | оставить (уже есть; write-глаголы новых не добавлять) | VERIFIED |
| `house:GetPowerOutput` / `GetPowerDrain` | мощность: выработка/потребление | нет / частичный | `A:new/triggeractions.html#auxiliary-power-146` (только сеттер); `P:UI#power-delta-counter` (дисплей дельты, не значения) | оставить | VERIFIED |
| `house:GetName` | имя дома | частичный / нет | `A:ui-features/modinfo.html` (`[VersionInfo]►Name=` — имя мода, не дома); `P:UI`, `P:AIS` | оставить | VERIFIED |
| `house:GetAIDifficulty` | сложность AI из лобби | нет / нет | `A:ui-features/commandlinearguments.html` (`-AI-CONTROL`); `P:FIL#skirmish-ai-behavior-dehardcode` | оставить | VERIFIED |
| `house:IsHuman` | признак человеческого игрока | частичный / частичный | `A:new/superweapons/availability.html` (`SW.AllowPlayer/AllowAI`); `P:NEL#convert-technotype-on-owner-house-change` (`Convert.ComputerToHuman`) | оставить | INFERRED |
| `house:IsAlliedWith` | проверка союза | нет / нет | Ares: тега нет; `P:NEL#generate-credits-on-impact` (Affected House Enumeration — фильтр, не запрос) | оставить | VERIFIED |
| `house:SpawnUnit` / `SpawnInfantry` | спавн юнитов из Lua | частичный / частичный | `A:new/superweapons/types/unitdelivery.html` (`Deliver.Types/Owner`); `P:NEL#new-types-ingame-entities` (`CreateUnit.*`), `P:AIS` (триггер 125) | оставить (уже есть; реальный примитив, не INI-механика) | VERIFIED |
| `house:GetSupers` | снимок супероружий дома | частичный / нет | `A:new/superweapons/buildings.html` (`SuperWeapons=`), `A:new/superweapons/availability.html` (`SW.AlwaysGranted`); `P:AIS#505`, `P:NEL#spy-effects` | оставить | VERIFIED |
| `house:GetOwnedCount` / `GetActiveCount` / `GetProducedCount` | счётчики по типам | частичный / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82`, `#techno-type-doesn-t-exist-more-than-86`; `P:AIS#601-602`, `P:UI#harvester-counter` | оставить | VERIFIED |

### Techno

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `unit:GetTypeName` | INI-тип объекта | нет / нет | Ares: только дамп типов в лог; `P:NEL#convert-technotype` (меняет тип, не читает) | оставить | VERIFIED |
| `unit:GetHealth` / `GetMaxHealth` | текущее/макс. HP | нет / частичный | Ares: тега нет; `P:UI#digital-display` (`InfoType=health` — рисуемый счётчик), `P:NEL#shields` (второй пул) | оставить; документировать «ванильный Health, щит не учитывается» | VERIFIED |
| `unit:SetHealthRatio` | ставит HP в процентах | частичный / частичный | `A:new/selfheal.html` (`SelfHealing.Max/Amount`); `P:NEL#initial-strength-for-technotypes-and-cloned-infantry`, `P:NEL#shields` | оставить (уже есть) | VERIFIED |
| `unit:GetVeterancy` | текущий ранг | частичный / частичный | `A:new/buildings/spyeffects.html` (`SpyEffect.*Veterancy`), `A:new/veteranabilities.html`; `P:NEL#promotion-animation`, `P:FIL#customizable-veterancy-insignias` | оставить | VERIFIED |
| `unit:GetAmmo` / `SetAmmo` | боезапас | нет / частичный | `A:new/weapons/ammo.html` (`[Weapon]►Ammo=` — требование); `P:UI#digital-display` (`InfoType=ammo`), `P:NEL#shared-ammo`, `A:new/reload.html` | оставить; документировать «ванильный Ammo; Ares/Phobos-семантика shared ammo не отражается» | VERIFIED |
| `unit:GetTurretAnimFrame` / `SetTurretAnimFrame` / `GetTurretAnimFrameCount` | HVA-кадр башни | нет / нет | Ares: тега нет; `P:FIL`, `P:REL` (только `TurretOffset`, voxel shadow) | оставить | VERIFIED |
| `unit:GetCost` | цена из правил | частичный / нет | `A:new/buildtime.html` (`BuildTime.Cost=` «вместо фактического Cost» — переопределение); `P:NEL` (нет аксессора) | оставить; документировать «ванильный Cost, не BuildTime.Cost» | VERIFIED |
| `unit:GetBaseSpeed` | базовая скорость | нет / нет | `A:new/attacheffect.html` (`SpeedMultiplier` — модификатор); `P:NEL#attached-effects`, `P:REL` | оставить | VERIFIED |
| `unit:GetSight` | обзор в клетках | частичный / нет | `A:new/sight.html` (поддержка `Sight > 10`); `P:FIL`, `P:NEL` | оставить | VERIFIED |
| `unit:SetSpeedPercent` | задаёт процент скорости | частичный / частичный | `A:new/attacheffect.html` (`SpeedMultiplier`); `P:NEL#attached-effects`, `P:FIL` | оставить (уже есть) | VERIFIED |
| `unit:GetOwner` | дом-владелец | частичный / нет | `A:new/superweapons/types/unitdelivery.html` (`Deliver.Owner`), `A:new/killingdrivers.html`; `P:NEL`, `P:AIS` | оставить | VERIFIED |
| `unit:GetPosition` | координаты объекта | нет / нет | Ares: тега нет; `P:NEL` (`CreateUnit.SpawnHeight`), `P:UI#digital-display` | оставить | VERIFIED |
| `unit:IsAlive` | валидность объекта | нет / нет | `P:NEL#kill-object-automatically` (`AutoDeath.*` убивает, не запрашивает); `P:AIS#600` | оставить | VERIFIED |
| `unit:GetDistanceTo` | расстояние между объектами | нет / нет | `A:new/weapons/projectilerange.html`; `P:AIS#10050-10099`, `P:NEL` | оставить | VERIFIED |
| `unit:GetId` / `GetKind` | ID / категория объекта | нет / нет | `P:FIL#buildings-considered-as-vehicles` (`ConsideredVehicle` меняет категорию, но не даёт аксессора) | оставить | VERIFIED |
| `unit:GetPassengerCount` / `GetPassengers` | пассажиры | частичный / частичный | `A:new/initialpayload.html` (`InitialPayload.Nums`), `A:new/passengers.html`; `P:UI#digital-display` (`InfoType=passengers`), `P:NEL#automatic-passenger-deletion` | оставить | VERIFIED |
| `unit:HealPassengers` | лечит пассажиров | нет / нет | Ares: нет тега лечения пассажиров (`SelfHealing` — себя); `P:NEL#automatic-passenger-deletion` (только возврат кредитов) | оставить | VERIFIED |
| `unit:Scatter` | команда рассыпаться | частичный / нет | `A:new/warheads/general.html#prevent-scattering` (запрет, не команда); `P:REL` (Anim/Splash scatter — другая механика) | оставить | VERIFIED |
| `unit:MoveTo` | команда движения | нет / частичный | Ares: нет; `P:AIS#10050-10099` (скрипты управления движением) | оставить | VERIFIED |
| `unit:ChronoWarpTo` | телепортация юнита | частичный / частичный | `A:new/chronoshift.html` (`Chronoshift.Allow/IsVehicle`); `P:AIS#10104-chronoshift-to-enemy-base`, `P:FIL#customizable-teleport-chrono-locomotor-settings-per-technotype` | оставить | VERIFIED |
| `unit:GetHarvestLocation` / `HarvestAt` / `ForceHarvestAt` | добыча ресурсов | нет / нет | `A:new/harvesters.html` (`Harvester.LongScan/ShortScan` — настройка); `P:UI#harvester-counter`, `P:AIS` | оставить | VERIFIED |
| `unit:Hunt` | команда Hunt | нет / частичный | `A:new/scripts.html` (только AI team script); `P:FIL#skirmish-ai-behavior-dehardcode` | оставить | VERIFIED |
| `unit:Attack` | команда атаки | нет / частичный | `A:new/cursors.html`; `P:AIS#10000-10049`, `P:NEL` (`AITargetTypes`) | оставить | VERIFIED |
| `unit:Stop` | команда Stop | нет / нет | Ares: нет; `P:NEL#no-manual-move` (ограничение, не команда) | оставить | VERIFIED |
| `unit:Unload` | выгрузка пассажиров | частичный / частичный | `A:new/passengers.html`, `A:new/manual.html#no-manual-passenger-unload`; `P:AIS#10103`, `P:FIL` (`KickOutPassengers`) | оставить | VERIFIED |
| `unit:GetMission` | текущая миссия | нет / нет | `P:NEL` (`CreateUnit.Mission` задаёт начальную, не читает) | оставить | VERIFIED |
| `unit:IsIdle` | признак простоя | нет / частичный | `P:UI#harvester-counter` (счётчик простаивающих комбайнов) | оставить | VERIFIED |
| `unit:IsAttacking` / `Return` | состояние атаки / возврат авиации | нет / нет | `A:new/additionalarmortypesandverses.html` (`Versus.*.ForceFire` — конфиг); `P:AIS`, `P:FIL` | оставить | VERIFIED |
| `unit:IsOnFloor` / `IsInAir` / `IsLanding` | состояние полёта/посадки | нет / частичный | `P:NEL` (`AlwaysSpawnOnGround`), `P:FIL` (`HeightShadowScaling`, `AircraftDockingDir`); `A:new/warheads/sonar.html` (`Sonar.Duration` влияет на airborne) | оставить | VERIFIED |
| `unit:Deploy` / `TryToDeploy` / `Undeploy` | команды разворачивания | частичный / частичный | `A:new/deploydir.html`, `A:new/typeconversion.html`; `P:FIL` (`Ammo.AutoDeploy*`, `DeployToFire`) | оставить | VERIFIED |
| `unit:CanDeployNow` / `IsDeployed` / `IsDeploying` / `IsUndeploying` | состояния разворачивания | частичный / частичный | `A:new/cloak/cloakstates.html` (`Cloakable.Deployed`); `P:FIL` (`DeployingAnim.ReverseForUndeploy`, ammo-gates) | оставить | VERIFIED |
| `unit:GetTarget` | текущая цель | нет / нет | `A:new/additionalarmortypesandverses.html` (`PassiveAcquire` — конфиг); `P:FIL`, `P:WN` | оставить | VERIFIED |
| `unit:TakeDamage` | наносит урон через ReceiveDamage | нет / частичный | `A:new/warheads/general.html` (`AffectsEnemies`, `AllowZeroDamage`); `P:NEL#extra-warhead-detonations`, `P:NEL#generate-credits-on-impact` | оставить | VERIFIED |
| `unit:IronCurtain` | неуязвимость на N кадров | частичный / частичный | `A:new/warheads/ironcurtain.html` (`IronCurtain.Duration/Cap`, `Modifier`); `P:FIL#iron-curtain-force-shield-effects-on-organics-customization`, `P:NEL` (`Shield.Penetrate`) | оставить; документировать «ванильный IronCurtain, не Shield» | VERIFIED |
| `unit:Sell` | продажа здания | частичный / частичный | `A:new/sellunit.html` (`UnitSell=`, `Unsellable=`); `P:FIL` (`UndeploysInto.Sellable`), `P:NEL#kill-object-automatically` (`AutoDeath.Behavior=sell`) | оставить | VERIFIED |

### AI / WeaponOverride / DynamicFow

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `AI.CountUnit` | счётчик юнитов в очереди | нет / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82` (условие, не AI-запрос); `P:NEL#kill-object-automatically`, `P:UI#harvester-counter` | оставить | VERIFIED |
| `WeaponOverride.Set` / `Get` / `Clear` | подмена оружия по рангу | нет / частичный | Ares: тега нет; `P:NEL#projectile-interception-logic` (`Interceptor.WeaponOverride` — иная семантика: перехват снаряда) | оставить; **не путать** с Phobos `Interceptor.WeaponOverride` | VERIFIED |
| `DynamicFow.SetCell` / `ClearCells` / `SetOverrideFrame` / `GetMarkCount` | per-cell визуальные метки тумана | нет / частичный | Ares: сеттера нет; `P:NEL#shroud-map-for-enemies-on-impact`, `P:NEL#reveal-map-for-owner-on-impact` (только вся карта) | оставить (уже есть, draw-only) | VERIFIED |
| `DynamicFow.CameraTestEnabled` / `GetViewportCenterCell` | состояние камеры | нет / нет | `P:UI#-next-idle-harvester` (хоткеи центрируют, но не открывают состояние); Ares: тега нет | оставить | VERIFIED |

### Планируемые P0

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetWeaponType(id)` (P0) | читает ванильные поля WeaponType в Lua | нет / нет, но есть ext-данные Phobos | `A:new/weapons/weapontypes.html` (`[WeaponTypes]` — только объявление); `P:NEL#extra-warhead-detonations` (`ExtraWarheads`, `.DamageOverrides` хранятся в ext WeaponType и **не видны** ванильным чтением) | **оставить**; явно документировать «только ванильные поля YRpp; Phobos ExtraWarheads не включает» | VERIFIED |
| `World.GetWarheadType(id)` (P0) | читает ванильные поля WarheadType в Lua | нет / нет, но есть ext-данные Phobos | `A:new/weapons/weapontypes.html` (`[Warheads]`); `P:FIL#fixed-or-improved-logics`, `P:NEL`, `P:WN#from-vanilla` (`Shield.Penetrate`, `Crit.*`, `TransactMoney`, `DetonateOnAllMapObjects`, `EffectsRequireVerses`) | **оставить**; документировать «только ванильные поля; Phobos-эффекты не включает» | VERIFIED |
| `GetTechnoType.Armor` (P0) | базовый тип брони TechnoType | частичный / частичный | `A:new/additionalarmortypesandverses.html` (`[ArmorTypes]`, новые значения); `P:NEL#shields` (`[ShieldType] Armor`, `InheritArmorFromTechno` переопределяет на рантайме) | оставить; пометить «базовое значение, щит/новые типы не учитываются» | VERIFIED / UNKNOWN (ext Ares) |
| `GetTechnoType.Weapon/EliteWeapon` (P0) | ванильные слоты 0..17 | частичный / частичный | `A:new/gunner.html#more-turrets-and-weapons` (`WeaponX` до `WeaponCount`, >18 — в ext); `P:NEL#extra-warhead-detonations`, `P:NEL#projectile-interception-logic` | оставить **только ванильные слоты**; документировать границу «Ares-слоты >18 и ExtraWarheads не видны» | VERIFIED / UNKNOWN (ext) |
| `GetTechnoType.Prerequisite` (P0) | базовый список prerequisite | частичный / нет | `A:new/prerequisites.html` (`Prerequisite.Negative/Lists/StolenTechs/RequiredTheaters` — в ext); `P:FIL`, `P:NEL` | оставить; документировать «только базовый список YRpp» | VERIFIED / UNKNOWN (ext) |
| `GetTechnoType.OwnerFlags/RequiredHouses/ForbiddenHouses` (P0) | ванильные биты домов | частичный / нет | `A:new/prerequisites.html#require-factory-built-by-country` (`FactoryOwners`, `FactoryOwners.Forbidden` — **другое** поле); `A:new/superweapons/availability.html` (`SW.RequiredHouses` — для SW); `P:NEL`, `P:AIS` | оставить; документировать, что `FactoryOwners`/`SW.*` — не это поле | VERIFIED |
| `GetTechnoType.Cloakable` (P0) | флаг маскировки типа | частичный / частичный | `A:new/cloak/cloakstates.html` (`Cloakable.Allowed/Deployed/Powered`), `A:new/attacheffect.html`; `P:NEL#attached-effects` (`AttachEffect.Cloakable`) | оставить; пометить «значение типа; временный cloak из AttachEffect не отражается» | INFERRED |
| `GetTechnoType.Crusher/OmniCrusher` (P0) | флаг давки | частичный / частичный | `A:new/omnicrusher.html` (`OmniCrusher.Aggressive`); `P:FIL` (`TiltsWhenCrushes.*`, `CrushSlowdownMultiplier`) | оставить | VERIFIED |
| `GetTechnoType.DetectDisguise` (P0) | раскрытие шпионов | нет / нет | Ares: `DetectDisguise` в корпусе отсутствует; `P:AIS`, `P:FIL`, `P:NEL` | оставить | VERIFIED |
| `GetTechnoType.MovementZone/SpeedType` (P0) | зона движения / тип скорости | нет / частичный | Ares: тегов нет; `P:FIL`, `P:WN` | оставить | INFERRED |
| `GetTechnoType.ResourceGatherer` (P0) | флаг комбайна | частичный / частичный | `A:new/buildings/basebuilding.html#extending-base-space-of-the-ai` (vanilla `ResourceGatherer` влияет на AI); `P:UI#harvester-counter`, `P:AIS` | оставить | INFERRED |
| `GetTechnoType.OpenTopped` (P0) | открытый транспорт | нет / частичный | Ares: только багфиксы OpenTopped; `P:NEL` (`OpenTopped.UseTransportRangeModifiers`, `CheckTransportDisableWeapons`) | оставить | VERIFIED |
| `GetTechnoType.BuildTimeMultiplier` (P0) | множитель времени постройки | частичный / нет | `A:new/buildtime.html` (`BuildTime.Speed/MultipleFactory/Cost` переопределяют эффективное время); `P:FIL`, `P:NEL` | оставить; документировать «ванильный множитель, не эффективное время Ares» | VERIFIED |
| `GetTechnoType.VeteranAbilities/EliteAbilities` (P0) | ванильные биты ветеранских бонусов | частичный / нет | `A:new/veteranabilities.html` (новые значения `EMPIMMUNE`, `RADIMMUNE`, `PROTECTED_DRIVER` и др.); `P:NEL#promotion-animation`, `P:FIL#customizable-veterancy-insignias` | оставить; документировать «только ванильные биты AbilitiesStruct» | VERIFIED / UNKNOWN (ext Ares) |

### Планируемые P1

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetMapInfo` / `CellExists` (P1) | границы карты / проверка клетки | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot` (экспорт YRM); `P:NEL`, `P:FIL` | оставить | VERIFIED |
| расширение `World.GetCell` (P1) | ID объекта/тэга/туннеля, соседи | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot`; `P:FIL#passable-buildable-upon-terraintypes` | оставить; не добавлять `Passability` | VERIFIED |
| `house:GetFactories()` (P1) | read-only перепись очередей | частичный / частичный | `A:new/buildings/factoriesandcloning.html`, `A:new/prerequisites.html` (`BuiltAt`, `Factory.ExplicitOnly`, `FactoryOwners`); `P:NEL#allowed-disallowed-types-for-factoryplant`, `P:FIL#forbid-parallel-ai-queues` | оставить (только чтение, не управление производством) | VERIFIED |
| `World.GetBullets()` (P1) | read-only снимок снарядов | частичный / нет | `A:new/custommissiles.html` (`Missile.Custom`), `A:new/projectiles/ranged.html`; `P:NEL#projectile-interception-logic` | оставить | VERIFIED / INFERRED |

## Итог решений

- **Удалять нечего:** ни одна из 111 функций не имеет полного эквивалента в Ares/Phobos.
- **Изменять имена не нужно:** все пересечения — INI-теги/триггеры, а не API;
  терминология LuaAPI остаётся императивной.
- **Отложить:** hook-зависимые и write-глаголы остаются вне 0.3.0 по §5 плана.
- **Документация:** для P0 добавить явную оговорку «возвращаются ванильные
  значения YRpp; расширения Ares/Phobos в ext-данных не отражаются».

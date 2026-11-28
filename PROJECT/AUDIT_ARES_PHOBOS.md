# Аудит дублирования LuaAPI ↔ Ares / Phobos

Дата: 2026-11-28. Релиз: LuaAPI **0.3.0** (ветка `api-cleanup`).
Объём: все **111** функций инвентаря + планируемые P0/P1 из
`PROJECT/YRPP_BINDINGS_PLAN_030.md`.

## Источники, версии и пересмотр грейдов (2026-11-28)

- **Ares:** последний релиз — **3.0p1** (2022-01-21; Launchpad
  `https://launchpad.net/ares/`, репозиторий `https://github.com/Ares-Developers/Ares`).
  Исходный код версий после 0.A закрыт (см. описание Antares —
  `https://github.com/Phobos-developers/Antares`: «source code of versions past
  0.A are kept private»). Доступный `master` — старый исходник:
  `src/Ares.version.h:6-8` (`16.2.813`), `src/Ares.version.h:22-28` (`PRODUCT_STR "0.A"`).
  **Исходник 3.0p1 недоступен → для Ares 3.0p1 статус source-level = UNKNOWN.**
  В доступном исходнике публичного C API для чтения типов/оружия/боеголовок
  не найдено; единственный `EXPORT_FUNC(InfantryClass_UpdateDeploy2)` —
  `src/Ext/Techno/Hooks.cpp:621` (макроопределение в репозитории отсутствует;
  это внутренний хук, не API чтения).
- **Phobos:** стабильный **0.4.0.2** (2026-01-28), пре-релиз **v0.5-alpha2**
  (2026-10-10), docs `latest` описывает изменения 0.6. Повторно проверен
  исходник тега `v0.5-alpha2`: `https://github.com/Phobos-developers/Phobos/tree/v0.5-alpha2`.
- **Важное исправление предыдущего вывода:** у Phobos **есть публичный C ABI
  Interop API** для внешнего кода. Макрос `DEFINE_EXPORT` =
  `extern "C" __declspec(dllexport)` — `src/Utilities/Macro.h:6-9`. Экспорты:
  `GetInteropAPIVersion` (`src/Interop/Version.h:33`),
  `ConvertToType_Phobos`, `RegisterCalculateExtraThreatCallback`,
  `RegisterCalculateSightCallback` (`src/Interop/TechnoExt.h:37-41`),
  `Variables_Get/SetLocal/Global_Phobos` (`src/Interop/ScenarioExt.h:15-39`),
  `AE_Attach/Detach/DetachByGroups/TransferEffects` (`src/Interop/AttachEffect.h:22-64`),
  `Bullet_SetFirerOwner` (`src/Interop/BulletExt.h:6`),
  `EventExt_AddEvent` (`src/Interop/EventExt.h:6`). Версия Interop API —
  `1.1.0` (`Version.h:10-12`; в `.github/copilot-instructions.md:298-300`
  указано `1.2.0` — расхождение в upstream).
  **Ни один из этих экспортов не читает ванильные/эффективные данные
  WeaponType/WarheadType/TechnoType как снимок** — это операции записи,
  колбэки и переменные сценария. Поэтому утверждение «интеропа нет» снято.
- **Грейды:** все strings `нет / нет`, подтверждённые только документацией,
  понижены до **INFERRED (docs only)**. **VERIFIED** ставится только при ссылке
  на исходник (`файл:строка`). Для Ares 3.0p1 отсутствие API остаётся
  **UNKNOWN** (исходник закрыт). `UNKNOWN (ext)` = наличие INI-тега
  подтверждено, но внутреннее представление в ext-данных не документировано.

## Ключевой вывод (пересмотренный)

Полных дублей по-прежнему **не обнаружено**, но формулировка изменена:

- Ares: в доступном исходнике (до 3.0) нет публичного C API чтения типов;
  для 3.0p1 это **UNKNOWN**, а не VERIFIED.
- Phobos v0.5-alpha2: публичный Interop API **есть**, но он не дублирует
  P0-чтение WeaponType/WarheadType/TechnoType; частично пересекается только
  `RegisterCalculateSightCallback` (эффективный обзор) и C ABI `Variables_*`.
- Ни одну из 111 функций удалять не предлагается. Новые P0-биндинги остаются
  ванильными snapshot’ами с явной оговоркой про ext-данные.

## Процедурное отличие (решение вынесено пользователю)

Для функций ниже Ares/Phobos дают похожий эффект **декларативно** (INI-тег,
супероружие, боеголовка, триггер карты), а LuaAPI — **императивным вызовом
из Lua в произвольный момент**. Это и есть единственное отличие; пометка
«оставить, отличие процедурное» предложена, но финальное решение — за вами.

| функция | чем отличается | предложение |
|---|---|---|
| `house:SetCredits`, `house:AddCredits` | `SpyEffect.StolenMoney*`, `Bounty`, `TransactMoney` — реакция на событие/INI; Lua — прямой вызов в любой кадр | оставить, отличие процедурное |
| `SpawnUnit`, `SpawnInfantry` | `Deliver.Types`, `CreateUnit`, триггер 125 — декларативный спавн; Lua — вызов с координатами | оставить, отличие процедурное |
| `DetonateAt`, `DetonateAtFromUnit` | `Detonate.Warhead/Weapon`, `[Animation]►Weapon` — привязано к SUPER/анимации; Lua — детонация по координатам/от объекта | оставить, отличие процедурное |
| `unit:IronCurtain` | `IronCurtain.Duration`, `ForceShield.*` — параметры БЧ/типа; Lua — применение к конкретному объекту | оставить, отличие процедурное |
| `unit:Sell` | `UnitSell`, `Unsellable`, `AutoDeath.Behavior=sell` — правила/триггер; Lua — прямая команда продажи | оставить, отличие процедурное |
| `unit:ChronoWarpTo` | `Chronoshift.Allow`, script 10104 — конфиг/скрипт AI; Lua — вызов для конкретного юнита | оставить, отличие процедурное |
| `unit:TakeDamage` | `Crit.*`, `ExtraWarheads`, `TransactMoney` — эффект БЧ; Lua — прямой `ReceiveDamage` | оставить, отличие процедурное |
| `unit:Deploy`, `TryToDeploy`, `Undeploy` | `DeployDir`, `Ammo.AutoDeploy*`, `DeployToFire` — правила; Lua — команда в момент | оставить, отличие процедурное |
| `SetCellShrouded`, `FlushShroudRedraw`, `NativeReshroud` | `BigGap`/`SpySat` — вся карта по БЧ; Lua — per-cell в любой момент | оставить, отличие процедурное |
| `WeaponOverride.Set/Get/Clear` | Phobos `Interceptor.WeaponOverride` — перехват снаряда, иная семантика; Lua — подмена по рангу | оставить, отличие процедурное (не путать) |

## Таблица аудита

Обозначения: `A:path` = страница Ares по базовому URL выше; `P:Page#anchor` =
страница Phobos. Столбец «эквивалент» указывает статус отдельно для Ares и Phobos.

### Engine / Game / Input

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `Engine.PrintMessage` | выводит строку через игровую систему сообщений | Ares: частичный / Phobos: частичный | `A:new/superweapons/messages.html` (`Message.Launch/Detected/Abort` — CSF-метки); `P:UI#user-interface` / `P:AIS#503-print-variable-value` (только значение переменной) | оставить (нет script API) | INFERRED (docs only) |
| `Engine.WeaponExists` | проверка наличия WeaponType по ID | нет / нет | `A:new/weapons/weapontypes.html` (`[WeaponTypes]` — только объявление); `P:NEL#extra-warhead-detonations` (перечисление в `[Warheads]`, не запрос) | оставить | INFERRED (docs only) |
| `Engine.WarheadExists` | проверка наличия WarheadType по ID | нет / нет | `A:new/weapons/weapontypes.html`; `P:NEL#extra-warhead-detonations` | оставить | INFERRED (docs only) |
| `Engine.ListOverlayTypes` | перечисляет OverlayTypes строкой | нет / нет | Ares: тега нет; `P:NEL`, `P:FIL` (только `ZAdjust`, wall overlay) | оставить | INFERRED (docs only) |
| `Engine.SetHudMuted` / `IsHudMuted` | глушит HUD LuaAPI | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#disabling-keyboard-commands` (`DebugKeysEnabled` — не HUD); `P:WN#new-user-settings-in-ra2md-ini` | оставить | INFERRED (docs only) |
| `Game.GetDebugHudText` | читает текст отладочного HUD | нет / частичный | `A:ui-features/keyboardcommandshotkeys.html#debug-logging`; `P:MISC#dump-object-info` (пишет в лог, не читается скриптом) | оставить | INFERRED (docs only) |
| `Game.SetModHudText` | задаёт строку HUD | частичный / нет | `A:ui-features/releasenote.html` (`TXT_RELEASE_NOTE` — один раз через stringtable); `P:UI` | оставить | INFERRED (docs only) |
| `Game.GetModHudText` | читает строку HUD | нет / нет | Ares: геттера нет; `P:UI`, `P:AIS` | оставить | INFERRED (docs only) |
| `Input.WasKeyPressed` | edge-triggered состояние клавиши | нет / нет | `A:ui-features/keyboardcommandshotkeys.html` (назначение хоткеев); `P:UI#hotkey-commands` | оставить | INFERRED (docs only) |

### World — запросы и состояние

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetBuildings` / `GetUnits` / `GetAircraft` / `GetAllUnits` | перечисляет объекты | частичный / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82`, `#techno-type-doesn-t-exist-more-than-86` (булевы условия); `P:AIS#601-602` (аналогично) | оставить | INFERRED (docs only) |
| `World.GetWaypoint` | координаты по номеру WAYPOINT | нет / частичный | `A:new/triggerevents.html#super-weapon-near-waypoint-77`; `P:AIS#506-fire-super-weapon-at-specified-waypoint` (расширен диапазон индекса, но нет аксессора координат) | оставить | INFERRED (docs only) |
| `World.GetUnitsInRadius` | радиальный поиск юнитов | нет / частичный | `A:new/weapons/projectilerange.html` (`ProjectileRange` — конфиг, не запрос); `P:AIS#10000-10049`, `P:NEL#detonate-warhead-on-all-objects-on-map` | оставить | INFERRED |
| `World.GetSelectedUnits` / `GetSelectedTechnos` | выбранные объекты игрока | частичный / частичный | `A:new/typeselect.html` (`GroupAs=`), `A:new/triggeractions.html#set-group-149`; `P:MISC#dump-object-info` (только лог) | оставить | INFERRED (docs only) |
| `World.GetTechnoType` | ванильный снимок TechnoType | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#type-data-dumping` (дамп в `debug.log`); `P:FIL#technos`, `P:NEL#technos` (INI-теги, не API) | оставить; документировать «только ванильные поля YRpp» | INFERRED (docs only) |
| `World.GetCell` | ванильный снимок ячейки | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot` (экспорт YRM); `P:FIL`, `P:NEL` | оставить | INFERRED (docs only) |
| `World.GetAITeams` | снимок AI-команд | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#ai-base-plan-dumping` (дамп в лог); `P:AIS#script-actions` | оставить | INFERRED (docs only) |
| `World.GetFogState` / `IsLocationShrouded` / `GetFogRegion` / `IsCellLit` | чтение тумана войны | частичный / частичный | `A:new/buildings/spyeffects.html` (`SpyEffect.RevealRadar/RevealProduction`), `A:new/superweapons/types/psychicreveal.html`; `P:NEL#reveal-map-for-owner-on-impact`, `P:NEL#shroud-map-for-enemies-on-impact` (только вся карта) | оставить; документировать границу «per-cell чтение vs whole-map INI-эффект» | INFERRED (docs only) |
| `World.SetCellShrouded` / `FlushShroudRedraw` / `NativeReshroud` | re-shroud ячеек | нет / частичный | Ares: сеттера нет; `P:NEL#shroud-map-for-enemies-on-impact` (`BigGap` — вся карта, по БЧ) | оставить; write-глагол уже существует, новых не добавлять | INFERRED (docs only) |
| `World.DetonateAt` / `DetonateAtFromUnit` | детонация по координатам/от юнита | частичный / частичный | `A:new/animations.html` (`[Animation]►Weapon=`), `A:new/custommissiles.html` (`Missile.Weapon=`); `P:NEL#warhead-or-weapon-detonation-at-target-cell` (`Detonate.Warhead/Weapon`, INI) | оставить; документировать «рантайм-примитив, не INI-конфиг» | INFERRED (docs only) |
| `game.GetWaypoint` | легаси-псевдоним `World.GetWaypoint` | нет / частичный | те же источники | оставить | INFERRED (docs only) |
| `game.GetUnitsInRadius` | легаси-псевдоним радиального запроса | нет / частичный | те же источники | оставить | INFERRED |

### House

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `House.GetPlayer` / `GetCount` / `GetByIndex` | доступ к домам | нет / нет | `A:new/triggerevents.html` (ID в событиях, но нет геттера); `P:AIS#505-fire-super-weapon-at-specified-location` (`HouseIndex` — параметр действия) | оставить | INFERRED (docs only) |
| `house:GetCredits` | читает кредиты | нет / частичный | `A:new/buildings/spyeffects.html` (`StolenMoney*` — кража, не чтение); `P:NEL#generate-credits-on-impact` (`TransactMoney`) | оставить | INFERRED (docs only) |
| `house:SetCredits` / `AddCredits` | меняет кредиты | частичный / частичный | `A:new/buildings/spyeffects.html`, `A:new/bounty.html`; `P:NEL#generate-credits-on-impact` | оставить (уже есть; write-глаголы новых не добавлять) | INFERRED (docs only) |
| `house:GetPowerOutput` / `GetPowerDrain` | мощность: выработка/потребление | нет / частичный | `A:new/triggeractions.html#auxiliary-power-146` (только сеттер); `P:UI#power-delta-counter` (дисплей дельты, не значения) | оставить | INFERRED (docs only) |
| `house:GetName` | имя дома | частичный / нет | `A:ui-features/modinfo.html` (`[VersionInfo]►Name=` — имя мода, не дома); `P:UI`, `P:AIS` | оставить | INFERRED (docs only) |
| `house:GetAIDifficulty` | сложность AI из лобби | нет / нет | `A:ui-features/commandlinearguments.html` (`-AI-CONTROL`); `P:FIL#skirmish-ai-behavior-dehardcode` | оставить | INFERRED (docs only) |
| `house:IsHuman` | признак человеческого игрока | частичный / частичный | `A:new/superweapons/availability.html` (`SW.AllowPlayer/AllowAI`); `P:NEL#convert-technotype-on-owner-house-change` (`Convert.ComputerToHuman`) | оставить | INFERRED |
| `house:IsAlliedWith` | проверка союза | нет / нет | Ares: тега нет; `P:NEL#generate-credits-on-impact` (Affected House Enumeration — фильтр, не запрос) | оставить | INFERRED (docs only) |
| `house:SpawnUnit` / `SpawnInfantry` | спавн юнитов из Lua | частичный / частичный | `A:new/superweapons/types/unitdelivery.html` (`Deliver.Types/Owner`); `P:NEL#new-types-ingame-entities` (`CreateUnit.*`), `P:AIS` (триггер 125) | оставить (уже есть; реальный примитив, не INI-механика) | INFERRED (docs only) |
| `house:GetSupers` | снимок супероружий дома | частичный / нет | `A:new/superweapons/buildings.html` (`SuperWeapons=`), `A:new/superweapons/availability.html` (`SW.AlwaysGranted`); `P:AIS#505`, `P:NEL#spy-effects` | оставить | INFERRED (docs only) |
| `house:GetOwnedCount` / `GetActiveCount` / `GetProducedCount` | счётчики по типам | частичный / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82`, `#techno-type-doesn-t-exist-more-than-86`; `P:AIS#601-602`, `P:UI#harvester-counter` | оставить | INFERRED (docs only) |

### Techno

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `unit:GetTypeName` | INI-тип объекта | нет / нет | Ares: только дамп типов в лог; `P:NEL#convert-technotype` (меняет тип, не читает) | оставить | INFERRED (docs only) |
| `unit:GetHealth` / `GetMaxHealth` | текущее/макс. HP | нет / частичный | Ares: тега нет; `P:UI#digital-display` (`InfoType=health` — рисуемый счётчик), `P:NEL#shields` (второй пул) | оставить; документировать «ванильный Health, щит не учитывается» | INFERRED (docs only) |
| `unit:SetHealthRatio` | ставит HP в процентах | частичный / частичный | `A:new/selfheal.html` (`SelfHealing.Max/Amount`); `P:NEL#initial-strength-for-technotypes-and-cloned-infantry`, `P:NEL#shields` | оставить (уже есть) | INFERRED (docs only) |
| `unit:GetVeterancy` | текущий ранг | частичный / частичный | `A:new/buildings/spyeffects.html` (`SpyEffect.*Veterancy`), `A:new/veteranabilities.html`; `P:NEL#promotion-animation`, `P:FIL#customizable-veterancy-insignias` | оставить | INFERRED (docs only) |
| `unit:GetAmmo` / `SetAmmo` | боезапас | нет / частичный | `A:new/weapons/ammo.html` (`[Weapon]►Ammo=` — требование); `P:UI#digital-display` (`InfoType=ammo`), `P:NEL#shared-ammo`, `A:new/reload.html` | оставить; документировать «ванильный Ammo; Ares/Phobos-семантика shared ammo не отражается» | INFERRED (docs only) |
| `unit:GetTurretAnimFrame` / `SetTurretAnimFrame` / `GetTurretAnimFrameCount` | HVA-кадр башни | нет / нет | Ares: тега нет; `P:FIL`, `P:REL` (только `TurretOffset`, voxel shadow) | оставить | INFERRED (docs only) |
| `unit:GetCost` | цена из правил | частичный / нет | `A:new/buildtime.html` (`BuildTime.Cost=` «вместо фактического Cost» — переопределение); `P:NEL` (нет аксессора) | оставить; документировать «ванильный Cost, не BuildTime.Cost» | INFERRED (docs only) |
| `unit:GetBaseSpeed` | базовая скорость | нет / нет | `A:new/attacheffect.html` (`SpeedMultiplier` — модификатор); `P:NEL#attached-effects`, `P:REL` | оставить | INFERRED (docs only) |
| `unit:GetSight` | обзор в клетках | частичный / нет | `A:new/sight.html` (поддержка `Sight > 10`); `P:FIL`, `P:NEL` | оставить | INFERRED (docs only) |
| `unit:SetSpeedPercent` | задаёт процент скорости | частичный / частичный | `A:new/attacheffect.html` (`SpeedMultiplier`); `P:NEL#attached-effects`, `P:FIL` | оставить (уже есть) | INFERRED (docs only) |
| `unit:GetOwner` | дом-владелец | частичный / нет | `A:new/superweapons/types/unitdelivery.html` (`Deliver.Owner`), `A:new/killingdrivers.html`; `P:NEL`, `P:AIS` | оставить | INFERRED (docs only) |
| `unit:GetPosition` | координаты объекта | нет / нет | Ares: тега нет; `P:NEL` (`CreateUnit.SpawnHeight`), `P:UI#digital-display` | оставить | INFERRED (docs only) |
| `unit:IsAlive` | валидность объекта | нет / нет | `P:NEL#kill-object-automatically` (`AutoDeath.*` убивает, не запрашивает); `P:AIS#600` | оставить | INFERRED (docs only) |
| `unit:GetDistanceTo` | расстояние между объектами | нет / нет | `A:new/weapons/projectilerange.html`; `P:AIS#10050-10099`, `P:NEL` | оставить | INFERRED (docs only) |
| `unit:GetId` / `GetKind` | ID / категория объекта | нет / нет | `P:FIL#buildings-considered-as-vehicles` (`ConsideredVehicle` меняет категорию, но не даёт аксессора) | оставить | INFERRED (docs only) |
| `unit:GetPassengerCount` / `GetPassengers` | пассажиры | частичный / частичный | `A:new/initialpayload.html` (`InitialPayload.Nums`), `A:new/passengers.html`; `P:UI#digital-display` (`InfoType=passengers`), `P:NEL#automatic-passenger-deletion` | оставить | INFERRED (docs only) |
| `unit:HealPassengers` | лечит пассажиров | нет / нет | Ares: нет тега лечения пассажиров (`SelfHealing` — себя); `P:NEL#automatic-passenger-deletion` (только возврат кредитов) | оставить | INFERRED (docs only) |
| `unit:Scatter` | команда рассыпаться | частичный / нет | `A:new/warheads/general.html#prevent-scattering` (запрет, не команда); `P:REL` (Anim/Splash scatter — другая механика) | оставить | INFERRED (docs only) |
| `unit:MoveTo` | команда движения | нет / частичный | Ares: нет; `P:AIS#10050-10099` (скрипты управления движением) | оставить | INFERRED (docs only) |
| `unit:ChronoWarpTo` | телепортация юнита | частичный / частичный | `A:new/chronoshift.html` (`Chronoshift.Allow/IsVehicle`); `P:AIS#10104-chronoshift-to-enemy-base`, `P:FIL#customizable-teleport-chrono-locomotor-settings-per-technotype` | оставить | INFERRED (docs only) |
| `unit:GetHarvestLocation` / `HarvestAt` / `ForceHarvestAt` | добыча ресурсов | нет / нет | `A:new/harvesters.html` (`Harvester.LongScan/ShortScan` — настройка); `P:UI#harvester-counter`, `P:AIS` | оставить | INFERRED (docs only) |
| `unit:Hunt` | команда Hunt | нет / частичный | `A:new/scripts.html` (только AI team script); `P:FIL#skirmish-ai-behavior-dehardcode` | оставить | INFERRED (docs only) |
| `unit:Attack` | команда атаки | нет / частичный | `A:new/cursors.html`; `P:AIS#10000-10049`, `P:NEL` (`AITargetTypes`) | оставить | INFERRED (docs only) |
| `unit:Stop` | команда Stop | нет / нет | Ares: нет; `P:NEL#no-manual-move` (ограничение, не команда) | оставить | INFERRED (docs only) |
| `unit:Unload` | выгрузка пассажиров | частичный / частичный | `A:new/passengers.html`, `A:new/manual.html#no-manual-passenger-unload`; `P:AIS#10103`, `P:FIL` (`KickOutPassengers`) | оставить | INFERRED (docs only) |
| `unit:GetMission` | текущая миссия | нет / нет | `P:NEL` (`CreateUnit.Mission` задаёт начальную, не читает) | оставить | INFERRED (docs only) |
| `unit:IsIdle` | признак простоя | нет / частичный | `P:UI#harvester-counter` (счётчик простаивающих комбайнов) | оставить | INFERRED (docs only) |
| `unit:IsAttacking` / `Return` | состояние атаки / возврат авиации | нет / нет | `A:new/additionalarmortypesandverses.html` (`Versus.*.ForceFire` — конфиг); `P:AIS`, `P:FIL` | оставить | INFERRED (docs only) |
| `unit:IsOnFloor` / `IsInAir` / `IsLanding` | состояние полёта/посадки | нет / частичный | `P:NEL` (`AlwaysSpawnOnGround`), `P:FIL` (`HeightShadowScaling`, `AircraftDockingDir`); `A:new/warheads/sonar.html` (`Sonar.Duration` влияет на airborne) | оставить | INFERRED (docs only) |
| `unit:Deploy` / `TryToDeploy` / `Undeploy` | команды разворачивания | частичный / частичный | `A:new/deploydir.html`, `A:new/typeconversion.html`; `P:FIL` (`Ammo.AutoDeploy*`, `DeployToFire`) | оставить | INFERRED (docs only) |
| `unit:CanDeployNow` / `IsDeployed` / `IsDeploying` / `IsUndeploying` | состояния разворачивания | частичный / частичный | `A:new/cloak/cloakstates.html` (`Cloakable.Deployed`); `P:FIL` (`DeployingAnim.ReverseForUndeploy`, ammo-gates) | оставить | INFERRED (docs only) |
| `unit:GetTarget` | текущая цель | нет / нет | `A:new/additionalarmortypesandverses.html` (`PassiveAcquire` — конфиг); `P:FIL`, `P:WN` | оставить | INFERRED (docs only) |
| `unit:TakeDamage` | наносит урон через ReceiveDamage | нет / частичный | `A:new/warheads/general.html` (`AffectsEnemies`, `AllowZeroDamage`); `P:NEL#extra-warhead-detonations`, `P:NEL#generate-credits-on-impact` | оставить | INFERRED (docs only) |
| `unit:IronCurtain` | неуязвимость на N кадров | частичный / частичный | `A:new/warheads/ironcurtain.html` (`IronCurtain.Duration/Cap`, `Modifier`); `P:FIL#iron-curtain-force-shield-effects-on-organics-customization`, `P:NEL` (`Shield.Penetrate`) | оставить; документировать «ванильный IronCurtain, не Shield» | INFERRED (docs only) |
| `unit:Sell` | продажа здания | частичный / частичный | `A:new/sellunit.html` (`UnitSell=`, `Unsellable=`); `P:FIL` (`UndeploysInto.Sellable`), `P:NEL#kill-object-automatically` (`AutoDeath.Behavior=sell`) | оставить | INFERRED (docs only) |

### AI / WeaponOverride / DynamicFow

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `AI.CountUnit` | счётчик юнитов в очереди | нет / частичный | `A:new/triggerevents.html#house-owns-techno-type-81-82` (условие, не AI-запрос); `P:NEL#kill-object-automatically`, `P:UI#harvester-counter` | оставить | INFERRED (docs only) |
| `WeaponOverride.Set` / `Get` / `Clear` | подмена оружия по рангу | нет / частичный | Ares: тега нет; `P:NEL#projectile-interception-logic` (`Interceptor.WeaponOverride` — иная семантика: перехват снаряда) | оставить; **не путать** с Phobos `Interceptor.WeaponOverride` | INFERRED (docs only) |
| `DynamicFow.SetCell` / `ClearCells` / `SetOverrideFrame` / `GetMarkCount` | per-cell визуальные метки тумана | нет / частичный | Ares: сеттера нет; `P:NEL#shroud-map-for-enemies-on-impact`, `P:NEL#reveal-map-for-owner-on-impact` (только вся карта) | оставить (уже есть, draw-only) | INFERRED (docs only) |
| `DynamicFow.CameraTestEnabled` / `GetViewportCenterCell` | состояние камеры | нет / нет | `P:UI#-next-idle-harvester` (хоткеи центрируют, но не открывают состояние); Ares: тега нет | оставить | INFERRED (docs only) |

### Планируемые P0

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetWeaponType(id)` (P0) | читает ванильные поля WeaponType в Lua | нет / нет, но есть ext-данные Phobos | `A:new/weapons/weapontypes.html` (`[WeaponTypes]` — только объявление); `P:NEL#extra-warhead-detonations` (`ExtraWarheads`, `.DamageOverrides` хранятся в ext WeaponType и **не видны** ванильным чтением) | **оставить**; явно документировать «только ванильные поля YRpp; Phobos ExtraWarheads не включает» | INFERRED (docs only) |
| `World.GetWarheadType(id)` (P0) | читает ванильные поля WarheadType в Lua | нет / нет, но есть ext-данные Phobos | `A:new/weapons/weapontypes.html` (`[Warheads]`); `P:FIL#fixed-or-improved-logics`, `P:NEL`, `P:WN#from-vanilla` (`Shield.Penetrate`, `Crit.*`, `TransactMoney`, `DetonateOnAllMapObjects`, `EffectsRequireVerses`) | **оставить**; документировать «только ванильные поля; Phobos-эффекты не включает» | INFERRED (docs only) |
| `GetTechnoType.Armor` (P0) | базовый тип брони TechnoType | частичный / частичный | `A:new/additionalarmortypesandverses.html` (`[ArmorTypes]`, новые значения); `P:NEL#shields` (`[ShieldType] Armor`, `InheritArmorFromTechno` переопределяет на рантайме) | оставить; пометить «базовое значение, щит/новые типы не учитываются» | VERIFIED / UNKNOWN (ext Ares) |
| `GetTechnoType.Weapons/EliteWeapons` (P0) | только **непустые** ванильные слоты + `ValidWeaponCount`/`ValidEliteWeaponCount` | частичный / частичный | `TechnoTypeClass.h:99,386,390-392` (18 физических слотов, `WeaponCount`); ModEnc `WeaponX` (в YR — Weapon1..Weapon17); `A:new/gunner.html#more-turrets-and-weapons` (>18 — ext Ares); `P:NEL#extra-warhead-detonations` | оставить; пустые слоты не возвращаются, счётчики не равны Ares `WeaponCount`; граница «Ares >18 и ExtraWarheads не видны» | VERIFIED / UNKNOWN (ext) |
| `GetTechnoType.Prerequisite` (P0) | базовый список prerequisite | частичный / нет | `A:new/prerequisites.html` (`Prerequisite.Negative/Lists/StolenTechs/RequiredTheaters` — в ext); `P:FIL`, `P:NEL` | оставить; документировать «только базовый список YRpp» | VERIFIED / UNKNOWN (ext) |
| `GetTechnoType.OwnerFlags/RequiredHouses/ForbiddenHouses` (P0) | ванильные биты домов | частичный / нет | `A:new/prerequisites.html#require-factory-built-by-country` (`FactoryOwners`, `FactoryOwners.Forbidden` — **другое** поле); `A:new/superweapons/availability.html` (`SW.RequiredHouses` — для SW); `P:NEL`, `P:AIS` | оставить; документировать, что `FactoryOwners`/`SW.*` — не это поле | INFERRED (docs only) |
| `GetTechnoType.Cloakable` (P0) | флаг маскировки типа | частичный / частичный | `A:new/cloak/cloakstates.html` (`Cloakable.Allowed/Deployed/Powered`), `A:new/attacheffect.html`; `P:NEL#attached-effects` (`AttachEffect.Cloakable`) | оставить; пометить «значение типа; временный cloak из AttachEffect не отражается» | INFERRED |
| `GetTechnoType.Crusher/OmniCrusher` (P0) | флаг давки | частичный / частичный | `A:new/omnicrusher.html` (`OmniCrusher.Aggressive`); `P:FIL` (`TiltsWhenCrushes.*`, `CrushSlowdownMultiplier`) | оставить | INFERRED (docs only) |
| `GetTechnoType.DetectDisguise` (P0) | раскрытие шпионов | нет / нет | Ares: `DetectDisguise` в корпусе отсутствует; `P:AIS`, `P:FIL`, `P:NEL` | оставить | INFERRED (docs only) |
| `GetTechnoType.MovementZone/SpeedType` (P0) | зона движения / тип скорости | нет / частичный | Ares: тегов нет; `P:FIL`, `P:WN` | оставить | INFERRED |
| `GetTechnoType.ResourceGatherer` (P0) | флаг комбайна | частичный / частичный | `A:new/buildings/basebuilding.html#extending-base-space-of-the-ai` (vanilla `ResourceGatherer` влияет на AI); `P:UI#harvester-counter`, `P:AIS` | оставить | INFERRED |
| `GetTechnoType.OpenTopped` (P0) | открытый транспорт | нет / частичный | Ares: только багфиксы OpenTopped; `P:NEL` (`OpenTopped.UseTransportRangeModifiers`, `CheckTransportDisableWeapons`) | оставить | INFERRED (docs only) |
| `GetTechnoType.BuildTimeMultiplier` (P0) | множитель времени постройки | частичный / нет | `A:new/buildtime.html` (`BuildTime.Speed/MultipleFactory/Cost` переопределяют эффективное время); `P:FIL`, `P:NEL` | оставить; документировать «ванильный множитель, не эффективное время Ares» | INFERRED (docs only) |
| `GetTechnoType.VeteranAbilities/EliteAbilities` (P0) | ванильные биты ветеранских бонусов | частичный / нет | `A:new/veteranabilities.html` (новые значения `EMPIMMUNE`, `RADIMMUNE`, `PROTECTED_DRIVER` и др.); `P:NEL#promotion-animation`, `P:FIL#customizable-veterancy-insignias` | оставить; документировать «только ванильные биты AbilitiesStruct» | VERIFIED / UNKNOWN (ext Ares) |

### Планируемые P1

| функция | что делает | эквивалент Ares / Phobos | доказательство | решение | грейд |
|---|---|---|---|---|---|
| `World.GetMapInfo` / `CellExists` (P1) | границы карты / проверка клетки | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot` (экспорт YRM); `P:NEL`, `P:FIL` | оставить | INFERRED (docs only) |
| расширение `World.GetCell` (P1) | ID объекта/тэга/туннеля, соседи | нет / нет | `A:ui-features/keyboardcommandshotkeys.html#map-snapshot`; `P:FIL#passable-buildable-upon-terraintypes` | оставить; не добавлять `Passability` | INFERRED (docs only) |
| `house:GetFactories()` (P1) | read-only перепись очередей | частичный / частичный | `A:new/buildings/factoriesandcloning.html`, `A:new/prerequisites.html` (`BuiltAt`, `Factory.ExplicitOnly`, `FactoryOwners`); `P:NEL#allowed-disallowed-types-for-factoryplant`, `P:FIL#forbid-parallel-ai-queues` | оставить (только чтение, не управление производством) | INFERRED (docs only) |
| `World.GetBullets()` (P1) | read-only снимок снарядов | частичный / нет | `A:new/custommissiles.html` (`Missile.Custom`), `A:new/projectiles/ranged.html`; `P:NEL#projectile-interception-logic` | оставить | VERIFIED / INFERRED |

## Итог решений

- **Удалять нечего:** полного эквивалента не найдено; для Ares 3.0p1 это
  `UNKNOWN` (закрытый исходник), для Phobos — `VERIFIED` по исходнику v0.5-alpha2.
- **Имена не меняются:** пересечения — INI-теги/триггеры и C ABI Interop, но не
  Lua-интерфейс; терминология LuaAPI остаётся императивной.
- **Процедурное отличие:** список функций выше передан пользователю; решение
  «оставить» не принято автором аудита единолично.
- **Отложить:** hook-зависимые и write-глаголы остаются вне 0.3.0 по §5 плана.
- **Документация:** для P0 добавлена оговорка «только ванильные значения YRpp;
  ext-данные Ares/Phobos не отражаются», а для `Weapons`/`EliteWeapons` —
  «только непустые слоты, счётчики `ValidWeaponCount`/`ValidEliteWeaponCount`».

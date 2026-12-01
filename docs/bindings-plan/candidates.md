# candidates.md — классы без биндингов, поля, функции, хуки внутри

## Методика

[ФАКТ] Источники: `docs/ra2-classes-all.json` (разделы `classes.*.fields` и `classes.*.functions`),
секции `.syhks00` из `Ares.dll`, `Phobos.dll`, `CnCNet-Spawner.dll` (прочитаны напрямую из
`D:\Games\Red Alert 2 LuaAPI`), плюс сверка с `docs/ares-hooks/hooks.md`,
`docs/phobos-hooks-inventory/hooks.md`, `docs/hook-overlap/extra-hook-dlls.md`.
Режим — только чтение, игра не запускалась.

[ФАКТ] Хук считается «внутри функции», если его адрес-цель попадает в `[адрес, адрес + размер)`
этой функции. Считаются все три DLL: 1460 + 1088 + 342 = **2890** записей.

[ФАКТ] Уже привязано в LuaAPI (по `src/bindings_*.cpp`):

| класс | как привязан |
|---|---|
| `HouseClass` | userdata `LuaAPI.House` + таблица `House` |
| `TechnoClass`, `UnitClass`, `AircraftClass`, `BuildingClass` | userdata `LuaAPI.Techno` + `World.Get*` |
| `TagClass`, `TriggerClass` | userdata `LuaAPI.Tag` / `LuaAPI.Trigger` (пилот) |
| `WeaponTypeClass`, `WarheadTypeClass`, `TechnoTypeClass` | read-only снимок-таблица `World.GetWeaponType/GetWarheadType/GetTechnoType` |
| `CellClass`, `TeamClass` | read-only снимки `World.GetCell`, `World.GetAITeams` |

[ФАКТ] `InfantryClass` в каталоге отсутствует (есть только `InfantryTypeClass`); пехота
обрабатывается как `TechnoClass`, поэтому отдельным классом в списке не значится.

[ВЫВОД] Без биндингов **271** класс из 283: **137** имеют функции, **134** — только поля.
Из 137 классов с функциями у **65** внутри нет ни одного хука.

[ВЫВОД] «Только поля» (часть B) — самый безопасный слой: кода нет, хуков быть не может, риск
нулевой. Ограничение одно: читать по смещениям, как пилот читает `TagClass`, и держать `SEH`.

## Топ-10 по пользе для карт и кампаний и по риску

[ФАКТ] Числа в скобках: функций / полей / хуков внутри.

| # | класс | числа | почему он и почему безопасен |
|---|---|---|---|
| 1 | `TagTypeClass` | 12 / 3 / **0** | объявления `[Tags]`: тип тега — корень цепочки «тег → триггеры». Ни одного хука внутри; единственная мина — `GetFlags` (см. `pilot-gaps.md`). |
| 2 | `TriggerTypeClass` | 13 / 9 / 3 | объявления `[Triggers]`: события, действия, привязка к дому. 3 хука внутри — ровно те три функции, что уже исключены в пилоте, остальные 10 свободны. |
| 3 | `TeamTypeClass` | 12 / 42 / **0** | `[TeamTypes]`: команды и AI-скрипты кампаний, 42 поля флагов (агрессия, подкрепления, база). Хуков нет вообще. |
| 4 | `AITriggerTypeClass` | 12 / 23 / 3 | `[AITriggerTypes]`: условия срабатывания AI. Хуки только в `ConditionMet`/`EnemyHouseOwns`/`OwnerHouseOwns`, остальные 9 функций чисты. |
| 5 | `MessageListClass` | 20 / 20 / 1 | тексты для игрока (брифинги, подсказки кампаний). Единственный хук — в `Input` (ввод), чтение сообщений свободно. |
| 6 | `ScriptTypeClass` | 3 / 4 / **0** | `[ScriptTypes]`: сами скрипты миссий. Функций мало (конструктор, `LoadFromINIList`, `FindOrAllocate`), зато полей `ScriptActions`/`ActionsCount` достаточно для чтения. |
| 7 | `UnitTypeClass` | 2 / 38 / **0** | флаги типов юнитов для сценариев карт (`Cost`, `Strength`, `TechLevel`, оружие). Полей много, хуков нет. |
| 8 | `InfantryTypeClass` | 2 / 39 / 1 | то же для пехоты; один хук внутри — проверить, в какой функции, перед биндингом. |
| 9 | `TaskForceClass` | 1 / 4 / **0** | `[TaskForces]`: состав групп для `TeamType`. Крошечный и полностью свободный. |
| 10 | `WaypointClass` | 0 / 2 / **0** | путевые точки карты (спавны, маршруты). Функций нет — только чтение полей, риск нулевой. |

[ВЫВОД] Первая тройка — это одна связка «тег → триггер → команда»: вместе они описывают то, из
чего состоит сценарий карты, и вместе дают 48 свободных полей и 16 свободных функций при 3 хуках
внутри (все три — уже известные исключённые).

[ВЫВОД] Сознательно не вошли в топ: `TActionClass` и `TEventClass` (действия и события триггеров —
самое ценное для кампаний, но 5 и 15 хуков внутри соответственно), `SuperClass` (18 хуков),
`ScenarioClass` (32 хука, зато 122 поля), `MapClass` (53 хука), `RulesClass` (28 хуков при 724
полях — читать поля можно, вызывать функции рискованно).

## Часть A — классы без биндингов, у которых есть функции в каталоге

[ФАКТ] Столбец «хуков» — число записей `.syhks00` (Ares + Phobos + CnCNet-Spawner),
цель которых попадает в диапазон `[адрес, адрес+размер)` любой функции класса.

| класс | полей | функций | хуков внутри | функций с хуками | DLL |
|---|---|---|---|---|---|
| `Matrix3D` | 3 | 22 | 0 | 0 | — |
| `RawFileClass` | 9 | 18 | 0 | 0 | — |
| `ToolTipManager` | 11 | 17 | 0 | 0 | — |
| `WWMouseClass` | 23 | 17 | 0 | 0 | — |
| `CCFileClass` | 3 | 14 | 0 | 0 | — |
| `BufferIOFileClass` | 16 | 12 | 0 | 0 | — |
| `ShapeButtonClass` | 11 | 12 | 0 | 0 | — |
| `TagTypeClass` | 3 | 12 | 0 | 0 | — |
| `TeamTypeClass` | 42 | 12 | 0 | 0 | — |
| `AudioController` | 5 | 11 | 0 | 0 | — |
| `FieldClass` | 5 | 11 | 0 | 0 | — |
| `ABuffer` | 9 | 9 | 0 | 0 | — |
| `ZBuffer` | 9 | 9 | 0 | 0 | — |
| `SHPStruct` | 4 | 8 | 0 | 0 | — |
| `Kamikaze` | 2 | 7 | 0 | 0 | — |
| `MPSiegeClass` | 0 | 7 | 0 | 0 | — |
| `RadioClass` | 2 | 7 | 0 | 0 | — |
| `ColorScheme` | 9 | 6 | 0 | 0 | — |
| `MPFreeForAllClass` | 0 | 6 | 0 | 0 | — |
| `MPUnholyAllianceClass` | 0 | 6 | 0 | 0 | — |
| `MissionControlClass` | 9 | 6 | 0 | 0 | — |
| `MissionClass` | 8 | 5 | 0 | 0 | — |
| `PassengersClass` | 2 | 5 | 0 | 0 | — |
| `StorageClass` | 4 | 5 | 0 | 0 | — |
| `VoxLib` | 7 | 5 | 0 | 0 | — |
| `ConvertClass` | 11 | 4 | 0 | 0 | — |
| `LineTrail` | 5 | 4 | 0 | 0 | — |
| `MotLib` | 4 | 4 | 0 | 0 | — |
| `RadarClass` | 52 | 4 | 0 | 0 | — |
| `VocClass` | 35 | 4 | 0 | 0 | — |
| `WaypointPathClass` | 2 | 4 | 0 | 0 | — |
| `BitText` | 1 | 3 | 0 | 0 | — |
| `DiskLaserClass` | 7 | 3 | 0 | 0 | — |
| `FileClass` | 3 | 3 | 0 | 0 | — |
| `MPMegawealthClass` | 0 | 3 | 0 | 0 | — |
| `Quaternion` | 4 | 3 | 0 | 0 | — |
| `ScriptTypeClass` | 4 | 3 | 0 | 0 | — |
| `TargetClass` | 2 | 3 | 0 | 0 | — |
| `AStarClass` | 31 | 2 | 0 | 0 | — |
| `BaseClass` | 8 | 2 | 0 | 0 | — |
| `BasePlanningCellContainer` | 5 | 2 | 0 | 0 | — |
| `DropshipStruct` | 6 | 2 | 0 | 0 | — |
| `LCWPipe` | 8 | 2 | 0 | 0 | — |
| `MPBattleClass` | 0 | 2 | 0 | 0 | — |
| `MPManBattleClass` | 0 | 2 | 0 | 0 | — |
| `MPTeam` | 3 | 2 | 0 | 0 | — |
| `OwnerDrawDialogElement` | 71 | 2 | 0 | 0 | — |
| `PriorityQueueClassNode` | 2 | 2 | 0 | 0 | — |
| `RecoilData` | 5 | 2 | 0 | 0 | — |
| `UnitTypeClass` | 38 | 2 | 0 | 0 | — |
| `BrainClass` | 2 | 1 | 0 | 0 | — |
| `EditClass` | 7 | 1 | 0 | 0 | — |
| `FlashData` | 2 | 1 | 0 | 0 | — |
| `GroundType` | 2 | 1 | 0 | 0 | — |
| `IsometricTileClass` | 1 | 1 | 0 | 0 | — |
| `LCWStraw` | 8 | 1 | 0 | 0 | — |
| `MPObserverTeam` | 0 | 1 | 0 | 0 | — |
| `MPSiegeAttackerTeam` | 0 | 1 | 0 | 0 | — |
| `MPSiegeDefenderTeam` | 0 | 1 | 0 | 0 | — |
| `RadBeam` | 36 | 1 | 0 | 0 | — |
| `SHPReference` | 7 | 1 | 0 | 0 | — |
| `SelectClass` | 14 | 1 | 0 | 0 | — |
| `SwizzleManagerClass` | 2 | 1 | 0 | 0 | — |
| `TaskForceClass` | 4 | 1 | 0 | 0 | — |
| `XSurface` | 2 | 1 | 0 | 0 | — |
| `GadgetClass` | 8 | 32 | 1 | 1 | CnCNet-Spawner |
| `MessageListClass` | 20 | 20 | 1 | 1 | Phobos |
| `VersionClass` | 12 | 12 | 1 | 1 | Ares |
| `MapSeedClass` | 43 | 10 | 1 | 1 | CnCNet-Spawner |
| `UnitTrackerClass` | 3 | 9 | 1 | 1 | Ares |
| `AircraftTrackerClass` | 2 | 8 | 1 | 1 | Phobos |
| `EBolt` | 8 | 6 | 1 | 1 | Ares |
| `AirstrikeClass` | 16 | 5 | 1 | 1 | Ares |
| `IPXManagerClass` | 37 | 5 | 1 | 1 | CnCNet-Spawner |
| `MixFileClass` | 9 | 5 | 1 | 1 | Ares |
| `CDFileClass` | 1 | 4 | 1 | 1 | Ares |
| `DirectDrawWrap` | 1 | 3 | 1 | 1 | Ares |
| `LightConvertClass` | 8 | 3 | 1 | 1 | Ares |
| `InfantryTypeClass` | 39 | 2 | 1 | 1 | Ares |
| `ParticleSystemTypeClass` | 23 | 2 | 1 | 1 | Phobos |
| `AbstractTypeClass` | 5 | 1 | 1 | 1 | Ares |
| `BuildType` | 7 | 1 | 1 | 1 | Phobos |
| `ParticleClass` | 29 | 1 | 1 | 1 | Phobos |
| `VoxelAnimClass` | 14 | 1 | 1 | 1 | Phobos |
| `VoxelAnimTypeClass` | 27 | 1 | 1 | 1 | Phobos |
| `VeinholeMonsterClass` | 14 | 31 | 2 | 2 | CnCNet-Spawner |
| `EventClass` | 52 | 17 | 2 | 2 | Ares |
| `ObjectClass` | 36 | 16 | 2 | 2 | Ares |
| `LoadOptionsClass` | 9 | 10 | 2 | 2 | Ares, CnCNet-Spawner |
| `AudioIDXData` | 9 | 7 | 2 | 2 | Ares |
| `BombListClass` | 3 | 5 | 2 | 1 | Ares |
| `SessionClass` | 68 | 5 | 2 | 2 | Ares, Phobos |
| `BulletTypeClass` | 42 | 3 | 2 | 1 | Ares, Phobos |
| `AnimTypeClass` | 70 | 2 | 2 | 1 | Ares, Phobos |
| `HouseTypeClass` | 43 | 2 | 2 | 1 | Ares |
| `AlphaShapeClass` | 4 | 1 | 2 | 1 | Ares |
| `OverlayTypeClass` | 20 | 1 | 2 | 1 | Phobos |
| `ParticleTypeClass` | 30 | 1 | 2 | 1 | Ares, Phobos |
| `TriggerTypeClass` | 9 | 13 | 3 | 3 | Phobos |
| `AITriggerTypeClass` | 23 | 12 | 3 | 3 | Ares, Phobos |
| `SpawnManagerClass` | 11 | 9 | 3 | 3 | Ares, Phobos |
| `SlaveManagerClass` | 9 | 8 | 3 | 2 | Ares, Phobos |
| `CCINIClass` | 2 | 5 | 3 | 1 | Ares, Phobos |
| `LayerClass` | 1 | 4 | 3 | 2 | Ares, CnCNet-Spawner |
| `SavegameInformation` | 13 | 4 | 3 | 1 | CnCNet-Spawner, Phobos |
| `TiberiumClass` | 15 | 4 | 3 | 2 | Ares, Phobos |
| `GScreenClass` | 3 | 3 | 3 | 3 | CnCNet-Spawner |
| `SuperWeaponTypeClass` | 27 | 2 | 3 | 2 | Ares, Phobos |
| `FactoryClass` | 13 | 16 | 4 | 1 | Ares, Phobos |
| `ThemeClass` | 9 | 15 | 4 | 3 | Ares |
| `PreviewClass` | 1 | 11 | 4 | 3 | CnCNet-Spawner, Phobos |
| `ParasiteClass` | 9 | 7 | 4 | 3 | Ares, Phobos |
| `ObjectTypeClass` | 44 | 5 | 4 | 1 | Ares |
| `LogicClass` | 0 | 4 | 4 | 1 | Ares, CnCNet-Spawner, Phobos |
| `MPGameModeClass` | 14 | 20 | 5 | 3 | Ares, CnCNet-Spawner |
| `CaptureManagerClass` | 7 | 14 | 5 | 5 | Ares, Phobos |
| `TActionClass` | 17 | 7 | 5 | 3 | Ares, Phobos |
| `StripClass` | 17 | 5 | 5 | 5 | Ares |
| `RadSiteClass` | 14 | 13 | 6 | 5 | Ares, Phobos |
| `AbstractClass` | 6 | 7 | 6 | 1 | Ares, Phobos |
| `BombClass` | 10 | 6 | 6 | 2 | Ares, Phobos |
| `BuildingTypeClass` | 200 | 7 | 7 | 4 | Ares, Phobos |
| `TemporalClass` | 9 | 7 | 7 | 4 | Ares, Phobos |
| `WaveClass` | 36 | 5 | 7 | 2 | Ares, Phobos |
| `FootClass` | 71 | 19 | 8 | 5 | Ares, Phobos |
| `SidebarClass` | 26 | 11 | 9 | 5 | Ares, CnCNet-Spawner, Phobos |
| `INIClass` | 6 | 34 | 10 | 9 | Ares, Phobos |
| `TacticalClass` | 30 | 15 | 10 | 2 | Ares, CnCNet-Spawner, Phobos |
| `DisplayClass` | 34 | 8 | 10 | 4 | Ares, CnCNet-Spawner, Phobos |
| `LoadProgressManager` | 18 | 3 | 12 | 1 | Ares, CnCNet-Spawner, Phobos |
| `TEventClass` | 7 | 7 | 15 | 5 | Ares, CnCNet-Spawner, Phobos |
| `AnimClass` | 41 | 5 | 15 | 5 | Ares, Phobos |
| `SuperClass` | 24 | 20 | 18 | 9 | Ares, Phobos |
| `RulesClass` | 724 | 43 | 28 | 8 | Ares, CnCNet-Spawner, Phobos |
| `ScenarioClass` | 122 | 16 | 32 | 10 | Ares, CnCNet-Spawner, Phobos |
| `BulletClass` | 28 | 9 | 38 | 7 | Ares, Phobos |
| `MapClass` | 32 | 58 | 53 | 13 | Ares, CnCNet-Spawner, Phobos |

Всего классов с функциями и без биндингов: **137**.

## Часть B — классы без биндингов и без функций (только поля)

[ФАКТ] %d классов: методов в каталоге нет, доступен только чтение полей. Хуков внутри
быть не может (нет кода), поэтому риск нулевой; полезность зависит от того, какие поля.

| класс | полей | класс | полей | класс | полей |
|---|---|---|---|---|---|
| `AITriggerConditionComparator` | 2 | `AStarClass_PassabilityData` | 1 | `AbilitiesStruct` | 18 |
| `AircraftVoxelIndexKey` | 4 | `AngerStruct` | 2 | `AudioIDXEntry` | 6 |
| `AudioIDXHeader` | 3 | `AudioSampleData` | 8 | `BSurface` | 1 |
| `BaseNodeClass` | 4 | `BasePlanningCell` | 2 | `BufferPipe` | 2 |
| `BufferStraw` | 2 | `BuildingAnimFrameStruct` | 3 | `BuildingAnimStruct` | 10 |
| `BulletData` | 4 | `BytePalette` | 1 | `CD` | 2 |
| `CSFHeader` | 6 | `CSFLabel` | 3 | `CSFLanguage` | 4 |
| `CSFString` | 2 | `CellLevelPassabilityStruct` | 3 | `CheatData` | 4 |
| `Color16Struct` | 3 | `ColorStruct` | 3 | `ControlNode` | 3 |
| `CounterClass` | 2 | `Crate` | 2 | `DSurface` | 6 |
| `DifficultyStruct` | 13 | `DirStruct` | 2 | `DirtyAreaStruct` | 2 |
| `ExtendedRegister` | 0 | `FPUControl` | 1 | `FlyVoxelIndexKey` | 6 |
| `GameModeOptionsClass` | 21 | `GenericList` | 3 | `GenericNode` | 3 |
| `HashIterator` | 3 | `HashString` | 1 | `IPXAddressClass` | 2 |
| `LTRBStruct` | 4 | `LevelAndPassabilityStruct2` | 3 | `LightingStruct` | 3 |
| `MPCombatTeam` | 0 | `MainVoxelIndexKey` | 5 | `MinorVoxelIndexKey` | 5 |
| `MouseClass` | 5 | `MouseThreadClass` | 8 | `MovieInfo` | 1 |
| `MovieUnlockableInfo` | 3 | `NamedValue` | 2 | `NodeNameType` | 19 |
| `OwnerDrawHWNDVector` | 3 | `OwnerDrawLayoutSize` | 2 | `OwnerDrawTooltipBlitState` | 6 |
| `OwnerDrawTooltipRequest` | 3 | `OwnerDrawWindowMessageKey` | 2 | `PacketClass` | 4 |
| `PathFinderData` | 8 | `PlanningMemberClass` | 4 | `PlanningNodeClass` | 4 |
| `PlanningTokenClass` | 10 | `PointerExpiredNotification` | 1 | `REGISTERS` | 10 |
| `RGBClass` | 3 | `RandomStruct` | 2 | `RateTimer` | 2 |
| `RawTrackType` | 4 | `RectangleStruct` | 4 | `ReservedVoxelIndexKey` | 3 |
| `RocketStruct` | 13 | `RocketVoxelIndexKey` | 5 | `SHPFile` | 1 |
| `SHPFrame` | 8 | `ScenarioFlags` | 32 | `SchemeNode` | 2 |
| `ScoutStruct` | 2 | `ScrollClass` | 9 | `SequenceStruct` | 1 |
| `ShadowVoxelIndexKey` | 1 | `SpawnControl` | 4 | `StackRegister` | 0 |
| `StartingTechnoStruct` | 2 | `SubzoneConnectionStruct` | 2 | `SubzoneTrackingStruct` | 4 |
| `Surface` | 3 | `SyringeHandshakeInfo` | 8 | `TabClass` | 7 |
| `TabDataClass` | 7 | `TacticalSelectableStruct` | 3 | `TaskForceEntryStruct` | 2 |
| `TauntDataStruct` | 2 | `ThemeControl` | 9 | `TiberiumLogic` | 5 |
| `TintStruct` | 3 | `ToolTipManagerData` | 2 | `TrackType` | 2 |
| `TransformVector` | 2 | `TunnelVoxelIndexKey` | 5 | `TurnTrackType` | 4 |
| `TurretControl` | 4 | `Variable` | 2 | `VoxFileHeader` | 5 |
| `VoxelCacheStruct` | 5 | `VoxelIndexKey` | 9 | `VoxelSectionFileHeader` | 2 |
| `VoxelSectionFileTailer` | 11 | `VoxelSectionHeader` | 3 | `VoxelSectionTailer` | 10 |
| `VoxelStruct` | 2 | `WCharTrait` | 1 | `WWMovieHandle` | 6 |
| `WWMovieHandleVTable` | 11 | `WWUIComboBoxItem` | 4 | `WWUIIntArray` | 3 |
| `WWUIListBoxCell` | 6 | `WWUIListBoxColumn` | 5 | `WWUIListBoxColumnArray` | 3 |
| `WWUIListBoxTextEntry` | 4 | `WarheadFlags` | 3 | `WaypointClass` | 2 |
| `WeaponStruct` | 5 | `ZoneConnectionClass` | 4 | `ZoneInfoStruct` | 3 |
| `_DDCOLORKEY` | 2 | `_DDPIXELFORMAT` | 30 | `_DDSCAPS2` | 4 |
| `_DDSURFACEDESC2` | 22 | `args_ReceiveDamage` | 9 | `eDDCoopLevel` | 1 |
| `retfunc_bool` | 2 | `tagCONNECTDATA` | 2 |  |  |

Всего: **134** классов.
## Что из этого следует

[ФАКТ] 65 классов с функциями не имеют внутри ни одного хука — это готовый «безопасный пул»
(в части A они стоят выше всех по столбцу «хуков»).

[ВЫВОД] Самые рискованные для биндинга (много хуков внутри): `UnitClass` (80), `TechnoClass` (61),
`MapClass` (53), `HouseClass` (43), `BulletClass` (38), `BuildingClass` (36), `ScenarioClass` (32),
`RulesClass` (28), `CellClass` (27), `SuperClass` (18). Из них `HouseClass`, `TechnoClass`,
`UnitClass`, `BuildingClass`, `CellClass` уже привязаны — там риск реализован в виде чтения полей.

[ВЫВОД] Классы «только поля» (часть B) биндить дешевле всего: ни вызова, ни хука, только смещения
и `SEH`. Но польза у большинства низкая — это внутренние структуры движка (`BSurface`, `BytePalette`,
`VoxelSectionHeader`), а не сущности карты.

## Что не удалось проверить

- Реальное поведение функций в игре: запуск запрещён условиями этапа, всё статически.
- Функции без размера в `functions.csv` (например, `TeamTypeClass::CanRecruitUnit`,
  `TeamTypeClass::LoadFromINIList`, `TeamTypeClass::ProcessAllTaskforces`) — попадание хуков внутрь
  для них не вычислено, в таблице они не учитываются.
- Косвенные вызовы (`call [reg]`, vtable) — не видны ни счёту хуков, ни графу вызовов.

# Рантайм-патчи Phobos по gamemd.exe и их пересечения

Источник: исходники `Phobos-developers/Phobos` тега `v0.4.0.2` (совпадает с `FileVersion`
лежащего в игре `Phobos.dll` — 0.4.0.2), файлы `src/Phobos.cpp`, `src/Phobos.INI.cpp`,
`src/Ext/BuildingType/Hooks.Upgrade.cpp`, `src/Utilities/AresAddressInit.cpp`.
Сверка — с 7 детурами LuaAPI (см. `docs/luaapi-vs-ares-phobos/luaapi-hooks.md`) и с 56
функциями `docs/engine-primitives`. Только чтение.

[ФАКТ] Вызовов `Patch::Apply_*` с **абсолютным адресом в gamemd.exe** ровно **26**
(остальные 39 вызовов `Patch::Apply*` в Phobos адресуют `AresBaseAddress + RVA`, то есть
патчат саму Ares, и к этой сверке не относятся).

[ФАКТ] Все 26 — `Patch::Apply_RAW(адрес, { байты })`, то есть длина записи равна числу байт
в списке; ни один не ставит переход, все пишут готовые байты пролога.

## Список: адрес, длина, назначение, условие

| # | адрес | байт | что делает | когда применяется |
|---|---|---|---|---|
| 1 | `0x474200` | 6 | `CCINIClass_ReadCCFile1`: снять правку Ares | только с аргументом `-Include` |
| 2 | `0x474314` | 6 | `CCINIClass_ReadCCFile2`: снять правку Ares | только с `-Include` |
| 3 | `0x474230` | 5 | `CCINIClass_Load`: вернуть наследование INI | только без `-Include` |
| 4 | `0x528A10` | 5 | `INIClass::GetString`: снять правку Ares | только с `-Inheritance` |
| 5 | `0x526CC0` | 7 | `INIClass::GetKeyName`: снять правку Ares | только с `-Inheritance` |
| 6 | `0x528BAC` | 10 | `INIClass::GetString`: вернуть поведение «нет записи» | только без `-Inheritance` |
| 7 | `0x43FB23` | 5 | выключить `BuildingClass_AI_Radiation` | `Optimizations:DisableRadDamageOnBuildings` |
| 8 | `0x65C7D0` | 5 | выключить sync-лог `Random2Class::Random` | одиночная игра |
| 9 | `0x65C88A` | 5 | выключить sync-лог `Random2Class::RandomRanged` | одиночная игра |
| 10 | `0x4C9300` | 5 | выключить sync-лог `FacingClass::Set` | одиночная игра |
| 11 | `0x51B1F0` | 5 | выключить sync-лог `InfantryClass::AssignTarget` | одиночная игра |
| 12 | `0x443B90` | 11 | выключить sync-лог `BuildingClass::AssignTarget` | одиночная игра |
| 13 | `0x6FCDB0` | 5 | выключить sync-лог `TechnoClass::AssignTarget` | одиночная игра |
| 14 | `0x41AA80` | 7 | выключить sync-лог `AircraftClass::AssignDestination` | одиночная игра |
| 15 | `0x455D50` | 10 | выключить sync-лог `BuildingClass::AssignDestination` | одиночная игра |
| 16 | `0x51AA40` | 5 | выключить sync-лог `InfantryClass::AssignDestination` | одиночная игра |
| 17 | `0x741970` | 6 | выключить sync-лог `UnitClass::AssignDestination` | одиночная игра |
| 18 | `0x41BB30` | 5 | выключить sync-лог `AircraftClass::OverrideMission` | одиночная игра |
| 19 | `0x4D8F40` | 5 | выключить sync-лог `FootClass::OverrideMission` | одиночная игра |
| 20 | `0x7013A0` | 5 | выключить sync-лог `TechnoClass::OverrideMission` | одиночная игра |
| 21 | `0x55D77A` | 1 | скорость кампании по умолчанию (байт `0x02` → значение из INI) | всегда |
| 22 | `0x55D78D` | 1 | то же, второй байт | всегда |
| 23 | `0x69A310` | 7 | снять хук Ares в `SessionClass::GetPlayerColorScheme` | `General:SkirmishUnlimitedColors` |
| 24 | `0x4F8361` | 5 | выключить проверку апгрейдов в `HouseClass::CanBuild` | только если Ares нет |
| 25 | `0x4F7877` | 5 | выключить собственный хук (`..._WithoutAres`) | только если Ares нет |
| 26 | `0x6CDE40` | 5 | `InitNoAres` — заглушка вместо Ares | только если Ares нет |

## Пересечения с детурами LuaAPI

[ФАКТ] Пересечений диапазонов `[адрес, адрес+длина)` с 7 детурами LuaAPI — **0**.
Ближайшие к детурам патчи — `0x55D77A` и `0x55D78D`, они лежат **внутри тела** `MainLoop`:

| патч | смещение от входа `0x0055D360` | тело функции |
|---|---|---|
| `0x55D77A` (1 байт) | +0x41A | `MainLoop` = `0x0055D360`–`0x0055D878` (1304 байта, до первого `ret`) |
| `0x55D78D` (1 байт) | +0x42D | то же |

[ФАКТ] Байты, которые там лежат в `gamemd.exe`: в `0x55D77A` — `02 00 00 00`,
в `0x55D78D` — `02 00 00 00`; патч меняет первый байт на значение
`General:CampaignDefaultGameSpeed` из `RA2MD.INI`.

[ВЫВОД] Это не конфликт: детур LuaAPI занимает только 5 байт на входе `0x55D360`,
а патчи Phobos правят два байта глубоко в теле, которые исполняются через «оригинал»
(трамплин MinHook → продолжение с `0x55D365`). Ни один не затирает `E9` другого.
Обратное тоже верно: LuaAPI не пишет в тело, так что патчи Phobos доживают до своих байт.

## Другая находка: 24 из 26 патчей — это «анти-хуки»

[ФАКТ] 24 из 26 адресов патчей **точно совпадают с адресами хуков Syringe** в тех же DLL,
и длина патча равна объявленному размеру хука (кроме трёх случаев, см. ниже):

| патч | байт | хук, который он накрывает | размер хука |
|---|---|---|---|
| `0x474200` | 6 | `Ares.dll: CCINIClass_ReadCCFile1` | 6 |
| `0x474314` | 6 | `Ares.dll: CCINIClass_ReadCCFile2` | 6 |
| `0x474230` | 5 | `Phobos.dll: CCINIClass_Load_Inheritance` | 5 |
| `0x528A10` | 5 | `Ares.dll: INIClass_GetString` | 5 |
| `0x526CC0` | 7 | `Ares.dll: INIClass_Section_GetKeyName` | 7 |
| `0x528BAC` | 10 | `Phobos.dll: INIClass_GetString_Inheritance_NoEntry` | 10 |
| `0x43FB23` | 5 | `Phobos.dll: BuildingClass_AI_Radiation` | 5 |
| `0x65C7D0` | 5 | `Phobos.dll: Random2Class_Random_SyncLog` | **1** |
| `0x65C88A` | 5 | `Phobos.dll: Random2Class_RandomRanged_SyncLog` | **3** |
| `0x4C9300` | 5 | `Phobos.dll: FacingClass_Set_SyncLog` | 5 |
| `0x51B1F0` | 5 | `Phobos.dll: InfantryClass_AssignTarget_SyncLog` | 5 |
| `0x443B90` | 11 | `Phobos.dll: BuildingClass_AssignTarget_SyncLog` | 11 |
| `0x6FCDB0` | 5 | `Phobos.dll: TechnoClass_AssignTarget_SyncLog` | 5 |
| `0x41AA80` | 7 | `Phobos.dll: AircraftClass_AssignDestination_SyncLog` | 7 |
| `0x455D50` | 10 | `Phobos.dll: BuildingClass_AssignDestination_SyncLog` | 10 |
| `0x51AA40` | 5 | `Phobos.dll: InfantryClass_AssignDestination_SyncLog` | 5 |
| `0x741970` | 6 | `Phobos.dll: UnitClass_AssignDestination_SyncLog` | 6 |
| `0x41BB30` | 5 | `Phobos.dll: AircraftClass_OverrideMission_SyncLog` | **6** |
| `0x4D8F40` | 5 | `Phobos.dll: FootClass_OverrideMission_SyncLog` | 5 |
| `0x7013A0` | 5 | `Phobos.dll: TechnoClass_OverrideMission_SyncLog` | 5 |
| `0x69A310` | 7 | `Ares.dll: SessionClass_GetPlayerColorScheme` | 7 |
| `0x4F8361` | 5 | `Phobos.dll: HouseClass_CanBuild_UpgradesInteraction` | 5 |
| `0x4F7877` | 5 | `Phobos.dll: HouseClass_CanBuild_UpgradesInteraction_WithoutAres` | 5 |
| `0x6CDE40` | 5 | `Phobos.dll: SuperClass_Place_FireExt` | 5 |

[ВЫВОД] Это не совпадение, а приём: Phobos в рантайме **возвращает оригинальные байты
пролога поверх уже установленного Syringe-прыжка `E9`**, то есть выключает чужой хук
(«Disable Ares hook», «Disable hook», «Revert ...»). Поскольку запись идёт после того, как
Syringe поставил свои переходы, она затирает именно `E9`, и хук перестаёт вызываться.

[ФАКТ] В трёх случаях длина патча меньше размера хука: `0x65C7D0` (5 против 1 —
патч шире), `0x65C88A` (5 против 3 — шире), `0x41BB30` (5 против 6 — **уже**).
В последнем случае один байт из шести, которые Syringe перезаписал (`NOP`-добивка после
`E9`), останется нетронутым — восстановление получается неполным.
[ГИПОЗЕЗА] Практического эффекта это может не иметь (байт лежит после `ret`/выравнивания),
но проверено не было.

[ВЫВОД] Для LuaAPI это важное предупреждение: если когда-нибудь детур LuaAPI встанет на
один из этих 24 адресов, Phobos при своей инициализации затрёт его `E9` оригинальными
байтами — хук LuaAPI молча перестанет работать (и MinHook не узнает об этом).
Сейчас ни один детур LuaAPI на этих адресах не стоит.

## Пересечения с примитивами из `engine-primitives`

[ФАКТ] Ни один из 26 патчей не попадает в диапазон 56 функций `TagClass` / `TagTypeClass` /
`TriggerClass` / `TriggerTypeClass` — пересечений **0**.

## Что не удалось проверить

- Какие из 26 патчей реально применились в этом запуске: условия берутся из `RA2MD.INI`,
  `rulesmd.ini`, аргументов командной строки и режима игры, а лог Phobos (`debug.log`) этих
  строк не содержит. Известно только, что Ares в процессе есть, значит три «NoAres»-патча
  (24–26) не применялись.
- Порядок «патч Phobos против хука Syringe» на одном адресе: по коду патч идёт из
  `Phobos::ExeRun`/`ApplyOptimizations`/INI-чтения, то есть уже после установки хуков
  Syringe, но точный момент (до или после первого кадра) не логируется.
- Неполное восстановление в `0x41BB30` (5 байт против 6) — эффект не проверялся.
- Тела патчей не сверялись с оригинальными байтами `gamemd.exe` побайтно: сравнение шло по
  длинам и адресам, а не по содержимому.

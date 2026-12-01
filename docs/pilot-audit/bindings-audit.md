# bindings-audit.md — что привязано в TagClass и TriggerClass

Источники: `third_party/YRpp/TagClass.h`, `third_party/YRpp/TriggerClass.h`,
`src/bindings_tag_trigger.cpp`, `docs/engine-primitives/callable-primitives.md`.

[ФАКТ] Регистрация: `src/lua_engine.cpp:7` — `#include <LuaAPI/bindings_tag_trigger.hpp>`;
`:589` — `RegisterTagTriggerBindings(L)`; `:1392` — `LuaAPI::ClearTagTriggerCache(g_L)` в
`ResetSession`. CMake собирает `src/*.cpp` через `file(GLOB)` (`CMakeLists.txt:37`).

[ФАКТ] Привязано 11 вызовов движка (7 у `TagClass`, 4 у `TriggerClass`) плюс чтение полей.
Методов в Lua: `Tag` 13, `Trigger` 11.

## TagClass — 18 функций каталога

| функция | адрес | привязана | в 4 исключённых |
|---|---|---|---|
| `GetInstance` | `0x006E52A0` | нет | нет |
| `DeleteAll` | `0x006E5570` | нет | нет |
| `NotifyGlobalChanged` | `0x006E57F0` | нет | нет |
| `NotifyLocalChanged` | `0x006E5820` | нет | нет |
| `HasCrossesVerticalLineEvent` | `0x006E5300` | **да** — `tag:HasCrossesVerticalLineEvent` | нет |
| `HasCrossesHorizontalLineEvent` | `0x006E5320` | **да** — `tag:HasCrossesHorizontalLineEvent` | нет |
| `HasZoneEntryByEvent` | `0x006E5340` | **да** — `tag:HasZoneEntryByEvent` | нет |
| `HasAllowWinAction` | `0x006E5360` | **да** — `tag:HasAllowWinAction` | нет |
| `ContainsTrigger` | `0x006E5380` | **да** — `tag:ContainsTrigger` | нет |
| `IsOnlyInstanceOfType` | `0x006E5850` | **да** — `tag:IsOnlyInstanceOfType` | нет |
| `ShouldReplace` | `0x006E57C0` | **да** — `tag:ShouldReplace` | нет |
| `GlobalChanged` | `0x006E55A0` | нет | нет |
| `LocalChanged` | `0x006E55B0` | нет | нет |
| `RaiseEvent` | `0x006E53A0` | нет | нет |
| `Destroy` | `0x006E5230` | нет | нет |
| `AddTrigger` | `0x006E55C0` | нет | нет |
| `RemoveTrigger` | `0x006E55D0` | нет | нет |
| `TagClass(TagTypeClass*)` | `0x006E4DE0` | нет | нет |

Чтение полей вместо вызова: `Type`→`GetTypeID`, `InstanceCount`→`GetInstanceCount`,
`Destroyed`→`IsDestroyed`, `IsExecuting`→`IsExecuting`, `DefaultCoords`→`GetDefaultCoords`,
`FirstTrigger`→`GetFirstTrigger`, `Array`→`Tag.GetCount`/`Tag.GetByIndex`.
Виртуальные (`Load`, `Save`, `PointerExpired`, `ComputeCRC`, `Size`, `WhatAmI`) не привязаны.

## TriggerClass — 13 функций каталога

| функция | адрес | привязана | в 4 исключённых |
|---|---|---|---|
| `GetInstance` | `0x00726630` | нет | нет |
| `HasCrossesHorizontalLineEvent` | `0x00726250` | **да** — `trigger:HasCrossesHorizontalLineEvent` | нет |
| `HasCrossesVerticalLineEvent` | `0x00726290` | **да** — `trigger:HasCrossesVerticalLineEvent` | нет |
| `HasZoneEntryByEvent` | `0x007262D0` | **да** — `trigger:HasZoneEntryByEvent` | нет |
| `HasAllowWinAction` | `0x00726310` | **да** — `trigger:HasAllowWinAction` | нет |
| `HasGlobalSetOrClearedEvent` | `0x00726350` | нет | **нет** (не путать с `TriggerTypeClass`) |
| `ResetTimers` | `0x00726400` | нет | нет |
| `RegisterEvent` | `0x007264C0` | нет | **да** (хук Phobos `0x726577`) |
| `FireActions` | `0x007265C0` | нет | нет |
| `NotifyGlobalChanged` | `0x007263A0` | нет | нет |
| `NotifyLocalChanged` | `0x007263D0` | нет | нет |
| `Destroy` | `0x00726720` | нет | нет |
| `TriggerClass(TriggerTypeClass*)` | `0x00725FA0` | нет | нет |

Чтение полей: `Type`→`GetTypeID`, `House`→`GetHouse` (просто поле, без `ResetTimers`),
`Destroyed`→`IsDestroyed`, `Enabled`→`IsEnabled`, `OccuredEvents`→`GetOccuredEvents` и
`IsEventOccured`, `Timer`→`GetTimerRemaining`, `Array`→`Trigger.GetCount`/`Trigger.GetByIndex`.
`NextTrigger` не выведен ни одним методом. Инлайновые мутаторы (`MarkEventAsOccured`,
`MarkEventAsNotOccured`, `SetHouse`, `Enable`, `Disable`) намеренно не привязаны.

## Четыре исключённые функции (хуки Phobos внутри)

| функция | адрес | хук Phobos | привязана |
|---|---|---|---|
| `TriggerClass::RegisterEvent` | `0x007264C0` | `0x726577` | нет ✔ |
| `TriggerTypeClass::GetFlags` | `0x007271E0` | `0x7271F9` | нет ✔ |
| `TriggerTypeClass::HasGlobalSetOrClearedEvent` | `0x00727010` | `0x727024` | нет ✔ |
| `TriggerTypeClass::HasLocalSetOrClearedEvent` | `0x00727050` | `0x727064` | нет ✔ |

[ВЫВОД] Требование «не включать эти четыре» выполнено: ни одна из них не вызывается из Lua.
Три из четырёх — методы `TriggerTypeClass`, который в этом пилоте вообще не биндился, так что
исключение касается ровно одной функции из `TriggerClass` — `RegisterEvent`.

[ФАКТ] Итог по двум классам: 31 функция, привязано 11, не привязано 20 (из них 1 — исключённая,
`RegisterEvent`; ещё 19 — state-changing/конструкторы/виртуальные).

[ВЫВОД] Ни одна привязанная функция не содержит тела с чужим хуком: все 11 — «свободные» по
`callable-primitives.md`, то есть вызов из Lua не конфликтует с Ares/Phobos.

[ВЫВОД] Заметный пробел на следующий этап: `TriggerClass::HasGlobalSetOrClearedEvent`
(`0x00726350`) не хукается никем и не меняет состояние, но не привязана — при этом её легко
спутать с исключённой одноимённой функцией `TriggerTypeClass` (`0x00727010`).

## Что не удалось проверить

- Поведение отдельных методов в длинном матче (кроме дампа на загрузке) — матч падает по причине
  Ares, не связанной с биндингами (см. `crash-analysis.md` и `baseline-run.md`).
- Семантику `TriggerTypeClass::GetFlags` и остального `TriggerTypeClass` — в пилоте не биндились.
- Что `CDTimerClass::GetTimeLeft()` не заходит в код игры (в заголовке это инлайн, но не
  проверялось по дизассемблеру в этом аудите).

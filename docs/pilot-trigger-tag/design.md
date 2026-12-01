# design.md — как сделаны пилотные биндинги Tag/Trigger

## 1. Существующий стиль (что скопировано)

[ФАКТ] Образец — `src/bindings_house.cpp` + `include/LuaAPI/bindings_house.hpp`:

- глобальная таблица-неймспейс (`House.*`) создаётся в `RegisterHouseBindings` через
  `lua_newtable` + `lua_pushcfunction`/`lua_setfield` + `lua_setglobal`;
- метатаблица юзердаты `LuaAPI.<Class>` с `__index` (методы), сами данные — сырой
  указатель движка (`T**` в userdata);
- кэш `std::unordered_map<T*, int>` (`luaL_ref` в `LUA_REGISTRYINDEX`), чтобы один и
  тот же объект движка давал один и тот же userdata (важно для `==` и для ключей таблиц);
- проверка типа аргумента `luaL_checkudata` + `luaL_testudata` для необязательных
  аргументов-объектов;
- `nullptr`-проверки до любого дерефа; при нуле — `nil`, а не исключение;
- все обращения к памяти движка обёрнуты в `SEH __try/__except` (битый/устаревший
  указатель не валит игру, а возвращает ошибку/`nil`);
- кэш чистится в `LuaAPI::ResetSession` **до** `lua_close`, чтобы ссылки умерли вместе с VM;
- регистрация вызывается из `CreateEngine` рядом с `RegisterHouseBindings(L)`.

[ФАКТ] Стиль Techno (`src/bindings_techno.cpp`) добавлен как второй образец: `PushTechno`
и `luaL_testudata` для «мягких» проверок; из него взята идея парных `Check*Optional`.

## 2. Что сделано в пилоте

Новые файлы (регистрация — одна строка в `lua_engine.cpp`, CMake подхватывает
`src/*.cpp` через `file(GLOB)`; после добавления файла нужен перезапуск configure):

- `include/LuaAPI/bindings_tag_trigger.hpp` — `RegisterTagTriggerBindings`,
  `PushTag`, `PushTrigger`, `ClearTagTriggerCache`.
- `src/bindings_tag_trigger.cpp` — реализация.
- `src/lua_engine.cpp` — `RegisterTagTriggerBindings(L)` после
  `RegisterProductionBindings(L)` и `ClearTagTriggerCache(g_L)` рядом с
  `ClearHouseCache(g_L)`.

### 2.1 Пространства имён

| Таблица | Функция | Что делает |
|---|---|---|
| `Tag` | `GetCount()` | `TagClass::Array.Count` |
| `Tag` | `GetByIndex(i)` | `TagClass::Array.GetItem(i)` → userdata или `nil` |
| `Trigger` | `GetCount()` | `TriggerClass::Array.Count` |
| `Trigger` | `GetByIndex(i)` | `TriggerClass::Array.GetItem(i)` → userdata или `nil` |

Индекс вне диапазона → `nil` + `LUA_LOG_WARN` (без исключения).

### 2.2 Методы `LuaAPI.Tag` (только чтение)

| Метод | Источник |
|---|---|
| `GetTypeID()` | `Type->get_ID()` (строка из `AbstractTypeClass::ID`) |
| `GetInstanceCount()` | поле `InstanceCount` |
| `IsDestroyed()` | поле `Destroyed` |
| `IsExecuting()` | поле `IsExecuting` |
| `GetFirstTrigger()` | поле `FirstTrigger` → userdata `Trigger` |
| `GetDefaultCoords()` | поле `DefaultCoords` → `x, y` |
| `HasCrossesVerticalLineEvent()` | `TagClass::HasCrossesVerticalLineEvent` (0x6E5300) |
| `HasCrossesHorizontalLineEvent()` | `TagClass::HasCrossesHorizontalLineEvent` (0x6E5320) |
| `HasZoneEntryByEvent()` | `TagClass::HasZoneEntryByEvent` (0x6E5340) |
| `HasAllowWinAction()` | `TagClass::HasAllowWinAction` (0x6E5360) |
| `ContainsTrigger(trigger)` | `TagClass::ContainsTrigger` (0x6E5380) |
| `IsOnlyInstanceOfType()` | `TagClass::IsOnlyInstanceOfType` (0x6E5850) |
| `ShouldReplace()` | `TagClass::ShouldReplace` (0x6E57C0) |

### 2.3 Методы `LuaAPI.Trigger` (только чтение)

| Метод | Источник |
|---|---|
| `GetTypeID()` | `Type->get_ID()` |
| `GetHouse()` | поле `House` → userdata `House` (или `nil`) |
| `IsDestroyed()` | поле `Destroyed` |
| `IsEnabled()` | поле `Enabled` |
| `GetOccuredEvents()` | поле `OccuredEvents` (битовая маска, 32 бита) |
| `IsEventOccured(i)` | `TriggerClass::HasEventOccured` (читает бит маски) |
| `GetTimerRemaining()` | `Timer.GetTimeLeft()` (`CDTimerClass` = `TimerStruct<FrameTimer>`) |
| `HasCrossesVerticalLineEvent()` | `TriggerClass::HasCrossesVerticalLineEvent` |
| `HasCrossesHorizontalLineEvent()` | `TriggerClass::HasCrossesHorizontalLineEvent` |
| `HasZoneEntryByEvent()` | `TriggerClass::HasZoneEntryByEvent` |
| `HasAllowWinAction()` | `TriggerClass::HasAllowWinAction` |

[ВЫВОД] Все перечисленные функции — чистые предикаты/геттеры: они только читают
`TagClass`/`TriggerClass` и связанные типы, не меняют ни теги, ни триггеры, ни
глобальные/локальные флаги.

## 3. Что НЕ биндилось и почему

### 3.1 Исключено по требованию (внутри — хуки Phobos)

- `TriggerClass::RegisterEvent` (0x7264C0, хук Phobos на 0x726577);
- `TriggerTypeClass::GetFlags` (0x7271E0, хук 0x7271F9);
- `TriggerTypeClass::HasGlobalSetOrClearedEvent` (0x727010, хук 0x727024);
- `TriggerTypeClass::HasLocalSetOrClearedEvent` (0x727050, хук 0x727064).

[ВЫВОД] Их результат содержит логику Phobos, поэтому в «чистый» API они не годятся:
Lua получил бы поведение конкретной сборки, а не движка.

### 3.2 Меняют состояние игры — не биндим на этом этапе

TagClass: `GetInstance` (создаёт тег), `DeleteAll`, `NotifyGlobalChanged`,
`NotifyLocalChanged`, `GlobalChanged`, `LocalChanged`, `RaiseEvent`, `Destroy`,
`AddTrigger`, `RemoveTrigger`, конструктор `TagClass(TagTypeClass*)`.
TriggerClass: `RaiseEvent`, `NotifyGlobalChanged`, `NotifyLocalChanged`,
`GlobalChanged`, `LocalChanged`, `AddEvent`, `RemoveEvent`, `AddAction`,
`RemoveAction`, `FireActions`, `ResetTimers`, `Enable`/`Disable` (или эквивалент
флага `Enabled` на запись), `MarkEventAsOccured`/`UnmarkEventAsOccured`, `Destroy`,
`DeleteAll`, `GetInstance`, конструкторы, `LoadFromINIList`/`SaveToINIList`
(у типов — `LoadFromINI`/`SaveToINI`).

[ВЫВОД] Всё это — следующий этап (после согласования контракта «кто владеет
состоянием»); в пилоте запрещены, чтобы не получить скрытых сайд-эффектов.

## 4. Жизненный цикл и защита

- [ФАКТ] Объекты `TagClass`/`TriggerClass` живут в пределах матча; кэш userdata
  сбрасывается в `ResetSession` перед `lua_close`, как у House/Techno.
- [ФАКТ] `nullptr` в поле или аргументе → `nil`/`false` (никаких исключений);
  неверный тип аргумента → `luaL_error` от `luaL_checkudata`.
- [ФАКТ] Каждый дереф движка — внутри `SEH __try/__except`; в `__except` —
  `luaL_error`/`nil`. Это защищает от указателей на уже освобождённые объекты.
- [ГИПОТЕЗА] Для длинных матчей стоит добавить проверку «объект всё ещё в
  `TagClass::Array` / `TriggerClass::Array`» (сейчас, как и у House, полагаемся на
  время жизни матча и SEH).

## 5. Как это вызывается из Lua

[ФАКТ] `InitPaths`/`RunInitScript` ищут `<каталог LuaAPI.dll>\scripts\init.lua`;
`scripts/init.lua` читает `mods/active_mods.txt`, грузит `mods/<id>/main.lua`,
вызывает `mod:Update(frame)` каждый кадр и `OnScenarioStart`.

[ФАКТ] Пилотный мод `mods/pilot_trigger_tag/main.lua` делает дамп в момент
загрузки (карта уже загружена: `Tag.GetCount()=2`) — см. `test-run.md`.

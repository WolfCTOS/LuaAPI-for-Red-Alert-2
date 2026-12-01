# Примитивы, которые можно звать и читать без хука

Источники: `docs/ra2-classes-all.json` (адреса, размеры, соглашения вызова),
`third_party/YRpp/{TagClass,TagTypeClass,TriggerClass,TriggerTypeClass}.h` (готовые обёртки),
`Ares.dll` / `Phobos.dll` `.syhks00` (статус хуков), `gamemd.exe` (дизассемблер для проверки
природы функций). Задача — только чтение: ничего не менялось.

[ФАКТ] В четырёх классах **56 функций**: `TagClass` 18, `TagTypeClass` 12, `TriggerClass` 13,
`TriggerTypeClass` 13. LuaAPI не использует ни одну: в `src\` нет ни `TagClass`, ни
`TriggerClass`, ни `TagType`, ни `TriggerType`.

[ФАКТ] **Все 56 уже объявлены в YRpp** (через `JMP_THIS` / `JMP_STD`), то есть вызов из LuaAPI —
это `obj->Method(...)` без ручных указателей на функции и без `reinterpret_cast`.
Соглашение и адрес при этом совпадают с JSON (YRpp-обёртки указывают те же адреса).

[ФАКТ] Статус по хукам: **52 функции не хукаются** ни Ares, ни Phobos; у **4** есть хук Phobos
внутри тела (см. `needs-hook.md`), но **ни одна** не перехвачена на входе, и ни один диапазон
хука не накрывает точку входа (хуков, начинающихся раньше и заходящих на вход, нет).
Ни один из 7 детуров LuaAPI не попадает в диапазоны этих функций.

[ВЫВОД] Вызов любой из 56 функций конфликтов с Ares/Phobos не создаёт: чужой хук внутри тела
сработает как обычно, а на входе ничего не перехвачено. Для 4 «частичных» функций вызов
вернёт результат **с учётом** правки Phobos — это надо учитывать, но это не конфликт.

## Соглашения вызова (32-битный MSVC)

- `__thiscall` — `this` в `ECX`, аргументы на стеке, чистит вызываемый (`ret N`).
  Прямой вызов через YRpp-обёртку ничего дополнительно делать не нужно.
- `__fastcall` — статические фабрики (`GetInstance`) и INI-функции: первый аргумент в `ECX`,
  второй в `EDX`.
- `__stdcall` — только `TagClass::DeleteAll` (без `this`).

## TagClass — 18 функций

| функция | адрес | конв. | размер | статус | что делает / когда звать |
|---|---|---|---|---|---|
| `TagClass::GetInstance` | `0x006E52A0` | `__fastcall` | 67 | свободна | найти или создать тег по типу; внутри вызывает конструктор и пишет в `Array` |
| `TagClass::ContainsTrigger` | `0x006E5380` | `__thiscall` | 32 | свободна | есть ли триггер в списке тега (только читает `FirstTrigger`) |
| `TagClass::RemoveTrigger` | `0x006E55D0` | `__thiscall` | 59 | свободна | убрать триггер из списка |
| `TagClass::AddTrigger` | `0x006E55C0` | `__thiscall` | 16 | свободна | вставить триггер в голову списка (5 инструкций, без вызовов) |
| `TagClass::ShouldReplace` | `0x006E57C0` | `__thiscall` | 33 | свободна | переносится ли тег при смене владельца (читает тип и флаг) |
| `TagClass::HasCrossesVerticalLineEvent` | `0x006E5300` | `__thiscall` | 25 | свободна | предикат: у типа тега есть событие «пересечение вертикали» |
| `TagClass::HasCrossesHorizontalLineEvent` | `0x006E5320` | `__thiscall` | 25 | свободна | то же для горизонтали |
| `TagClass::HasZoneEntryByEvent` | `0x006E5340` | `__thiscall` | 25 | свободна | то же для «вход в зону» |
| `TagClass::HasAllowWinAction` | `0x006E5360` | `__thiscall` | 25 | свободна | есть ли действие «разрешить победу» |
| `TagClass::IsOnlyInstanceOfType` | `0x006E5850` | `__thiscall` | 57 | свободна | единственный ли это тег своего типа (обходит `Array`) |
| `TagClass::GlobalChanged` | `0x006E55A0` | `__thiscall` | 16 | свободна | проброс «глобал изменился» в первый триггер |
| `TagClass::LocalChanged` | `0x006E55B0` | `__thiscall` | 16 | свободна | то же для локала |
| `TagClass::NotifyGlobalChanged` | `0x006E57F0` | `__fastcall` | 45 | свободна | обойти все теги и уведомить (16 байт на тег) |
| `TagClass::NotifyLocalChanged` | `0x006E5820` | `__fastcall` | 45 | свободна | то же для локала |
| `TagClass::RaiseEvent` | `0x006E53A0` | `__thiscall` | 441 | свободна | поднять событие на теге (внутри зовёт `TriggerClass::RegisterEvent`, `FireActions`, `Destroy`) |
| `TagClass::DeleteAll` | `0x006E5570` | `__stdcall` | 37 | свободна | удалить все теги из `Array` (через виртуальный `delete`) |
| `TagClass::Destroy` | `0x006E5230` | `__thiscall` | 92 | свободна | пометить `Destroyed` и удалить объект |
| `TagClass::TagClass` | `0x006E4DE0` | `__thiscall` | 380 | свободна | конструктор (зовёт базовый `0x410170`, регистрирует поля) |

## TagTypeClass — 12 функций

| функция | адрес | конв. | размер | статус | что делает / когда звать |
|---|---|---|---|---|---|
| `TagTypeClass::FindByNameOrID` | `0x006E5E70` | `__fastcall` | 84 | свободна | найти тип тега по имени/ID (по `Array`) |
| `TagTypeClass::ContainsTrigger` | `0x006E62E0` | `__thiscall` | 38 | свободна | есть ли триггертип в списке |
| `TagTypeClass::AddTrigger` | `0x006E5DD0` | `__thiscall` | 36 | свободна | добавить триггертип в список |
| `TagTypeClass::RemoveTrigger` | `0x006E5E00` | `__thiscall` | 73 | свободна | убрать триггертип из списка |
| `TagTypeClass::GetFlags` | `0x006E61F0` | `__thiscall` | 38 | свободна | флаги типа; делегирует в `TriggerTypeClass::GetFlags` (см. `needs-hook.md`) |
| `TagTypeClass::HasAllowWinAction` | `0x006E6220` | `__thiscall` | 40 | свободна | предикат действия, делегирует в `0x726FE0` |
| `TagTypeClass::HasCrossesHorizontalLineEvent` | `0x006E6250` | `__thiscall` | 40 | свободна | делегирует в `0x726F80` |
| `TagTypeClass::HasCrossesVerticalLineEvent` | `0x006E6280` | `__thiscall` | 40 | свободна | делегирует в `0x726F50` |
| `TagTypeClass::HasZoneEntryByEvent` | `0x006E62B0` | `__thiscall` | 40 | свободна | делегирует в `0x726FB0` |
| `TagTypeClass::LoadFromINIList` | `0x006E5ED0` | `__fastcall` | 259 | свободна | читать все `[Tags]`-секции из INI |
| `TagTypeClass::SaveToINIList` | `0x006E5FE0` | `__fastcall` | 145 | свободна | писать их обратно |
| `TagTypeClass::TagTypeClass` | `0x005447C0` | `__thiscall` | 573 | свободна | конструктор типа тега |

## TriggerClass — 13 функций

| функция | адрес | конв. | размер | статус | что делает / когда звать |
|---|---|---|---|---|---|
| `TriggerClass::GetInstance` | `0x00726630` | `__fastcall` | 83 | свободна | найти или создать триггер по типу (зовёт конструктор `0x725FA0`) |
| `TriggerClass::HasCrossesHorizontalLineEvent` | `0x00726250` | `__thiscall` | 52 | свободна | обход списка событий типа |
| `TriggerClass::HasCrossesVerticalLineEvent` | `0x00726290` | `__thiscall` | 52 | свободна | то же |
| `TriggerClass::HasZoneEntryByEvent` | `0x007262D0` | `__thiscall` | 55 | свободна | то же |
| `TriggerClass::HasAllowWinAction` | `0x00726310` | `__thiscall` | 55 | свободна | то же |
| `TriggerClass::HasGlobalSetOrClearedEvent` | `0x00726350` | `__thiscall` | 78 | свободна | то же для глобалов |
| `TriggerClass::ResetTimers` | `0x00726400` | `__thiscall` | 190 | свободна | сбросить таймеры `Elapsed Time` / `Random Delay` |
| `TriggerClass::RegisterEvent` | `0x007264C0` | `__thiscall` | 251 | **частично** (Phobos `0x726577`) | принять событие, вернуть «все события случились»; двигает `OccuredEvents` |
| `TriggerClass::FireActions` | `0x007265C0` | `__thiscall` | 102 | свободна | выполнить действия триггера |
| `TriggerClass::NotifyGlobalChanged` | `0x007263A0` | `__thiscall` | 44 | свободна | реакция на глобал: проверка + `ResetTimers` |
| `TriggerClass::NotifyLocalChanged` | `0x007263D0` | `__thiscall` | 44 | свободна | то же для локала |
| `TriggerClass::Destroy` | `0x00726720` | `__thiscall` | 92 | свободна | пометить `Destroyed`, удалить |
| `TriggerClass::TriggerClass` | `0x00725FA0` | `__thiscall` | 403 | свободна | конструктор триггера |

## TriggerTypeClass — 13 функций

| функция | адрес | конв. | размер | статус | что делает / когда звать |
|---|---|---|---|---|---|
| `TriggerTypeClass::FindByNameOrID` | `0x00727120` | `__fastcall` | 97 | свободна | найти тип триггера по имени |
| `TriggerTypeClass::RemoveAction` | `0x007279E0` | `__thiscall` | 88 | свободна | убрать действие из списка |
| `TriggerTypeClass::RemoveEvent` | `0x00727A40` | `__thiscall` | 88 | свободна | убрать событие из списка |
| `TriggerTypeClass::HasCrossesVerticalLineEvent` | `0x00726F50` | `__thiscall` | 33 | свободна | тест списка событий на id `0x1A` |
| `TriggerTypeClass::HasCrossesHorizontalLineEvent` | `0x00726F80` | `__thiscall` | 33 | свободна | тест на id `0x19` |
| `TriggerTypeClass::HasZoneEntryByEvent` | `0x00726FB0` | `__thiscall` | 33 | свободна | тест на id `0x18` |
| `TriggerTypeClass::HasAllowWinAction` | `0x00726FE0` | `__thiscall` | 33 | свободна | тест списка действий на id `0x0F` |
| `TriggerTypeClass::HasGlobalSetOrClearedEvent` | `0x00727010` | `__thiscall` | 52 | **частично** (Phobos `0x727024`) | тест на `GlobalSet`/`GlobalCleared` |
| `TriggerTypeClass::HasLocalSetOrClearedEvent` | `0x00727050` | `__thiscall` | 52 | **частично** (Phobos `0x727064`) | тест на `LocalSet`/`LocalCleared` |
| `TriggerTypeClass::GetFlags` | `0x007271E0` | `__thiscall` | 88 | **частично** (Phobos `0x7271F9`) | сводные флаги типа по списку событий |
| `TriggerTypeClass::LoadFromINIList` | `0x007275D0` | `__fastcall` | 197 | свободна | читать `[Triggers]` из INI |
| `TriggerTypeClass::SaveToINIList` | `0x00727880` | `__fastcall` | 339 | свободна | писать обратно |
| `TriggerTypeClass::TriggerTypeClass` | `0x00726C80` | `__thiscall` | 374 | свободна | конструктор типа триггера |

[ФАКТ] Внутри предикатов `TriggerTypeClass::Has*Event` видны конкретные id событий:
`0x18` (`ZoneEntryBy`), `0x19` (`CrossesHorizontalLine`), `0x1A` (`CrossesVerticalLine`) —
совпадает с `enum class TriggerEvent` в `third_party/YRpp/GeneralDefinitions.h:283`.
`HasAllowWinAction` ищет в списке действий id `0x0F`.

[ВЫВОД] Цепочка предикатов трёхуровневая: `TagClass::HasX` → `TagTypeClass::HasX` →
`TriggerTypeClass::HasX` (подтверждено адресами вызовов `0x6E5300` → `0x6E6280` → `0x726F50`).
Поэтому для чтения достаточно вызвать любую из трёх, а для правки — см. `needs-hook.md`.

## Поля и массивы: читать без вызова вообще

[ФАКТ] Поля (смещения из JSON, все проверены сверкой с YRpp):

| класс | размер | поля |
|---|---|---|
| `TagClass` | 56 (`0x38`) | `Type` +0x24, `FirstTrigger` +0x28, `InstanceCount` +0x2C, `DefaultCoords` +0x30, `Destroyed` +0x34, `IsExecuting` +0x35 |
| `TagTypeClass` | 164 (`0xA4`) | `ArrayIndex` +0x98, `Persistence` +0x9C, `FirstTrigger` +0xA0 |
| `TriggerClass` | 72 (`0x48`) | `Type` +0x24, `NextTrigger` +0x28, `House` +0x2C, `Destroyed` +0x30, `Timer` +0x34 (12 байт), `OccuredEvents` +0x40 (битовая маска), `Enabled` +0x44 |
| `TriggerTypeClass` | 180 (`0xB4`) | `ArrayIndex` +0x98, `Difficulty[3]` +0x9C, `Enabled` +0x9F, `MustTransfer` +0xA0, `House` +0xA4, `NextTrigger` +0xA8, `FirstEvent` +0xAC, `FirstAction` +0xB0 |

[ФАКТ] Массивы-синглтоны (адреса из JSON и YRpp совпадают):

| массив | адрес | тип |
|---|---|---|
| `TagClass::Array` | `0x00B0E720` | `DynamicVectorClass<TagClass*>` (указатель `+0x4`, счётчик `+0x10` — из кода `GetInstance`) |
| `TagTypeClass::Array` | `0x00B0E780` | `DynamicVectorClass<TagTypeClass*>` (счётчик `0xB0E790`) |
| `TriggerClass::Array` | `0x00A8EAE8` | `DynamicVectorClass<TriggerClass*>` (указатель `0xA8EAEC`, счётчик `0xA8EAF8`) |
| `TriggerTypeClass::Array` | `0x008B4178` | `DynamicVectorClass<TriggerTypeClass*>` |

[ФАКТ] Часть «примитивов» вообще не требует вызова — в YRpp это inline-доступ к полям:
`TriggerClass::Enabled/Disable()`, `MarkEventAsOccured(idx)`, `MarkEventAsNotOccured(idx)`,
`HasEventOccured(idx)` (биты `OccuredEvents`), `SetHouse/GetHouse`,
`TagClass::HasBeenDestroyed()`, `TriggerClass::HasBeenDestroyed()`.

[ВЫВОД] Самый дешёвый слой для новых систем — чтение полей и обход массивов: ни вызова,
ни хука, ни риска конфликта. Следующий слой — вызовы из таблиц выше (52 из 56 полностью
свободны).

## Чего не дублировать

[ФАКТ] Phobos уже правит 4 функции этих классов изнутри (`TEventClass_Persistable`,
`TriggerTypeClass_HasGlobalSetOrClearedEvent`, `TriggerTypeClass_HasLocalSetOrClearedEvent`,
`TEventClass_GetFlags`) — то есть расширение набора событий у него уже есть.
[ВЫВОД] Свои «новые события триггеров» LuaAPI должен строить иначе (например, через
`RaiseEvent`/`RegisterEvent` + свои данные), а не повторять правку тех же предикатов.

## Что не удалось проверить

- Фактическое поведение вызовов в игре: ни одна из 56 функций не вызывалась — только
  дизассемблер и заголовки. Ошибки в предполагаемых предусловиях (например, валидность
  `Array` до старта матча) не проверялись.
- Виртуальные методы классов (`Load`, `Save`, `PointerExpired`, `ComputeCRC`) в каталог не
  входят: они вызываются через vtable, а не по фиксированному адресу из JSON.
- Что именно проверяет `TriggerTypeClass::GetFlags` и как интерпретировать его байт:
  видно, что он обходит события и зовёт `0x6E3EE0` / `0x71F680`, но без запуска семантика
  битов не подтверждена.
- Сигнатуры, помеченные «частично»: их результат в игре включает правку Phobos — какая
  именно, проверяется только чтением его хуков (в `needs-hook.md`), запуском не сверялось.

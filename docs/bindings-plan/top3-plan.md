# top3-plan.md — что можно привязывать у топ-3

[ФАКТ] Критерий взят из пилота (`docs/pilot-trigger-tag/design.md` §3): в Lua выносятся только
вызовы-геттеры и чистые предикаты плюс чтение полей; всё, что меняет состояние движка, — отдельный
список и в этом этапе запрещено; функции, внутри которых стоит чужой хук, не биндятся вообще.

[ФАКТ] Хуки считались по всем трём DLL (Ares 1460 + Phobos 1088 + Spawner 342 = 2890), попадание —
по диапазону `[адрес, адрес+размер)` функции.

---

## 1. TagTypeClass — 12 функций, 3 поля, **0 хуков**

[ФАКТ] Адреса и размеры — из `ra2-classes-all.json`, сверены с `third_party/YRpp/TagTypeClass.h`.

### Можно: чистое чтение и предикаты

| функция | адрес | размер | что делает |
|---|---|---|---|
| `HasAllowWinAction` | `0x006E6220` | 40 | предикат; внутри `TriggerTypeClass::HasAllowWinAction`, хуков нет |
| `HasCrossesHorizontalLineEvent` | `0x006E6250` | 40 | то же для горизонтали |
| `HasCrossesVerticalLineEvent` | `0x006E6280` | 40 | то же для вертикали |
| `HasZoneEntryByEvent` | `0x006E62B0` | 40 | то же для входа в зону |
| `ContainsTrigger(TriggerTypeClass*)` | `0x006E62E0` | 38 | проверка списка; вызовов в известные функции нет |
| `FindByNameOrID(name)` | `0x006E5E70` | 84 | поиск по `TagTypeClass::Array`; вызовов нет |

Плюс чтение полей: `ArrayIndex`, `Persistence`, `FirstTrigger` (указатель — отдавать как объект
`TriggerType` или `nil`), и унаследованные `ID`/`Name`/`ArrayIndex` из `AbstractTypeClass`; список —
`TagTypeClass::Array` (`0xB0E780`).

[ГИПОТЕЗА] `FindByNameOrID` только ищет: в теле нет вызовов ни в конструктор, ни в `GetInstance`,
поэтому тип не создаётся. Отдельно проверить на живом матче нельзя (запуск запрещён).

### Нельзя: внутри исключённая функция

| функция | адрес | причина |
|---|---|---|
| `GetFlags` | `0x006E61F0` | на `+0x10` вызывает `TriggerTypeClass::GetFlags` (`0x7271E0`) — исключённую (хук Phobos `0x7271F9`) |

### Меняют состояние — отдельный список (не биндить)

`AddTrigger` (`0x006E5DD0`), `RemoveTrigger` (`0x006E5E00`), `LoadFromINIList` (`0x006E5ED0`),
`SaveToINIList` (`0x006E5FE0`), конструктор `TagTypeClass(char const*)` (`0x005447C0`).

[ВЫВОД] Итог: 6 функций + 3 поля можно, 1 нельзя из-за чужого хука, 5 меняют состояние.
Это самый безопасный класс плана: ни одного хука во всём классе.

---

## 2. TriggerTypeClass — 13 функций, 9 полей, 3 хука

### Можно: чистое чтение и предикаты

| функция | адрес | размер | что делает |
|---|---|---|---|
| `HasCrossesVerticalLineEvent` | `0x00726F50` | 33 | тест списка событий на id `0x1A`; вызовов нет |
| `HasCrossesHorizontalLineEvent` | `0x00726F80` | 33 | тест на id `0x19` |
| `HasZoneEntryByEvent` | `0x00726FB0` | 33 | тест на id `0x18` |
| `HasAllowWinAction` | `0x00726FE0` | 33 | тест списка действий на id `0x0F` |
| `FindByNameOrID(name)` | `0x00727120` | 97 | поиск по `TriggerTypeClass::Array` (`0x8B4178`) |

Плюс чтение полей: `ArrayIndex`, `Difficulty[3]`, `Enabled`, `MustTransfer`, `House`,
`NextTrigger`, `FirstEvent`, `FirstAction`.

[ВЫВОД] `FirstEvent`/`FirstAction` — указатели на `TEventClass`/`TActionClass`; сами эти классы
имеют 15 и 5 хуков внутри, поэтому в этом этапе их отдавать нельзя — только счётчик/наличие
(`firstEvent ~= nil`), без объектов.

### Нельзя: внутри хуки Phobos

| функция | адрес | хук |
|---|---|---|
| `GetFlags` | `0x007271E0` | `0x7271F9` |
| `HasGlobalSetOrClearedEvent` | `0x00727010` | `0x727024` |
| `HasLocalSetOrClearedEvent` | `0x00727050` | `0x727064` |

### Меняют состояние — отдельный список

`RemoveAction` (`0x007279E0`), `RemoveEvent` (`0x00727A40`), `LoadFromINIList` (`0x007275D0`),
`SaveToINIList` (`0x00727880`), конструктор `TriggerTypeClass(char const*)` (`0x00726C80`).

[ВЫВОД] Итог: 5 функций + 8 полей можно, 3 нельзя (это ровно четыре исключённые из пилота),
5 меняют состояние.

---

## 3. TeamTypeClass — 12 функций, 42 поля, **0 хуков**

### Можно: чистое чтение и предикаты

| функция | адрес | размер | что делает |
|---|---|---|---|
| `GetGroup` | `0x006F1870` | 33 | номер группы |
| `GetWaypoint(buffer)` | `0x006F18A0` | 57 | координаты точки сбора |
| `GetTransportWaypoint(buffer)` | `0x006F18E0` | 57 | координаты точки посадки |
| `GetHouse` | `0x006F2070` | 44 | `jmp HouseClass::FindByPlayerAt` — только чтение |
| `FindFirstInstance` | `0x006F1F70` | 40 | первый живой экземпляр (`TeamClass*`) или `nil` |

Плюс чтение полей (42): `Group`, `VeteranLevel`, `Priority`, `Max`, `TechLevel`, `Waypoint`,
`TransportWaypoint`, `cntInstances`, `Owner`, `Tag`, `ScriptType`, `TaskForce`, флаги
(`Autocreate`, `Reinforce`, `Aggressive`, `Recruiter`, `IsBaseDefense`, `OnlyTargetHouseEnemy`, …).
Указатели `Tag`/`ScriptType`/`TaskForce` лучше отдавать как `nil`/`true`, а не как объекты.

### Не проверено

[ФАКТ] `CanRecruitUnit(FootClass*, HouseClass*)` (`0x006F1320`) в `functions.csv` без размера
(`size=null`), поэтому попадание хуков внутрь не проверялось.

[ВЫВОД] Биндить её в этом этапе нельзя — не доказано, что внутри нет хука. Нужен отдельный разбор
дизассемблером.

### Меняют состояние — отдельный список

`CreateTeam(HouseClass*)` (`0x006F09C0`), `DestroyAllInstances` (`0x006F0A70`),
`FlashAllInstances(int)` (`0x006F1F30`), `ProcessTaskForce` (`0x006F1FA0`),
`ProcessAllTaskforces` (`0x006F2040`), `LoadFromINIList` (`0x006F19B0`),
конструктор `TeamTypeClass(char const*)` (`0x006F06E0`).

[ВЫВОД] Итог: 5 функций + 42 поля можно, 1 не проверена, 7 меняют состояние, хуков внутри нет.

---

## Сводка по трём классам

| класс | можно | нельзя (хук) | не проверено | меняют состояние | хуков внутри |
|---|---|---|---|---|---|
| `TagTypeClass` | 6 + 3 поля | 1 | 0 | 5 | **0** |
| `TriggerTypeClass` | 5 + 8 полей | 3 | 0 | 5 | 3 |
| `TeamTypeClass` | 5 + 42 поля | 0 | 1 | 7 | **0** |

[ВЫВОД] Все три — «типы»: их объекты стабильны весь матч, поэтому кэш userdata по образцу пилота
(`T* → luaL_ref`, сброс в `ResetSession`) подходит без изменений.

## Что не удалось проверить

- Поведение в живой игре: запуск запрещён условиями этапа.
- `TeamTypeClass::CanRecruitUnit` и две функции без размера — покрытие хуками не установлено.
- Создаёт ли `TagTypeClass::FindByNameOrID`/`TriggerTypeClass::FindByNameOrID` новый тип при
  промахе: вызовов в конструктор в теле нет, но косвенные вызовы скан не видит.

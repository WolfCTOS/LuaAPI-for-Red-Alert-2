# pilot-gaps.md — вызывают ли привязанные функции исключённые

## 1. Чего не было в отчёте пилота

[ФАКТ] В `docs/pilot-audit/bindings-audit.md` есть таблицы привязанных функций и таблица четырёх
исключённых, но **нет** раздела «вызывает ли привязанная функция исключённую внутри тела».
Требование пункта 4 относится к этому отчёту, поэтому раздел заведён здесь.

[ФАКТ] Четыре исключённые (внутри — хуки Phobos):

| функция | адрес | хук Phobos |
|---|---|---|
| `TriggerClass::RegisterEvent` | `0x007264C0` | `0x726577` |
| `TriggerTypeClass::GetFlags` | `0x007271E0` | `0x7271F9` |
| `TriggerTypeClass::HasGlobalSetOrClearedEvent` | `0x00727010` | `0x727024` |
| `TriggerTypeClass::HasLocalSetOrClearedEvent` | `0x00727050` | `0x727064` |

## 2. Методика проверки

[ФАКТ] Статический скан `gamemd.exe` (только чтение файла): в диапазоне
`[адрес, адрес + размер)` каждой функции искались прямые переходы `E8 rel32` (call),
`E9 rel32` (jmp) и `0F 8x rel32` (jcc); цель принималась, только если попадала внутрь известной
функции из `ra2-classes-all.json`. Затем — обход достижимости (BFS) от каждой привязанной функции
до четырёх исключённых адресов.

## 3. Результат

[ФАКТ] Ни одна из 11 привязанных в пилоте функций не достигает ни одной из четырёх исключённых.

| привязанная функция | адрес | что вызывает внутри |
|---|---|---|
| `TagClass::HasCrossesVerticalLineEvent` | `0x006E5300` | `TagTypeClass::HasCrossesVerticalLineEvent` → `TriggerTypeClass::HasCrossesVerticalLineEvent` |
| `TagClass::HasCrossesHorizontalLineEvent` | `0x006E5320` | `TagTypeClass::HasCrossesHorizontalLineEvent` → `TriggerTypeClass::HasCrossesHorizontalLineEvent` |
| `TagClass::HasZoneEntryByEvent` | `0x006E5340` | `TagTypeClass::HasZoneEntryByEvent` → `TriggerTypeClass::HasZoneEntryByEvent` |
| `TagClass::HasAllowWinAction` | `0x006E5360` | `TagTypeClass::HasAllowWinAction` → `TriggerTypeClass::HasAllowWinAction` |
| `TagClass::ContainsTrigger` | `0x006E5380` | вызовов в известные функции нет |
| `TagClass::IsOnlyInstanceOfType` | `0x006E5850` | вызовов в известные функции нет |
| `TagClass::ShouldReplace` | `0x006E57C0` | вызовов в известные функции нет |
| `TriggerClass::HasCrossesHorizontalLineEvent` | `0x00726250` | `TriggerTypeClass::HasCrossesHorizontalLineEvent` |
| `TriggerClass::HasCrossesVerticalLineEvent` | `0x00726290` | `TriggerTypeClass::HasCrossesVerticalLineEvent` |
| `TriggerClass::HasZoneEntryByEvent` | `0x007262D0` | `TriggerTypeClass::HasZoneEntryByEvent` |
| `TriggerClass::HasAllowWinAction` | `0x00726310` | `TriggerTypeClass::HasAllowWinAction` |

[ФАКТ] Функции `TriggerTypeClass::Has*Event` (`0x726F50`, `0x726F80`, `0x726FB0`, `0x726FE0`)
сами не делают вызовов в известные функции — цепочка обрывается на них.

[ВЫВОД] Пилот корректен: ни один биндинг не тянет за собой поведение Phobos.

## 4. Ловушка, найденная при проверке (не входит в пилот)

[ФАКТ] `TagTypeClass::GetFlags` (`0x006E61F0`, 38 байт) на `+0x10` делает
`call 0x7271E0` — это **исключённая** `TriggerTypeClass::GetFlags`. То есть «безобидный» геттер
флагов типа тега на самом деле возвращает значение, посчитанное кодом, который правит Phobos.

[ВЫВОД] Если бы `TagTypeClass::GetFlags` привязали «как чтение», требование «не включать четыре
исключённые» было бы нарушено транзитивно. В `pilot-audit/bindings-audit.md` этого пункта нет:
там `TagTypeClass` вообще не рассматривался.

[ФАКТ] `TriggerClass::HasGlobalSetOrClearedEvent` (`0x00726350`) — одноимённая, но **другая**
функция: она не входит в четыре исключённые, хуков внутри нет и в пилоте не привязана.

[ВЫВОД] Для следующего этапа список запрещённых надо расширять не по имени, а по достижимости:
минимум `TriggerTypeClass::{GetFlags, HasGlobalSetOrClearedEvent, HasLocalSetOrClearedEvent}`,
`TagTypeClass::GetFlags`, `TriggerClass::RegisterEvent`.

## Что не удалось проверить

- Косвенные вызовы (`call [reg]`, виртуальные через vtable) скан не видит: он ловит только прямые
  `rel32`. Если исключённая функция вызывается через указатель, проверка это не поймает.
- Функции без размера в `functions.csv` (`TeamTypeClass::CanRecruitUnit`,
  `TeamTypeClass::LoadFromINIList`, `TeamTypeClass::ProcessAllTaskforces`) не сканировались вовсе.
- Поведение в игре — запуск запрещён, проверка только статическая.

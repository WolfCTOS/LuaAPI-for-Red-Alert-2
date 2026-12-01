# Примитивы, для которых нужен хук

Здесь только те сценарии по `TagClass` / `TagTypeClass` / `TriggerClass` / `TriggerTypeClass`,
где **вызов функции цели не достигает**: решение принимает движок, а не LuaAPI, поэтому
перехватить его можно только хуком. Адреса, размеры и соглашения — из
`docs/ra2-classes-all.json`; статус — сверка с `.syhks00` в `Ares.dll` и `Phobos.dll`
(методика и рантайм-подтверждение — в `docs/luaapi-vs-ares-phobos/overlaps.md`).

[ФАКТ] Ни одна из 56 функций этих классов **не перехвачена на входе** ни в Ares, ни в Phobos:
0 совпадений точного адреса с точкой входа, 0 хуков, накрывающих вход диапазоном снаружи.
Четыре функции имеют хук Phobos **внутри тела**:

| функция | вход | размер | хук Phobos | смещение от входа | имя хука Phobos |
|---|---|---|---|---|---|
| `TriggerClass::RegisterEvent` | `0x007264C0` | 251 | `0x00726577` (7 б) | +183 | `TEventClass_Persistable` |
| `TriggerTypeClass::HasGlobalSetOrClearedEvent` | `0x00727010` | 52 | `0x00727024` (5 б) | +20 | `TriggerTypeClass_HasGlobalSetOrClearedEvent` |
| `TriggerTypeClass::HasLocalSetOrClearedEvent` | `0x00727050` | 52 | `0x00727064` (5 б) | +20 | `TriggerTypeClass_HasLocalSetOrClearedEvent` |
| `TriggerTypeClass::GetFlags` | `0x007271E0` | 88 | `0x007271F9` (5 б) | +25 | `TEventClass_GetFlags` |

[ВЫВОД] Хук LuaAPI **на входе** любой из этих функций конфликта не создаёт: диапазоны не
пересекаются (вход + 5 байт заканчивается за 15–178 байт до хука Phobos), и правка Phobos
остаётся внутри оригинала. Конфликт возникает только если LuaAPI захочет встать ровно на
байт Phobos (`0x727024`, `0x727064`, `0x7271F9`, `0x726577`) — это тот же случай, что
разобран в `overlaps.md`: MinHook сохранит чужой `E9` в трамплин, цепочка не порвётся, но
порядок «кто первый» станет важен.

## 1. Расширение набора событий триггера

Движок сам спрашивает у типа триггера «есть ли у тебя событие X» и по ответу решает,
обрабатывать ли событие. Вызвать предикат из LuaAPI можно (см. `callable-primitives.md`),
но это ничего не изменит — ответ движку даёт его собственный вызов.

| что перехватить | адрес | конв. | размер | вызов без хука | статус |
|---|---|---|---|---|---|
| `TriggerTypeClass::HasCrossesVerticalLineEvent` | `0x00726F50` | `__thiscall` | 33 | читает — да, меняет — нет | свободна |
| `TriggerTypeClass::HasCrossesHorizontalLineEvent` | `0x00726F80` | `__thiscall` | 33 | то же | свободна |
| `TriggerTypeClass::HasZoneEntryByEvent` | `0x00726FB0` | `__thiscall` | 33 | то же | свободна |
| `TriggerTypeClass::HasAllowWinAction` | `0x00726FE0` | `__thiscall` | 33 | то же | свободна |
| `TriggerTypeClass::HasGlobalSetOrClearedEvent` | `0x00727010` | `__thiscall` | 52 | то же | **частично**: Phobos `+20` |
| `TriggerTypeClass::HasLocalSetOrClearedEvent` | `0x00727050` | `__thiscall` | 52 | то же | **частично**: Phobos `+20` |
| `TriggerTypeClass::GetFlags` | `0x007271E0` | `__thiscall` | 88 | то же | **частично**: Phobos `+25` |

[ФАКТ] Предикаты — чистые тесты списков: `TriggerTypeClass::HasCrossesVerticalLineEvent`
берёт `[ecx+0xAC]` (`FirstEvent`) и ищет id `0x1A`; `HasZoneEntryByEvent` — `0x18`;
`HasCrossesHorizontalLineEvent` — `0x19`; `HasAllowWinAction` берёт `[ecx+0xB0]`
(`FirstAction`) и ищет id `0x0F`. Значения совпадают с `enum class TriggerEvent`
(`third_party/YRpp/GeneralDefinitions.h:283`).

[ВЫВОД] Хукать достаточно **лист цепочки** (`TriggerTypeClass::*`): обёртки
`TagTypeClass::Has*` (`0x6E6220`…`0x6E62B0`) и `TagClass::Has*` (`0x6E5300`…`0x6E5360`) —
делегаты, они всё равно придут в лист. Это 1 хук вместо 3 на каждое событие.

[ВЫВОД] Не дублировать Phobos: он уже правит `GetFlags` и два `HasGlobal/LocalSetOrCleared`
изнутри — свои расширения событий LuaAPI должен строить на других точках (см. п. 2) или
договориться с его правкой, а не переписывать её.

## 2. Наблюдение и подмена момента срабатывания

| что перехватить | адрес | конв. | размер | вызов без хука | статус |
|---|---|---|---|---|---|
| `TagClass::RaiseEvent` | `0x006E53A0` | `__thiscall` | 441 | поднять событие вручную — да; узнать, что движок его поднял — нет | свободна |
| `TriggerClass::RegisterEvent` | `0x007264C0` | `__thiscall` | 251 | принять событие вручную — да; перехватить все события движка — нет | **частично**: Phobos `+183` |
| `TriggerClass::FireActions` | `0x007265C0` | `__thiscall` | 102 | выполнить действия вручную — да; запретить/дополнить движковые — нет | свободна |

[ФАКТ] `TagClass::RaiseEvent` (`0x6E53A0`) внутри зовёт `TriggerClass::RegisterEvent`
(`0x7264C0`), `TriggerClass::FireActions` (`0x7265C0`) и `TriggerClass::Destroy` (`0x726720`),
то есть это верхняя точка всей обработки события на теге.
[ВЫВОД] Для «своего» события, которое LuaAPI поднимает сам, хук не нужен вовсе —
достаточно `tag->RaiseEvent(...)`. Хук нужен, только чтобы видеть события, которые поднимает
**движок**, или чтобы отменить чужие действия (вернуть ненулевой адрес из своего хука в
Syringe-стиле либо не звать оригинал в MinHook-детуре).

## 3. Флаги global/local

| что перехватить | адрес | конв. | размер | вызов без хука | статус |
|---|---|---|---|---|---|
| `TriggerClass::NotifyGlobalChanged` | `0x007263A0` | `__thiscall` | 44 | уведомить вручную — да | свободна |
| `TriggerClass::NotifyLocalChanged` | `0x007263D0` | `__thiscall` | 44 | то же | свободна |
| `TagClass::NotifyGlobalChanged` | `0x006E57F0` | `__fastcall` | 45 | обойти все теги — да | свободна |
| `TagClass::NotifyLocalChanged` | `0x006E5820` | `__fastcall` | 45 | то же | свободна |
| `TriggerClass::ResetTimers` | `0x00726400` | `__thiscall` | 190 | сбросить таймеры вручную — да | свободна |

[ФАКТ] `TriggerClass::NotifyGlobalChanged` внутри зовёт `TriggerTypeClass::HasGlobalSetOrClearedEvent`
(`0x727010`) и `TriggerClass::ResetTimers` (`0x726400`) — то есть это путь «движок сообщил,
что глобал изменился».
[ВЫВОД] Хук здесь нужен только для наблюдения за моментами, когда движок сам меняет глобалы;
для собственных систем достаточно вызвать `Notify*`/`ResetTimers` напрямую.

## 4. Жизненный цикл объектов

| что перехватить | адрес | конв. | размер | статус |
|---|---|---|---|---|
| `TagClass::GetInstance` | `0x006E52A0` | `__fastcall` | 67 | свободна |
| `TriggerClass::GetInstance` | `0x00726630` | `__fastcall` | 83 | свободна |
| `TagClass::Destroy` | `0x006E5230` | `__thiscall` | 92 | свободна |
| `TriggerClass::Destroy` | `0x00726720` | `__thiscall` | 92 | свободна |
| `TagClass::DeleteAll` | `0x006E5570` | `__stdcall` | 37 | свободна |
| конструкторы: `TagClass` `0x006E4DE0`, `TriggerClass` `0x00725FA0`, `TagTypeClass` `0x005447C0`, `TriggerTypeClass` `0x00726C80` | — | `__thiscall` | 374–573 | свободны |

[ВЫВОД] Здесь «нужен хук» относится только к сценарию «узнать о создании/удалении объекта,
сделанного движком». Сами вызовы (`GetInstance`, `Destroy`) безопасны и свободны.

## 5. INI-загрузка

| что перехватить | адрес | конв. | размер | статус |
|---|---|---|---|---|
| `TagTypeClass::LoadFromINIList` | `0x006E5ED0` | `__fastcall` | 259 | свободна |
| `TagTypeClass::SaveToINIList` | `0x006E5FE0` | `__fastcall` | 145 | свободна |
| `TriggerTypeClass::LoadFromINIList` | `0x007275D0` | `__fastcall` | 197 | свободна |
| `TriggerTypeClass::SaveToINIList` | `0x00727880` | `__fastcall` | 339 | свободна |

[ВЫВОД] Вызвать можно в любой момент (например, перечитать INI после правки), хук нужен лишь
если требуется подмешать свои поля **в момент** штатной загрузки карты.

## Как проверялся статус

1. Из `Ares.dll` и `Phobos.dll` прочитана `.syhks00` (1460 и 1088 записей).
2. Для каждой из 56 функций проверено: есть ли хук точно на входе; попадает ли адрес хука
   в `[вход, вход+размер)`; накрывает ли вход хук, начавшийся раньше (таких нет).
3. Отдельно проверено, что ни один из 7 детуров LuaAPI не лежит внутри этих функций —
   иначе вызов проходил бы через собственный хук LuaAPI (не конфликт, но надо знать).

## Что не удалось проверить

- Поведение при реальном хуке: ничего не запускалось; выводы о «движок решает сам» сделаны
  по дизассемблеру (кто вызывает функцию) и по именам/комментариям YRpp.
- Что именно делает хук Phobos `TEventClass_Persistable` в `RegisterEvent` и какой бит
  меняет `TEventClass_GetFlags`: читались только адреса и имена из `.syhks00`, тела хуков
  Phobos не разбирались — значит, «не дублировать» здесь опирается на имена.
- Порядок вызова хуков LuaAPI и Phobos на одном адресе в рантайме не проверялся
  (см. `docs/luaapi-vs-ares-phobos/syringe-behavior.md`, там же ограничения).
- Свободность адресов не равна безопасности вызова: предусловия (валидный `Array`, активный
  матч) не проверялись.

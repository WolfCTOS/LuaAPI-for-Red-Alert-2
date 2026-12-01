# offset-check.md — сверка смещений полей (YRpp vs ra2-classes-all.json)

## Метод

[ФАКТ] Смещения в `src/bindings_tag_trigger.cpp` закреплены `static_assert`-ами
(`offsetof`) — значит значения в таблице ниже это не «на глаз», а проверенное
компилятором (MSVC 19.37, Win32, `sizeof(TagClass)==0x38`, `sizeof(TriggerClass)==0x48`).
Значения из JSON получены чтением `docs/ra2-classes-all.json` (`classes.<Class>.fields[].offset`,
десятичные, переведены в hex).

## TagClass (size 56 = 0x38)

| Поле | YRpp (static_assert) | JSON | Совпало |
|---|---|---|---|
| `Type` | 0x24 | 36 = 0x24 | да |
| `FirstTrigger` | 0x28 | 40 = 0x28 | да |
| `InstanceCount` | 0x2C | 44 = 0x2C | да |
| `DefaultCoords` | 0x30 | 48 = 0x30 | да |
| `Destroyed` | 0x34 | 52 = 0x34 | да |
| `IsExecuting` | 0x35 | 53 = 0x35 | да |
| (padding) | — | 54 (padding_36) | — |

## TriggerClass (size 72 = 0x48)

| Поле | YRpp (static_assert) | JSON | Совпало |
|---|---|---|---|
| `Type` | 0x24 | 36 = 0x24 | да |
| `NextTrigger` | 0x28 | 40 = 0x28 | да |
| `House` | 0x2C | 44 = 0x2C | да |
| `Destroyed` | 0x30 | 48 = 0x30 | да |
| `Timer` | 0x34 | 52 = 0x34 | да |
| `OccuredEvents` | 0x40 | 64 = 0x40 | да |
| `Enabled` | 0x44 | 68 = 0x44 | да |
| (align) | — | 49 (align_31) | — |

[ВЫВОД] Расхождений нет: все поля, которые читает пилот, в YRpp и в JSON лежат по
одним и тем же адресам, размеры классов тоже совпадают. Значит JSON-каталог можно
использовать как источник для следующих классов без ручной проверки каждого поля.

## Массивы (статические адреса, YRpp)

[ФАКТ] `TagClass::Array` — `DEFINE_REFERENCE(DynamicVectorClass<TagClass*>, Array, 0xB0E720u)`
(указатель на данные +4, `Count` +0x10); `TriggerClass::Array` — 0xA8EAE8
(данные 0xA8EAEC, `Count` 0xA8EAF8). Оба используются через YRpp, руками адреса не
прописаны — при смене раскладки сломается компиляция, а не рантайм.

[ГИПОТЕЗА] Смещения совпадают и для остальных классов этой пятёрки
(`TagTypeClass`, `TriggerTypeClass`), но их поля пилот не читает, отдельно не сверялись.

## Проверка 0x70E1A0 (диагностика из отдельного коммита)

[ФАКТ] Ожидание из `docs/hook-overlap/order-of-init.md`: ванильный пролог
`56 8B F1 8B 06 FF 90 84`. Живой лог: `E9 2E 95 E6 00 FF 90 84` — первый байт `E9`
(безусловный jmp), т.е. на момент установки нашего хука по адресу уже стоит переход
Syringe/Phobos (`TechnoClass_GetTurretWeapon_LaserWeapon`), и MinHook цепляется к
нему, а не к ванильному коду. Поведение хука не менялось.

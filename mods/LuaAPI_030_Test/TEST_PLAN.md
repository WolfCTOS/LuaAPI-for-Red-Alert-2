# LuaAPI 0.3.0 — P0 smoke tests

Enabled only when `LuaAPI_030_Test` is listed in `mods/active_mods.txt`.

| id | проверка | грейд |
|---|---|---|
| T11 | `World.GetWeaponType("ApocAP")`: таблица, числовые `Damage`/`RangeCells`, строковые `Projectile`/`Warhead`, `Flags`; неизвестный ID и пустая строка → `nil` | STATIC VERIFIED / UNVERIFIED LIVE |
| T12 | `World.GetWarheadType("NUKE")`: `Verses` из 11 чисел, `InfDeath`, `Flags.Radiation`; неизвестный ID → `nil` | STATIC VERIFIED / UNVERIFIED LIVE |
| T13 | `World.GetTechnoType("APOC")`: новые ключи P0; `Weapons`/`EliteWeapons` содержат **только непустые** слоты и по длине равны `ValidWeaponCount`/`ValidEliteWeaponCount` (≤18); 18 бит Veteran/Elite | STATIC VERIFIED / UNVERIFIED LIVE |
| T14 | 100 детерминированных невалидных ID подряд в трёх функциях + пустая строка: везде `nil`, без AV и Lua-ошибки | UNVERIFIED LIVE |
| T15 | `HollowPoint.Verses`: дробный формат — `Verses[1] == 2.0` (200%), `Verses[4] == 0.01` (1%) | STATIC VERIFIED (INI + RE) / UNVERIFIED LIVE |

T14 намеренно не использует `math.random()` / `os.time()` — это сохраняет
детерминизм CnCNet. Тесты проверяют форму данных, а не игровую семантику.

## Что нельзя проверить этим модом

- **Размер `ABSTRACTTYPE_ARRAY` до/после smoke.** Исходно `Find()`
  (`YRpp/AbstractTypeClass.h:13-28`) только читает массив и не аллоцирует,
  но измерить счётчик массива из Lua нечем. Нужно вручную:
  снять `WeaponTypeClass::Array.Count`, `WarheadTypeClass::Array.Count`,
  `TechnoTypeClass::Array.Count` до и после T14 в отладчике/диагностической
  сборке. Ожидание: значения не изменились.
- **Отсутствие AV в реальном движке.** T14 ловит Lua-ошибки, но не SEH внутри
  DLL; нужно прогнать матч с `LuaAPI.log` без `[LuaAPI] ... error` и без crash.

# LuaAPI 0.3.0 — P0 smoke tests

Enabled only when `LuaAPI_030_Test` is listed in `mods/active_mods.txt`.

| id | проверка | грейд |
|---|---|---|
| T11 | `World.GetWeaponType("ApocAP")`: таблица, числовые `Damage`/`RangeCells`, строковые `Projectile`/`Warhead`, `Flags` с булевыми полями; неизвестный ID и пустая строка → `nil` | STATIC VERIFIED / UNVERIFIED LIVE |
| T12 | `World.GetWarheadType("NUKE")`: `Verses` из 11 чисел, `InfDeath`, `Flags.Radiation`; неизвестный ID → `nil` | STATIC VERIFIED / UNVERIFIED LIVE |
| T13 | `World.GetTechnoType("APOC")`: новые ключи P0, 18 слотов `Weapons`/`EliteWeapons`, 18 бит `VeteranAbilities`/`EliteAbilities`; неизвестный ID → `nil` | STATIC VERIFIED / UNVERIFIED LIVE |

Тесты проверяют **контракт формы данных**, а не игровую семантику. Для
`getWeaponType`/`GetWarheadType`/`GetTechnoType` значения остаются
`UNVERIFIED LIVE` до матч-лога.

Ограничения по Ares/Phobos зафиксированы в `PROJECT/AUDIT_ARES_PHOBOS.md`:
возвращаются только ванильные поля YRpp, ext-данные расширений не читаются.

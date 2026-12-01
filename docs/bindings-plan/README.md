# bindings-plan — какие классы биндить дальше

Дата: 2026-12-01. Только чтение и анализ: код, ветки и файлы игры не менялись, коммитов нет, игра не запускалась.

- [ФАКТ] В каталоге 283 класса; привязано 12 — объектами `HouseClass`, `TechnoClass`, `UnitClass`, `AircraftClass`, `BuildingClass`, `TagClass`, `TriggerClass`, снимками через `World.*` — `WeaponTypeClass`, `WarheadTypeClass`, `TechnoTypeClass`, `CellClass`, `TeamClass`.
- [ФАКТ] Без биндингов 271 класс: 137 с функциями, 134 только с полями.
- [ФАКТ] Хуков внутри 2890 (Ares 1460 + Phobos 1088 + Spawner 342); у 65 классов с функциями внутри хуков нет.
- [ВЫВОД] Топ: `TagTypeClass`, `TriggerTypeClass`, `TeamTypeClass`, `AITriggerTypeClass`, `MessageListClass`, `ScriptTypeClass`, `UnitTypeClass`, `InfantryTypeClass`, `TaskForceClass`, `WaypointClass`.
- [ФАКТ] Пилотные 11 функций не вызывают ни одной из четырёх исключённых; но `TagTypeClass::GetFlags` вызывает исключённую `TriggerTypeClass::GetFlags`.

Файлы: [candidates.md](candidates.md), [top3-plan.md](top3-plan.md), [pilot-gaps.md](pilot-gaps.md).

Не проверено: поведение в игре (запуск запрещён); косвенные вызовы в графе.

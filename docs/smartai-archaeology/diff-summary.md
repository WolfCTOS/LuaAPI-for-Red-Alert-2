# Сравнение версий SmartAI

## Что с чем сравнивалось

[ФАКТ] Самый большой `main.lua` **в репозитории** — `89f6e65` (5495 строк, 281 541 байт). Следующий по размеру — `b087b51` (5466 строк, непосредственно предыдущий коммит того же дня), затем `3767761` / `5a482b5` / `453769d` / `a7bb8bf^` (5147 строк, идентичное содержимое: md5 `7853046024f05328f33f23b27a7ead33`).

Поэтому сравнение сделано в двух разрезах:
1. `89f6e65` (максимум) ↔ `b087b51` (предыдущий, 5466) — один коммит «Fix SmartAI command provenance and audit logging»;
2. `89f6e65` ↔ `3767761` (5147) — граница «больших» изменений 2026-10-03 → 2026-11-03;
3. дополнительно, вне репозитория: `89f6e65` ↔ `D:\Projects\Yuris-Echo\mods\Smart AI\main.lua` (6344 строки, 2026-11-11) — самая крупная найденная реализация вообще.

Команды: `diff -u` по извлечённым копиям, `grep -o "SmartAI\.[A-Za-z0-9_]*" | sort -u` для ключей, `grep -o -E "^(local )?function ..."` для функций.

## 1. `89f6e65` ↔ `b087b51`

[ФАКТ] Изменено 179 строк (104+/75−), 0 изменений в списке функций: в обеих версиях 53 определения функций (`local function` / `function` на верхнем уровне) с одинаковыми именами.
[ФАКТ] Новые публичные ключи в `89f6e65`: `SmartAI.logHouseAuditHeartbeat`, `SmartAI.resetProvenance`. (`SmartAI.prov`, `SmartAI.logAuditHeartbeat`, `SmartAI.logCommand`, `SmartAI.logTargetEval` уже были в `b087b51`.)
[ВЫВОД] Коммит — про провенанс команд и аудит-логи, архитектура слоёв не менялась.

## 2. `89f6e65` ↔ `3767761` (5147)

[ФАКТ] Диффуется 474 строки (сумма `+`/`−`), ~41 хунк.
[ФАКТ] Функции: те же 53, ни одна не добавлена и не удалена. Изменились только **сигнатуры** пяти «приказных» функций — добавлены параметры провенанса:
- `orderMove(e, x, y)` → `orderMove(e, x, y, issuer, system, reason, extra)`
- `orderMoveTracked(e, x, y, site, frame)` → `orderMoveTracked(e, x, y, site, frame, issuer, system, reason, extra)`
- `orderAttack(e, target)` → `orderAttack(e, target, issuer, system, reason, extra)`
- `orderHarvest(e, x, y)` → `orderHarvest(e, x, y, issuer, system, reason, extra)`
- `orderDestroy(e, amount)` → `orderDestroy(e, amount, issuer, system, reason, extra)`

[ФАКТ] Верхнеуровневые константы (`^local [A-Z][A-Z0-9_]+`) в обеих версиях совпадают полностью — ни одна не появилась и не исчезла.
[ФАКТ] Публичные ключи `SmartAI.*`: было 10 (`BUILDLAW_GRACE`, `BUILDLAW_SELL_CAP`, `BeliefInspect`, `DIFFICULTY`, `DIFFICULTY_FALLBACK`, `MoveInspect`, `QMARK_WINDOW`, `SURRENDER_ENGINE_CALL`, `StanceInspect`, `Update`), стало 16 — добавлены `prov`, `logCommand`, `logAuditHeartbeat`, `logHouseAuditHeartbeat`, `logTargetEval`, `resetProvenance`.
[ВЫВОД] Между 5147 и 5495 строками **нет** ни нового слоя, ни новой константы, ни новой функции: только сквозная «провенанс-обвязка» приказов (кто/зачем отдал приказ) и аудит-логи. Отсутствующих в одной версии функций/констант/слоёв не обнаружено.

## 3. `89f6e65` ↔ Yuris-Echo (6344, вне LuaAPI)

[ФАКТ] Файл: `D:\Projects\Yuris-Echo\mods\Smart AI\main.lua`, 6344 строки, 329 094 байта, mtime 2026-11-11, md5 `e0c359d20e734db79fa3bfe762384edd` (в репозитории — `9f56c931fba9c3d0b02b127996ccf0f1`). Репозиторий `D:\Projects\Yuris-Echo`, ветка `fix/skirmish-ui-regression`, коммит файла — `e00042b` (2026-11-11, «Smart AI: add config module, wire presets/types, add order priority arbitration»).
[ФАКТ] Функций — 63 (против 53), плюс отдельный модуль конфигурации `smartai_config.lua` (169 строк) и `smartai.lua` (744 строки, отдельная реализация-предшественник).

Ключи/сущности, которых **нет** в репозиторной `89f6e65`:
- `SmartAI.requestVanillaProduction` — граница запроса производства; создаёт объект-запрос и при `SmartAI.CAPTURE_BUILD_DEFENSES_NATIVE = true` пытается `aiHouse:Produce` / `aiHouse:QueueUnit` / `aiHouse:QueueProduction` / `aiHouse:Build` / `Engine.QueueUnit`;
- `SmartAI.CAPTURE_BUILD_DEFENSES_NATIVE` (по умолчанию `false`), `SmartAI.productionRequestCounter`, `SmartAI.lastProductionRequest`;
- `SmartAI.resetThreatAssessment`, `SmartAI.updateThreatAssessment`, `SmartAI.THREAT_ASSESSMENT`, `SmartAI.THREAT_COUNTER_DOCTRINE`, `SmartAI.THREAT_UNIT_PROFILES`, `SmartAI.threatRole`, `SmartAI.threatWeight`, `SmartAI.nearestOwnedBuildingDistance2`;
- внешний конфиг (`CFG`) с `pcall(require("smartai_config"))`.

Ключи, которые есть в обеих: `BUILDLAW_GRACE`, `BUILDLAW_SELL_CAP`, `BeliefInspect`, `DIFFICULTY`, `DIFFICULTY_FALLBACK`, `MoveInspect`, `QMARK_WINDOW`, `SURRENDER_ENGINE_CALL`, `StanceInspect`, `Update`, `logAuditHeartbeat`, `logCommand`, `logHouseAuditHeartbeat`, `logTargetEval`, `prov`, `resetProvenance`.

[ФАКТ] Шапка Yuris-Echo-версии сохраняет старый принцип дословно: «CORE PRINCIPLE … No production/spawns (AI.QueueUnit is BLOCKED live; zero SpawnUnit in this file) … Vanilla owns the mass».
[ВЫВОД] Даже самая новая и крупная версия **не** отключает ванильный ИИ: производство добавлено как опциональный, по умолчанию выключенный путь (`CAPTURE_BUILD_DEFENSES_NATIVE=false`), а «замена ИИ» в ней отсутствует. Списков застройки (`BuildOrder`/`BuildStructure`/`PlaceBuilding`) нет и здесь.

## Чего нет ни в одной версии

[ФАКТ] `build_order`, `BuildOrder`, `BuildStructure`, `PlaceBuilding`, `StartProduction`, `FactoryClass`, `aimd`, `AI.ini` — 0 вхождений в 16 извлечённых `main.lua` и 0 коммитов на `git log -S` (см. `searches.md`).

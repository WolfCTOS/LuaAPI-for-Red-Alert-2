# Вывод: есть ли удалённая версия SmartAI с полной заменой ванильного ИИ

## 1. Что именно удалено и когда

[ФАКТ] SmartAI удалён единственным коммитом `a7bb8bf` (2026-11-23 17:29, NiTeMind, «chore: remove mods from tree before api-cleanup»), на ветках `api-cleanup`, `pilot/trigger-tag`, `showcase/cmin`. Удалено 13 файлов `mods/smart_ai/` (8086 удалений), в том числе `main.lua` −5147 строк. В том же коммите удалены ещё 29 файлов других модов (42 файла, 17 344 удаления).
[ФАКТ] Содержимое удалённого `main.lua` байт-в-байт совпадает с версией `5a482b5`/`453769d`/`3767761` (md5 `7853046024f05328f33f23b27a7ead33`).
[ФАКТ] Удаление живёт только на ветке `api-cleanup` и её потомках. На `origin/main` `scripts/mods/smart_ai/` присутствует и содержит версию `89f6e65` (5495 строк, позже `b087b51`).
[ВЫВОД] Ничего «нового» этим коммитом не потеряно: удалена та же версия, что доступна на `origin/main`, а более поздние правки SmartAI (`b087b51`, `89f6e65`) вообще не попали в `api-cleanup` (там история модов обрывается на 5147 строках).

## 2. Есть ли версия, где ИИ полностью заменял ванильный (aimd отключён)

[ФАКТ] `git log --all -S"aimd"` — 0 коммитов; `git log --all -- "*aimd*"` — 0; `git grep -i aimd` по всем ключевым коммитам даёт только подстроку `claimDenied`. `AI.ini`, `disable vanilla`, `BuildOrder`, `BuildStructure`, `PlaceBuilding`, `StartProduction` — тоже 0.
[ФАКТ] Крупнейшая версия (`3767761`/`89f6e65`) в шапке прямо описывает противоположный принцип:
```
-- CORE PRINCIPLE (M2, 2026-09-25 — read before extending this mod):
-- SmartAI does not create the battlefield situation it reacts to.
-- It exploits the battlefield situation created by the existing game AI.
--   * No production/spawns (AI.QueueUnit is BLOCKED live; zero SpawnUnit
--     in this file — verified by grep). We command existing units only.
--   * Vanilla owns the mass (attack waves, demo-truck teams, base building).
```
(`main.lua:6-19` версии `3767761`, те же строки в `89f6e65` и в Yuris-Echo-версии.)
[ФАКТ] Единственное вхождение `replace vanilla` — в документации мода внутри `3767761`; по смыслу это часть той же формулировки «не заменяем ванильный ИИ, а надстраиваемся».
[ВЫВОД] **Нет.** В истории репозитория LuaAPI версии SmartAI с полной заменой ванильного ИИ и отключением `aimd.ini` не существует. Все версии — «командир поверх ванильного ИИ»: приказы существующим юнитам, наблюдение за производством, сдача при потере производственных якорей.

## 3. Код, вызывающий производство/очередь/строительство

[ФАКТ] В 16 извлечённых `main.lua` (все версии LuaAPI) нет ни одного вызова производства: `QueueUnit` встречается ровно один раз — в комментарии `main.lua:12` («AI.QueueUnit is BLOCKED live»). `SpawnUnit`, `FactoryClass`, `StartProduction`, `ProduceUnit`, `PlaceBuilding`, `BuildStructure` — 0 вхождений.
[ФАКТ] Производство фигурирует только как **наблюдение/намерение**:
- `main.lua:292` — «Production anchors for strategic-defeat detection (Phase 1)» — список типов зданий-якорей;
- `main.lua:767` — `queuedWhileSat[house][canonType]` — тип замечен «в производстве» (чтение состояния);
- `main.lua:1841` — сообщение «Strategic defeat: production gone, standing down.»;
- `main.lua:2461` — «Production kind predicate, unchanged» — предикат вида цели.
[ФАКТ] Единственный найденный в проектах код, который **может** поставить юнита в очередь, — вне LuaAPI: `D:\Projects\Yuris-Echo\mods\Smart AI\main.lua:2221-2266`, функция `SmartAI.requestVanillaProduction`. Она всегда создаёт объект-запрос со статусом `BLOCKED_NATIVE_QUEUE_GATE`, и только при `SmartAI.CAPTURE_BUILD_DEFENSES_NATIVE = true` (по умолчанию `false`, задаётся в `smartai_config`) пытается `aiHouse:Produce` / `aiHouse:QueueUnit` / `aiHouse:QueueProduction` / `aiHouse:Build` / `Engine.QueueUnit` под `pcall`. Строительства/размещения зданий нет и там.
[ВЫВОД] Критерий «код, вызывающий производство, постановку в очередь, строительство или размещение зданий» в репозитории LuaAPI **не выполняется ни в одной версии**. Внешняя Yuris-Echo-версия содержит опциональную (выключенную по умолчанию) попытку `QueueUnit`, но не строительство.
[ГИПОТЕЗА] Если пользователь помнит «новую версию с заменённым ИИ», вероятнее всего это либо (а) Yuris-Echo-версия 6344 строк с `requestVanillaProduction` и threat-assessment, либо (б) вообще не SmartAI, а другой мод/сборка, которых в LuaAPI больше нет.

## 4. Проверка «мусора» и соседних папок

[ФАКТ] `git stash list` — пусто. `git tag` — `archive/humvee-mod`, `v0.1.0-alpha`, `v0.3.0`, `v0.3.0-rc1`, `v1.0.0`, `v1.0.0-core`, `v2.0.0`; ни один тег не содержит отдельной SmartAI-версии (все файлы SmartAI появляются после самого раннего тега, проверено через `--contains` — все 17 коммитов лежат на обычных ветках).
[ФАКТ] `git branch -a` — локально: `Yuris-Echo`, `api-cleanup`, `main`, `pilot/trigger-tag` (текущая), `release/0.3.0`, `showcase/cmin`; удалённо: `origin/{main,Yuris-Echo,docs/fsm-principles-migration,docs/semver-alignment,lmm-0.4.1}`.
[ФАКТ] `git fsck --no-reflogs --unreachable` — 11 недостижимых коммитов (2026-09-07 и 2026-10-30) и ~20 блобов/деревьев. Все недостижимые коммиты содержат те же 16 файлов SmartAI; `f3c14c5` («refactor(mods): move mods from scripts/mods to mods») даёт `main.lua` с md5 `7853046024f05328f33f23b27a7ead33` — идентично `5a482b5`. Два недостижимых блоба (`5a814c0…`, `f28d85f…`) содержат фразу «`AI.QueueUnit` requests are accepted but produce zero attributable output» — это документация, не код.
[ВЫВОД] В unreachable-объектах новой версии нет: это дубликаты известных состояний (следы переписанной истории ветки `api-cleanup`/mods-рефакторинга).
[ФАКТ] Другие папки `D:\Projects`: `AI Callcenter`, `BusinessAI`, `English`, `Laptop.uz`, `LuaAPI`, `LuaAPI-recovery-20261020`, `MVP`, `MathMVP`, `MathMVP_backup`, `OpenVortex`, `Qalan`, `Yuris-Echo`.
- `LuaAPI-recovery-20261020` — только `MODDING-NOTES.md`, `TASK-STATE.md`, `command-originals`, `scripts/mods/humvee`; ни `smart_ai`, ни `aimd` (grep по `aimd|QueueUnit|SmartAI` — 0 файлов).
- `Yuris-Echo` — **свой git-репозиторий**, ветка `fix/skirmish-ui-regression`; `mods/Smart AI/` содержит `main.lua` 6344 строки (2026-11-11), `smartai.lua` 744, `smartai_config.lua` 169, `README.md`, `mod.json` (id `Smart AI`, version `0.2.0`, entry `smartai.lua`). Это самая новая и самая крупная найденная реализация; `aimd` в ней тоже нет (только `claimDenied`).
- Остальные папки (`OpenVortex`, `MVP`, `MathMVP*`, `Qalan`, `AI Callcenter`, `BusinessAI`, `English`, `Laptop.uz`) — по именам файлов (`find -iname "*smart*"`, `"*aimd*"`, глубина 4) ничего не найдено.

## 5. Ответ

**Нет.** В репозитории `D:\Projects\LuaAPI` (все ветки, теги, stash, unreachable-объекты) версии SmartAI, где ванильный ИИ полностью заменён и `aimd.ini` отключён, не существует. Удалённый коммитом `a7bb8bf` SmartAI — обычная «командирская» версия (5147 строк, без производства), и она сохранена в `origin/main`; самая полная версия — `89f6e65` (5495 строк), тоже без производства.

### Что искать дальше (без выполнения)
1. `D:\Projects\Yuris-Echo\mods\Smart AI\` — самая свежая реализация (6344 строки, опциональный `QueueUnit`); проверить её историю в её собственном репозитории (`git log --all -S aimd`, `-S BuildOrder`).
2. Игровая папка: `scripts\mods\`, `mods\active_mods.txt`, `mods\` — там могли остаться рабочие копии, не попадавшие в git.
3. Корзина Windows и точки восстановления/бэкапы `%TEMP%`, `OneDrive`/облако — на предмет `main.lua` с `aimd`/`BuildOrder`.
4. Obsidian/заметки — на упоминания «aimd off», «replace vanilla AI», «AI.ini disabled».
5. Другие машины/архивы (`D:\Projects\LuaAPI-recovery-20261020` уже проверен — пусто).

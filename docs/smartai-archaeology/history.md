# История SmartAI в репозитории LuaAPI

## Как считалось

[ФАКТ] Команды: `git log --all --oneline -- "*smart*"` (17 коммитов), `git show --stat <c> -- "*smart*"`, `git branch -a --contains <c>`, `git log --all --oneline --diff-filter=D -- "*smart*"`, `git ls-tree -r --name-only <ref> | grep -i smart`.

[ФАКТ] Файл добавлен один раз: `b180f45` (`--diff-filter=A -- "*smart_ai/main.lua"` даёт только его).
[ФАКТ] Удаление SmartAI: единственный коммит `--diff-filter=D` — `a7bb8bf`.

## Таблица коммитов (хронологически)

| # | Хеш | Дата | Автор | Сообщение | Ветки, содержащие коммит | Файлы SmartAI (изменено строк) | `main.lua`, строк после коммита |
|---|-----|------|-------|-----------|--------------------------|-------------------------------|--------------------------------|
| 1 | `b180f45` | 2026-08-24 19:51 | NiTeMind | feat(ai): pass Gate 9.1 - verified unit movement bindings, tactical flank defense and dynamic AI threat response | Yuris-Echo, api-cleanup, main, pilot/trigger-tag, release/0.3.0, showcase/cmin, origin/{main,Yuris-Echo,docs/*,lmm-0.4.1} | `scripts/mods/smart_ai/main.lua` +76 (создан) | 76 |
| 2 | `9105b06` | 2026-08-25 01:10 | NiTeMind | fix(ui): badge font measurement, resize flicker via WM_ERASEBKGND, remove dead console injector | те же | `mod.json` +8 | 76 |
| 3 | `07e7a90` | 2026-08-31 12:59 | NiTeMind | Milestone 11: CnCNet attach and multiplayer proof of concept | те же | `main.lua` 636 (580+/58−), `mod.json` 2 | 597 |
| 4 | `518a5f7` | 2026-08-31 17:28 | NiTeMind | refactor smart_ai AI probe for spatial candidate selection | те же | `main.lua` 433 (189+/244−) | 543 |
| 5 | `02d3508` | 2026-08-31 17:33 | NiTeMind | Optimize AI probe | те же | `main.lua` 314 (167+/147−) | 563 |
| 6 | `bc77047` | 2026-09-02 00:36 | NiTeMind | feat: unit control slice, launcher UI, showcase mods and AI opponent | те же | `main.lua` 684 (175+/515−), `mod.json` 6 | 223 |
| 7 | `40b2369` | 2026-09-03 13:06 | NiTeMind | feat: prioritize veteran targets in smart AI | те же | `main.lua` 10 (9+/1−) | 231 |
| 8 | `ebf590d` | 2026-09-09 19:23 | NiTeMind | Merge Squad Tactics into Smart AI, harden targeting and translate UI to English | те же | `HOW_TO_USE.txt` +46, `main.lua` 779 (+), `mod.json` 4 | 960 |
| 9 | `ef0ce25` | 2026-09-11 01:07 | NiTeMind | M14.1 live proof (victim-centric v2), freeze fix, launcher CnCNet support | те же | `HOW_TO_USE.txt` 5, `main.lua` 330 (246+/89−) | 1114 |
| 10 | `ef5530a` | 2026-09-22 01:04 | NiTeMind | chore: sync worktree to repo (docs honesty, smart_ai officers, prune dead mods) | те же | `HOW_TO_USE.txt` +108, `main.lua` 1445, `mod.json` 4, + `tools/tmp/smartai_{capture,officer}_test.lua` (275/221) | 481 |
| 11 | `6c527ef` | 2026-09-26 22:42 | NiTeMind | feat: restore C4 defense and add Act diagnostics | те же | `main.lua` 2914 (в основном +), `tools/tmp/smartai_defense_test.lua` +867 | 3077 |
| 12 | `3767761` | 2026-10-03 14:13 | NiTeMind | mods: radiation, smart_ai (HERO/VALOR/readback/Phase-1), bounty_hunter v2.2, double_harvester_deploy (new), dynamic_fow v0.9.25 | все ветки + `origin/main` | `main.lua` 2198 (+), `HOW_TO_USE.txt` 87, `ROADMAP.md` +600, `milestones/*` +2400 (CHANGELOG, M1C, M1, M2, SURRENDER_*), `mod.json` +1 — итого 13 файлов, 5002 вставки | 5147 |
| 13 | `5a482b5` | 2026-10-30 22:23 | NiTeMind | refactor(mods): move mods from scripts/mods to mods | Yuris-Echo, api-cleanup, main, pilot/trigger-tag, release/0.3.0, showcase/cmin, origin/Yuris-Echo | 13 файлов переименованы `scripts/mods/smart_ai/*` → `mods/smart_ai/*`, 0 изменений содержимого | 5147 |
| 14 | `453769d` | 2026-10-30 22:32 | NiTeMind | refactor: rename FSM archive to Yuri's Echo | те же | только docs модуля (`HOW_TO_USE.txt`, `milestones/CHANGELOG.md`, `M1_PROGRESS.md`, `SURRENDER_PHASE2_*`), 10+/10− | 5147 |
| 15 | `b087b51` | 2026-11-03 22:07 | NiTeMind | Optimizing Smart AI | origin/main, origin/docs/* | `scripts/mods/smart_ai/main.lua` 441 (380+/61−) | 5466 |
| 16 | `89f6e65` | 2026-11-03 22:12 | NiTeMind | Fix SmartAI command provenance and audit logging | origin/main, origin/docs/* | `main.lua` 179 (104+/75−) | **5495** (максимум в репозитории) |
| 17 | `a7bb8bf` | 2026-11-23 17:29 | NiTeMind | chore: remove mods from tree before api-cleanup | api-cleanup, pilot/trigger-tag, showcase/cmin | **удалены** 13 файлов `mods/smart_ai/*`: `main.lua` −5147, `ROADMAP.md` −600, `milestones/*` −2669, `HOW_TO_USE.txt` −138, `mod.json` −9; всего в коммите 42 файла, 17344 удаления (удалены и другие моды) | 0 |

## Где SmartAI есть сейчас

[ФАКТ] `git ls-tree`:
- `origin/main` — `scripts/mods/smart_ai/` (13 файлов) на месте, `main.lua` = версия `89f6e65` (5495 строк).
- `api-cleanup` и текущий `HEAD` (`pilot/trigger-tag`) — файлов `mods/smart_ai/*` нет; остались только `tools/tmp/smartai_{capture,defense,officer}_test.lua`.
- Т.е. удаление `a7bb8bf` живёт только на ветке `api-cleanup` и её потомках; в `origin/main` SmartAI не удалён.

[ВЫВОД] «Удалённая новая версия» внутри LuaAPI — это ровно `a7bb8bf`, и он удаляет ту же версию, что лежит в `origin/main` (`89f6e65`, 5147→5495 строк, «command provenance and audit logging»). Никакой отдельной, более новой реализации в этой истории не появляется.

## Размер `main.lua` по версиям (для справки)

76 → 597 → 543 → 563 → **223** → 231 → 960 → 1114 → **481** (prune) → 3077 → 5147 → 5466 → **5495**.
Падения размера — не удаление «версии с заменой ИИ», а рефакторинги/чистки (`bc77047` −515, `ef5530a` общий −1082).

[ГИПОТЕЗА] `ef5530a` («prune dead mods», `main.lua` 1114 → 481) — кандидат на «версию, которую помнят как большую и потерянную»: файл действительно резко похудел на 633 строки. Извлечённая копия: `D:\Temp\smartai-versions\ef0ce25_*.lua` (1114) и `ef5530a_*.lua` (481) — сравнение возможно без git.

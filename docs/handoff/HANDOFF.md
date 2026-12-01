# HANDOFF — LuaAPI, состояние на 2026-12-01

Самодостаточный документ: его достаточно, чтобы продолжить работу без прошлой переписки.
Сначала прочитать `RULES.md`, затем `OPEN-ISSUES.md`, `DECISIONS.md`.

## 1. Цель проекта

[ФАКТ] LuaAPI — нативная x86 DLL с Lua 5.4, инжектится в `gamemd.exe` и отдаёт мододелам
выбранные функции движка Yuri's Revenge (`D:\Projects\LuaAPI\README.md`, строки 43–68).
[ФАКТ] Владелец сформулировал направление: использовать движковые примитивы из YRpp
(`D:\Projects\LuaAPI\third_party\YRpp`, сабмодуль `Phobos-developers/YRpp`) как строительные
блоки для LuaAPI, **не дублируя** Ares и Phobos (`.gitmodules`; `docs/engine-primitives/README.md`,
`docs/luaapi-vs-ares-phobos/README.md`). В документах эта формулировка пофайлово не записана —
она из указаний владельца; в `docs/bindings-plan/README.md` зафиксирован только практический
вывод «топ классов для биндинга».
[ВЫВОД] Практический смысл: расширять Lua-API вызовами уже объявленных в YRpp функций и чтением
полей по смещениям, а не новыми хуками и не повторной реализацией механик Ares/Phobos.

## 2. Карта репозиториев и путей

| Что | Путь | Состояние |
|---|---|---|
| Основной репозиторий | `D:\Projects\LuaAPI` | ветка `feature/yrpp-bindings`; HEAD см. `git log --oneline -5` |
| Ветки локальные | — | `main`, `api-cleanup`, `pilot/trigger-tag`, `showcase/cmin`, `release/0.3.0`, `Yuris-Echo` |
| Ветки remote | — | `origin/main` (владелец SmartAI), `origin/lmm-0.4.1`, `origin/docs/*`, `origin/Yuris-Echo` |
| Сабмодули | `third_party/{YRpp,lua,sol2,spdlog,minhook}` | подключены через `.gitmodules` |
| Лаунчер/мод-проект | `D:\Projects\Yuris-Echo` | ветка `fix/skirmish-ui-regression`, HEAD `9553e47`; свой `LuaAPI.dll`, `mods\Smart AI`, `rulesmd.ini` |
| Проектные .md лаунчера (копия в LuaAPI) | `D:\Projects\LuaAPI\Yuris-Echo\` | не сабмодуль, только документы (`PRINCIPLES.md`, `QUEUEUNIT_GATE.md`, …) |
| Игровая папка | `D:\Games\Red Alert 2 LuaAPI` | `gamemd-spawn.exe`, `gamemd.exe`, `Ares.dll`, `Phobos.dll`, `CnCNet-Spawner.dll`, `Syringe.exe`, `LuaAPI.dll`, `LMM.exe`, `spawn.ini`, `mods\`, `scripts\` |
| Логи игры | `D:\Games\Red Alert 2 LuaAPI\{LuaAPI.log,syringe.log}` и `debug\debug.log` | `debug\snapshot-*` — снимки агента |
| Данные декомпиляции | `D:\Games\RA2 Decomp test` | источник `tools/export_ra2_classes.py` |
| Внерепозиторные копии SmartAI | `D:\Temp\smartai-versions\` | 19 файлов из git-истории |

[ФАКТ] `docs/exe-offset-check/README.md` ссылается на `orig/gamemd.exe`; на 2026-12-01 папки
`orig\` в игровом каталоге нет (`ls -d orig` → нет такого файла). В каталоге лежат
`gamemd.exe` (2009-03-29, 4 813 072 Б) и `gamemd-spawn.exe` (2026-11-28, 4 813 072 Б).
[ФАКТ] Игра запускается через `Syringe.exe` с тремя плагинами и инжектом `LuaAPI.dll` только
через `LMM.exe` (`docs/pilot-trigger-tag/test-run.md`).

## 3. Что сделано

### 3.1 Пилот Tag/Trigger (код в ветке `pilot/trigger-tag`)

[ФАКТ] Файлы: `src/bindings_tag_trigger.cpp`, `include/LuaAPI/bindings_tag_trigger.hpp`,
регистрация в `src/lua_engine.cpp` (`RegisterTagTriggerBindings(L)`, `ClearTagTriggerCache(g_L)`
в `ResetSession`); CMake собирает `src/*.cpp` через `file(GLOB)`
(`docs/pilot-audit/bindings-audit.md`).
[ФАКТ] Демо-мод `pilot_trigger_tag` лежит только в игровой папке
(`D:/Games/Red Alert 2 LuaAPI/mods/pilot_trigger_tag/main.lua`), в репозитории его нет;
`mods/active_mods.txt` в репозитории содержит `LuaAPI_030_Test`, `cmin_probe`,
а в игровой папке — свой файл с пилотным модом.
[ФАКТ] Таблицы `Tag`/`Trigger` с `GetCount`/`GetByIndex`, userdata `LuaAPI.Tag`/`LuaAPI.Trigger`;
методов в Lua 13 + 11, вызовов движка 11 (7 `TagClass`, 4 `TriggerClass`) + чтение полей.
[ФАКТ] Новых `MH_CreateHook` и патчей байтов пилот не добавляет; смещения закреплены
`static_assert` и совпали с JSON (`docs/pilot-trigger-tag/offset-check.md`, `sizeof` 0x38/0x48).
[ФАКТ] Проверено в живой игре 2026-12-01 13:47: `Tag.GetCount()=2`, `Trigger.GetCount()=2`,
поля читаются, `contains=true`, `Enabled=true` (`docs/pilot-trigger-tag/test-run.md`).
[ВЫВОД] Схема «YRpp-вызов/поле → userdata с кэшем и SEH» рабочая и тиражируемая.

### 3.2 JSON со смещениями и генератор

[ФАКТ] `tools/export_ra2_classes.py` читает `data/{layouts,symbols,functions,manifest}.csv` из
`D:\Games\RA2 Decomp test` и пишет JSON: размер класса, базы, поля (offset/type), функции
(адрес, соглашение, файл реализации); по умолчанию сверяет с YRpp и печатает расхождения.
[ФАКТ] `docs/ra2-classes-all.json` — 283 класса, 4716 полей (8454 с унаследованными),
1360 функций; `docs/ra2-classes.json` — только классы, которые использует LuaAPI;
оба сгенерированы 2026-12-01 02:01. В `meta.yrpp_check`: 16 проверок размеров, 2952 проверки
смещений, расхождений 0.
[ФАКТ] Адреса применимы к рабочему exe: `gamemd-spawn.exe` и эталон побайтово равны
(md5 `937b14db32f07ee47e92a8114ebdbdde`), `gamemd.exe` отличается только NoCD-патчем
(40 байт в 13 участках `.text`), `ImageBase=0x400000`, `.reloc` нет
(`docs/exe-offset-check/README.md`).
[ВЫВОД] JSON — основной каталог для следующих биндингов; для полей, которые реально читаются,
всё равно нужен `static_assert`/сверка с YRpp, как в пилоте.

### 3.3 Карты хуков Ares / Phobos / Spawner

[ФАКТ] `docs/ares-hooks/hooks.md` — 1460 записей `.syhks00` Ares 3.0p1 (`Ares.dll`
FileVersion `21.352.1218`), 1457 уникальных адресов, цели `0x004011C0`–`0x007CD8F7`.
[ФАКТ] `docs/phobos-hooks-inventory/hooks.md` — 1109 объявлений Phobos 0.4.0.2, из них 1088
в `.syhks00`; `patches.md` — 153 статических патча (152 в `.patch`), 4 динамических,
58 рантайм-вызовов `Patch::Apply_*`.
[ФАКТ] `docs/hook-overlap/extra-hook-dlls.md` — третий плагин `CnCNet-Spawner.dll`, 342 хука;
`2890 = 1460 + 1088 + 342` в `syringe.log`.
[ФАКТ] Интеропа как API у Ares нет: 1388 экспортов = 1387 имён хуков + `SyringeHandshake`;
Phobos определяет Ares по `OriginalFilename` + секции `.syhks00` + `TimeDateStamp`
(`0x61DAA114` → 3.0p1) и работает по `base + RVA` (`docs/ares-hooks/interop.md`).

## 4. Ветка и коммиты (что уже в истории)

[ФАКТ] `git log --oneline` на `feature/yrpp-bindings`:
`c05ec31` docs(pilot) tighten README · `e9a0ac4` docs(pilot) design/offset/run log ·
`1cf9c14` diag(weapon) живые байты `0x70E1A0` · `77655fe` feat(bindings) read-only Tag/Trigger ·
`65f1fff` fix(api) valid weapon slots · `3546a6e` feat(api) P0 YRpp read-only snapshots ·
`f9a846c` chore Ares/Phobos audit + YRpp binding plan.
[ФАКТ] Рабочее дерево: все документы этапов 2026-12-01 (`docs/ares-hooks/`, `docs/bindings-plan/`,
`docs/engine-primitives/`, `docs/exe-offset-check/`, `docs/hook-overlap/`,
`docs/luaapi-vs-ares-phobos/`, `docs/phobos-hooks-inventory/`, `docs/pilot-audit/`,
`docs/smartai-archaeology/`, `docs/ra2-classes*.json`, `tools/export_ra2_classes.py`) — **untracked**,
не закоммичены (`git status --porcelain`).

## 5. Ключевые факты по безопасности (не перепроверять заново без причины)

[ФАКТ] LuaAPI не Syringe-плагин: `.syhks00` нет, перехваты — MinHook 1.3.4, 5-байтовый `E9`.
[ФАКТ] **7 детуров**: `0x55D360` (MainLoop), `0x734E60` (LoadString), `0x70E1A0`
(GetPrimaryWeapon), `0x73E5E0` (Mission_Harvest), плюс три opt-in в `dynamic_fow_poc.cpp`
(`0x4801F0`, `0x69E7E0`, `0x69E740`, включаются `LUAAPI_DFOW_HOOKS=1`)
(`docs/luaapi-vs-ares-phobos/luaapi-hooks.md`).
[ФАКТ] С Ares пересечений **0**. С Phobos — **2 совпадения точного адреса**: `0x55D360` и
`0x70E1A0`, диапазоны `[адрес, адрес+5)` совпадают; частичных пересечений 0. На `0x55D360`
цепочка подтверждена рантаймом: живые байты `E9 69 01 05 01` (прыжок Phobos), затем
`MH_CreateHook -> MH_OK`, оба хука работают (`docs/luaapi-vs-ares-phobos/overlaps.md`).
[ФАКТ] Syringe разрешает несколько хуков на один адрес, но не проверяет пересечение диапазонов
разных адресов; MinHook поверх хука Syringe сохраняет чужой прыжок в трамплине.
[ФАКТ] У Phobos **26** рантайм-патчей по gamemd (`Patch::Apply_RAW`); **24 из 26** стоят ровно
на адресах хуков Syringe и пишут оригинальные байты (способ выключить чужой хук). Пересечений
с 7 детурами LuaAPI — 0; `0x55D77A`/`0x55D78D` лежат в теле `MainLoop` на +0x41A/+0x42D, вне
5 байт детура (`docs/hook-overlap/runtime-patches-overlap.md`).
[ФАКТ] Порядок: Syringe ставит свои `E9` раньше, LuaAPI ставит MinHook позже (03:18:28.360
против .505); инжектор ждёт плагины `WaitForModules(..., 15000)`
(`docs/hook-overlap/order-of-init.md`).
[ФАКТ] **4 исключённые функции** (внутри тел — хуки Phobos, биндить нельзя):
`TriggerClass::RegisterEvent` `0x007264C0` (хук `0x726577`),
`TriggerTypeClass::GetFlags` `0x007271E0` (`0x7271F9`),
`TriggerTypeClass::HasGlobalSetOrClearedEvent` `0x00727010` (`0x727024`),
`TriggerTypeClass::HasLocalSetOrClearedEvent` `0x00727050` (`0x727064`)
(`docs/bindings-plan/pilot-gaps.md` §1).
[ФАКТ] **Ловушка `TagTypeClass::GetFlags`** (`0x006E61F0`, 38 байт): на `+0x10` делает
`call 0x7271E0`, т.е. вызывает исключённую `TriggerTypeClass::GetFlags`. «Безобидный геттер»
транзитивно тянет код, который правит Phobos (`docs/bindings-plan/pilot-gaps.md` §4).
[ВЫВОД] Проверять надо **достижимость**, а не имя: BFS по прямым `E8`/`E9`/`0F 8x rel32` от
биндируемой функции до исключённых адресов; для пилота — 0 достижений
(11 привязанных функций проверены, `docs/bindings-plan/pilot-gaps.md` §3).
[ГИПОТЕЗА] Косвенные вызовы (`call [reg]`, vtable) и функции без размера в `functions.csv`
(`TeamTypeClass::CanRecruitUnit`, `LoadFromINIList`, `ProcessAllTaskforces`) этой проверкой
не покрыты — для них безопасность не доказана.

## 6. Как собирать и запускать

[ФАКТ] MSVC 2022 (VS 17.14), Win32, Release; в этом окружении CMake — `/d/Soft/CMake/bin/cmake`:
```
cmake -S . -B build            # обязательно после добавления нового .cpp (GLOB)
cmake --build build --config Release
```
Сборка сама копирует `LuaAPI.dll` и `LMM.exe` в игровую папку (`README.md`, строки 642–652;
`docs/pilot-trigger-tag/test-run.md`). Есть `build_release.bat` (в корне на 2026-12-01 не найден —
`ls *.bat` пуст; в `README.md` он указан).
[ФАКТ] Запуск (владелец, через LMM):
```
Syringe.exe -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG
LMM.exe --attach=gamemd-spawn.exe
```
[ФАКТ] Внешний самодельный инжектор (CreateRemoteThread + LoadLibraryW) роняет игру
(`0xC0000005`) с любой сборкой DLL, включая эталонную, — использовать только `LMM.exe --attach`.
[ФАКТ] Признак успеха в `LuaAPI.log`: `LuaAPI bootstrap thread started`, список модулей с базами,
`MainLoop hook fired!`, `Lua engine initialized on game thread, script executed`.

## 7. Документы `docs\*` (по одной строке)

| Путь | О чём |
|---|---|
| `docs/ares-hooks/` | 1460 хуков Ares, отсутствие прямых патчей, механика интеропа Ares↔Phobos |
| `docs/phobos-hooks-inventory/` | 1109 объявлений хуков и 153 патча Phobos 0.4.0.2, сверка с DLL |
| `docs/luaapi-vs-ares-phobos/` | 7 детуров LuaAPI, 2 совпадения с Phobos, поведение Syringe |
| `docs/hook-overlap/` | состав 2890 хуков, 26 рантайм-патчей Phobos, порядок инициализации |
| `docs/engine-primitives/` | 56 функций Tag/TagType/Trigger/TriggerType: 52 свободны, 4 с хуком внутри |
| `docs/exe-offset-check/` | применимость адресов JSON к рабочему `gamemd-spawn.exe` |
| `docs/bindings-plan/` | 283 класса, 271 без биндингов, топ-10, план по топ-3, транзитивные проверки |
| `docs/pilot-trigger-tag/` | дизайн, сверка смещений и лог живого запуска пилота Tag/Trigger |
| `docs/pilot-audit/` | аудит пилота, краш `Ares.dll+0x78457`, изменения файлов игры |
| `docs/smartai-archaeology/` | поиск «версии SmartAI с полной заменой ИИ»: не найдена |
| `docs/ra2-classes.json`, `docs/ra2-classes-all.json` | каталог классов/функций/смещений (см. §3.2) |
| `docs/AGENTS.md`, `docs/FRAMEWORK.md`, `docs/ENGINEERING_LESSONS.md` | старые проектные документы LuaAPI (до 2026-12-01) |
| `docs/decisions/SUPPLY_TANK_AMMO_GATE1_PLAN.md` | план/статус мода Supply Tank (сентябрь 2026) |

## 8. Куда двигаться дальше

[ФАКТ] `docs/bindings-plan/README.md` предлагает топ-10 и топ-3 (`TagTypeClass`,
`TriggerTypeClass`, `TeamTypeClass`); `docs/bindings-plan/top3-plan.md` расписывает, что можно
биндить. Решения владельца по этому списку нет (`DECISIONS.md`).
[ВЫВОД] Ближайшая работа — не новые хуки, а доведение биндингов YRpp по схеме пилота:
выбор класса (решает владелец) → сверка полей с YRpp/JSON → только геттеры и предикаты →
проверка достижимости до 4 исключённых → сборка → прогон в игре владельцем.
[ФАКТ] Незакрытые вопросы и известные расхождения — `OPEN-ISSUES.md`.

## 9. Что не проверено в этом пакете

- Содержимое `docs/AGENTS.md`, `docs/FRAMEWORK.md`, `docs/ENGINEERING_LESSONS.md` не
  перечитывалось; строки о них — по названиям и датам файлов.
- `build_release.bat` в корне отсутствует, поэтому точный состав скрипта не зафиксирован.
- Копии SmartAI в `D:\Temp\smartai-versions\` не перепроверялись в этом этапе.
- Игра не запускалась; всё про рантайм — из логов 2026-12-01, записанных ранее.

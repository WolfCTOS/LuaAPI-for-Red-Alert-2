# Отчёт 2: git-история Yuris-Echo, игровые папки, корзина

[ФАКТ] Режим: только чтение. Использованы `git log/show/grep/branch/stash/fsck` в `D:\Projects\Yuris-Echo`, `find/ls/wc/grep/strings/date` по `D:\Projects`, `D:\Games`, `D:\$RECYCLE.BIN`, `C:\$Recycle.Bin`. Файлы, ветки и игра не менялись, коммитов не делалось. Рабочее дерево Yuris-Echo чистое (`git status --porcelain` пуст).

---

## 1. Репозиторий Yuris-Echo

### 1.1 Коммиты, затрагивающие SmartAI

[ФАКТ] `git log --all --oneline -- "*mart*"` — ровно три коммита:

| Коммит | Дата | Сообщение | Что изменено (файлы SmartAI) |
|---|---|---|---|
| `4865717` | 2026-10-31 | Added veterancy bar. | добавлены `mods/Smart AI/main.lua` (36 строк), `smartai.lua` (744), `README.md` (70), `mod.json` (19) — 870 вставок |
| `e00042b` | 2026-11-11 | Smart AI: add config module, wire presets/types, add order priority arbitration | `main.lua` +6338/−29 (36 → **6344** строки), добавлен `smartai_config.lua` (169) |
| `e2ca75c` | 2026-11-11 | chore: add .gitattributes, tighten .gitignore, drop unused files, fix stray CR | `README.md` 6 строк; **удалены** `insert_observability.py` (−110) и `run_static_check.sh` (−9) |

[ФАКТ] `e00042b` содержится в `origin/main` (и в текущей ветке `fix/skirmish-ui-regression`); `origin/main` HEAD — `e7e42c6` (2026-11-28).
[ФАКТ] `git log --all --oneline --diff-filter=D -- "*mart*"` даёт только `e2ca75c`, и он удалил `.py`/`.sh`, а не Lua-файлы. Ни один `*.lua` SmartAI в Yuris-Echo не удалялся.

### 1.2 `smartai.lua` (744 строки)

[ФАКТ] Единственный коммит — `4865717` (2026-10-31), добавление 745 строк. Это одновременно первый и последний коммит файла; после него файл не менялся и не удалялся. Содержимое: 744 строки, отдельная «простая» реализация (README: приказы `Attack`, кредиты, артиллерия).

### 1.3 `main.lua`

[ФАКТ] Первый коммит — `4865717` (2026-10-31, файл 36 строк — заглушка). Последний — `e00042b` (2026-11-11, 6344 строки). Удалений нет.
[ВЫВОД] Вся «большая» версия SmartAI (6344 строки) появилась одним коммитом `e00042b` 2026-11-11 и больше не менялась. Предыдущая ступень — 36-строчная заглушка, т.е. в этом репозитории нет истории постепенного роста, как в LuaAPI.

### 1.4 Поиск по содержимому (`-S`)

| Строка | Коммиты | Что это на самом деле |
|---|---|---|
| `aimd` | **ни одного** | [ФАКТ] `aimd` в репозитории Yuris-Echo нет: ни в истории, ни в файлах. `git log --all -- "*aimd*"` — пусто. |
| `QueueUnit` | `4865717`, `e00042b` | [ФАКТ] В `4865717` — только бинарный `LuaAPI.dll`. В `e00042b` — реальный Lua: `main.lua:1975` «gate says AI.QueueUnit is not cleared for live use. Do not call it here», `:2218` «deliberately does NOT invoke AI.QueueUnit», `:2240-2247` — опциональные вызовы `aiHouse:QueueUnit` / `Engine.QueueUnit` внутри `requestVanillaProduction`. |
| `BuildStructure` | **ни одного** | [ФАКТ] Нет. |
| `PlaceBuilding` | `47f01b8`, `e2ca75c` | [ФАКТ] Не Lua: `rulesmd.ini` — имя звука (`BuildingSlam=PlaceBuilding`, `DeploySound=PlaceBuilding`). `47f01b8` (Initial commit) добавил `Asolated/rulesmd.ini`, `e2ca75c` удалил его (−31371). В корневом `rulesmd.ini` эти строки остались (695, 707, 7164, 8056, 9096). |
| `FactoryClass` | `4865717`, `6f82fce` | [ФАКТ] Только бинарники: `4865717:Ares.dll` и `4865717:Phobos.dll`; `6f82fce` («Stop distributing Ares/Phobos in repo») удалил их — в Lua-коде `FactoryClass` нет. |
| `requestVanillaProduction` | `e00042b` | [ФАКТ] Функция добавлена в `e00042b` (`main.lua:2221`), в `4865717` её нет. |

### 1.5 Прочее состояние репозитория

[ФАКТ] `git stash list` — пусто. Ветки: локально `fix/skirmish-ui-regression` (текущая), `main`; удалённо `origin/{HEAD→main, main, fix/skirmish-ui-regression, chore/repo-hygiene}`.
[ФАКТ] `git fsck --no-reflogs --unreachable` — только 5 недостижимых блобов, ни одного недостижимого коммита/дерева.
[ВЫВОД] В Yuris-Echo нет скрытой или потерянной ветки SmartAI: `main.lua` один, он же самый новый (2026-11-11), и он в `origin/main`.

---

## 2. Игровые папки

[ФАКТ] `D:\Games\Red Alert 2 LuaAPI`:
- `mods/pilot_trigger_tag/main.lua` — 2026-12-01 13:47, 2966 байт, **75 строк** (пилот Tag/Trigger, `Tag.GetCount()`/`Trigger.GetCount()`);
- `mods/active_mods.txt` — 67 байт, 2026-12-01 13:51, активных модов нет (только заголовок-комментарий);
- `scripts/init.lua` — 9153 байт, 2026-12-01 13:17;
- `scripts/framework/*.lua` — 9 файлов, все 2026-12-01 13:17: `combat_state.lua` 20514, `tactical.lua` 20000, `force_group.lua` 15737, `task.lua` 10356, `unit_controller.lua` 9037, `query.lua` 8374, `util.lua` 5960, `event_bus.lua` 5206, `persist.lua` 4213, `timer.lua` 4799;
- `smart*.lua` — **нет**; `main.lua` в `scripts\` — **нет** (только `init.lua`); папки `mods\smart_ai` — **нет**.

[ФАКТ] `D:\Games\Red Alert 2` (ванильная копия): `*.lua` — **0 файлов**; есть только `mods/active_mods.txt` (67 байт, 2026-11-29) с тем же пустым содержимым; `scripts\` отсутствует.

[ФАКТ] `D:\Games\OpenRA2`: `smart*.lua` — нет; `main.lua` — нет (проект на C#: `Resources/`, `Tools/Map Editor/`, `placement.json`).

[ФАКТ] `aimd*.ini`, `aimd*.bak`, `*.off`, `*.disabled`, `*.old` — **ни одного файла** ни в одной из трёх папок; `find /d/Games -iname "aimd*"` — пусто по всему `D:\Games`.

[ВЫВОД] В игровых папках нет ни SmartAI, ни `aimd.ini` вообще (ни оригинального, ни переименованного/отключённого). Установленная сборка сейчас содержит только пилотный мод и `scripts/framework`.

---

## 3. Поиск по содержимому в `D:\Projects` и `D:\Games`

[ФАКТ] Искались строки `aimd`, `BuildStructure`, `PlaceBuilding`, `StartProduction` в `*.lua, *.ini, *.txt, *.md, *.json` (исключены `.git`, `build`, `node_modules`).

### `D:\Projects` — 9 файлов
| Файл | Что за совпадение |
|---|---|
| `LuaAPI/docs/ra2-classes-all.json`, `ra2-classes.json` | имена движковых функций/классов (`BuildStructure`, `PlaceBuilding`, `StartProduction`) из дампа `gamemd.exe` |
| `LuaAPI/docs/smartai-archaeology/{README,diff-summary,report,searches}.md` | мои же отчёты предыдущего этапа |
| `LuaAPI/tools/tmp/smartai_defense_test.lua` | тестовый harness, упоминает `QueueUnit`/`Production` |
| `Yuris-Echo/mods/Smart AI/main.lua` | `claimDenied` (подстрока «aimd») + `QueueUnit` в комментариях и в `requestVanillaProduction` |
| `Yuris-Echo/rulesmd.ini` | `PlaceBuilding` — имя звука (`BuildingSlam`, `DeploySound`) |

### `D:\Games` — совпадения только в документации и данных движка
| Файл | Что за совпадение |
|---|---|
| `OpenRA2/placement.json`, `stubs/data_placed.json` | дампы символов движка (`BuildStructure`/`PlaceBuilding` как имена функций) |
| `OpenRA2/Resources/Translations/{ru,de}/Translation.ini`, `Tools/Map Editor/WAE/.../Translation*.ini` | подпись хоткея «Поставить здание» / `PlaceBuilding` |
| `OpenRA2/Tools/Map Editor/FA2SP/FAData.ini:140` | **единственное упоминание aimd**: комментарий `; AIYR=aimd.ini` (конфиг редактора карт, перечень ini-файлов) |
| `Red Alert 2 LuaAPI/VERA/.../ANALYSIS.md`, `docs/modding.md`, `docs/ini-roots.md` | `aimd.ini` как штатный ini-файл движка («AI definitions, extended by the map») |

[ВЫВОД] Ни одного Lua-мода, который вызывает производство/строительство, при поиске по содержимому не найдено. Все совпадения `BuildStructure`/`PlaceBuilding`/`StartProduction` — это имена движковых функций в дампах и документации либо имена звуков/хоткеев в ini. Единственный `aimd` в игровых папках — комментарий в конфиге редактора карт.

---

## 4. Корзина Windows

[ФАКТ] `D:\$RECYCLE.BIN` — 26 файлов, из них 6 `$I*` (метаданные) за последние 60 дней. Декодированные (`strings -el`) исходные пути: `D:\Obsidian\Life\FSM\RA2 FSM.base`, `D:\Obsidian\Life\1.canvas`, `D:\Obsidian\Life\FSM`, `D:\Obsidian\Life\.canvas`, `D:\Obsidian\Life\`, `D:\Obsidian\Life\_KOPIYA_V_AI_Obsidian.md`. Файлов `*.lua`/`*.ini` — **нет** (только системный `desktop.ini` от 2026-08-08).

[ФАКТ] `C:\$Recycle.Bin` — 200 файлов, из них 97 `$I*` за последние 60 дней. Все декодированные пути ведут в `C:\Users\cynet\Downloads\...` и `C:\Users\cynet\AppData\Roaming\utorrent\...`: архивы `.zip`/`.rar`, торрент-файлы, ассеты и бандлы игр/приложений (`.assets`, `.bundle`, `.resS`, `.resource`), один `.md`, один `.txt`. Поиск по всем декодированным именам на `*.lua`, `*.ini`, `smart`, `aimd` — **0 совпадений**.

[ФАКТ] Поиск по именам `*smart*` и `*aimd*` в обеих корзинах — пусто.

[ВЫВОД] В корзине нет ни одного Lua- или ini-файла SmartAI/aimd за последние 60 дней (и вообще нет `.lua`/`.ini`, кроме системного `desktop.ini`). Удалённые элементы — заметки Obsidian и загрузки/торренты, к RA2-моддингу не относятся.

---

## 5. Вывод по вопросу

[ВЫВОД] **Нет.** Версии, где производство или строительство делалось из Lua при отключённом `aimd.ini`, не найдено нигде: ни в истории LuaAPI, ни в истории Yuris-Echo, ни в игровых папках, ни в корзине.

[ФАКТ] Максимальное приближение к «производству из Lua», которое существует физически:
- `D:\Projects\Yuris-Echo\mods\Smart AI\main.lua:2221` — `SmartAI.requestVanillaProduction`, добавлена `e00042b` (2026-11-11). Она создаёт объект-запрос и **по умолчанию ничего не вызывает** (`SmartAI.CAPTURE_BUILD_DEFENSES_NATIVE = false`); при включении пробует `aiHouse:Produce` / `aiHouse:QueueUnit` / `aiHouse:QueueProduction` / `aiHouse:Build` / `Engine.QueueUnit` под `pcall`.
- Комментарий в том же файле (`:1975`, `:2218`): «AI.QueueUnit is not cleared for live use. Do not call it here» / «deliberately does NOT invoke AI.QueueUnit».
- Строительства/размещения зданий (`BuildStructure`, `PlaceBuilding`, `StartProduction`, `BuildOrder`) нет ни в одной версии — ни в Lua, ни в конфиге.
- `aimd` отсутствует в обоих репозиториях; `aimd.ini` отсутствует на диске в `D:\Games`; единственное упоминание — комментарий `; AIYR=aimd.ini` в `FAData.ini` редактора карт FA2SP.

[ГИПОТЕЗА] Пользователь помнит Yuris-Echo-версию (`e00042b`, 6344 строки) с `requestVanillaProduction` и/или `smartai.lua`, но «отключение aimd» в ней не реализовано — максимум, что есть, это выключенный по умолчанию флаг, разрешающий попытку `QueueUnit`.

[ГИПОТЕЗА] «Полная замена ИИ» могла существовать как локальный черновик, не попадавший ни в один git: в обеих корзинах за 60 дней Lua/ini-файлов нет, т.е. если черновик и удалялся, то либо раньше 60 дней, либо минуя корзину (Shift+Delete, очистка), либо на другой машине/диске.

### Что искать дальше (без выполнения)
1. `D:\Obsidian\Life\` (в корзине найдены `FSM.base`, `_KOPIYA_V_AI_Obsidian.md`) — заметки по ИИ и FSM могут содержать описание «версии с aimd off».
2. Полное содержимое игровых дисков и бэкапов (`D:\Games\...\Backup`, `D:\Projects\LuaAPI-recovery-20261020` уже проверен — пусто).
3. Облачные бэкапы/OneDrive, точки восстановления Windows, история файлов — за пределами 60 дней корзины.
4. Другой компьютер/ноутбук, где мог остаться рабочий `mods\smart_ai`.

---

## Что не удалось проверить
- Содержимое `D:\$RECYCLE.BIN`/`C:\$Recycle.Bin` глубже метаданных: часть `$R*`-файлов — контейнеры/архивы, внутрь не заглядывал (среди имён нет ни `.lua`, ни `.ini`).
- Файлы старше 60 дней в корзине и всё, что удалено мимо корзины (Shift+Delete, `Remove-Item`, очистка) — восстановлению через корзину не подлежит и не проверялось.
- Облачные хранилища, OneDrive, точки восстановления, история файлов, другие машины — не сканировались.
- Запуск любой версии SmartAI в игре — запрещён условиями задачи, поведение `requestVanillaProduction` живьём не проверялось.
- Содержимое `D:\Games\Red Alert 2 LuaAPI\Backup` и прочих подпапок игры на предмет старых копий модов — не индексировалось (проверялись только имена `smart*`/`aimd*`/`*.lua` в `scripts\`/`mods\`).

# baseline-run.md — контрольный запуск без LuaAPI

## 1. Что и как запускалось

[ФАКТ] Команда (из корня `D:\Games\Red Alert 2 LuaAPI`, Git Bash):

```
./Syringe.exe -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG
```

[ФАКТ] В прогоне **не** участвовали: `LuaAPI.dll` (инжект `LMM.exe` не выполнялся), Lua-мод
(`mods/active_mods.txt` пуст), сам `LMM.exe`. Загружены только три DLL: `Ares.dll`, `Phobos.dll`,
`CnCNet-Spawner.dll`.

[ФАКТ] Условия совпадают с пилотом: та же карта (`spawn.ini`: `UIMapName=[2] Barrel`,
`AIPlayers=1`, `ShortGame=Yes`, `Credits=10000`), те же `spawn.ini`/`ra2md.ini`, тот же каталог,
тот же Syringe (`SyringeEx 0.1.0.4`, `Done (2890 hooks added)`).

## 2. Результат

[ФАКТ] `syringe.log` этого прогона:

```
[14:18:40:651] WinMain: SyringeDebugger::Run("-SPAWN");
[14:18:40:694] FindDLLs: Done (2890 hooks added).
[14:18:42:318] Exception (Code: 0x406D1388 at 0x773AD444)!   <- имя потока, штатно
[14:18:49:346] Exception (Code: 0x406D1388 at 0x773AD444)!   <- имя потока, штатно
[14:20:38:577] Exception (Code: 0xC00000FD at 0x777B5CD0)!   <- stack overflow
[14:20:38:592] Exception (Code: 0xC0000005 at 0x70328457)!   <- AV
[14:20:38:592] Exception (Code: 0xC0000005 at 0x70328457)!   <- AV
[14:20:39:025] Run: Done with exit code C0000005 (3221225477)
```

[ФАКТ] `0x70328457` при базе `Ares.dll 0x702B0000` даёт ровно `Ares.dll+0x78457` — тот же адрес,
что и в пилоте (`0x70338457` при базе `0x702C0000`). База `0x702B0000` — вычислена обратным
вычитанием, модульного лога в этом прогоне нет (его пишет только LuaAPI).

[ВЫВОД] Краш **воспроизводится без LuaAPI.dll и без Lua-мода**: те же два кода исключений, тот же
конечный адрес в Ares, тот же код выхода `0xC0000005`.

[ВЫВОД] Падение не зависит ни от LuaAPI, ни от пилотных биндингов `TagClass`/`TriggerClass`.
Оно зависит только от связки «Syringe + Ares + Phobos + CnCNet-Spawner + спавн-матч».

[ФАКТ] Время до падения: пилот с LuaAPI — ~4 мс после первого тика `MainLoop` (~7.5 с от старта),
без LuaAPI — 1 мин 58 с от старта. То есть падение не привязано к фиксированному кадру.

[ФАКТ] Дамп WER за этот прогон не появился (`%LOCALAPPDATA%\CrashDumps` не изменился); новый
каталог `debug\snapshot-20261201-142038` с пустым `except.txt` создан и после анализа удалён.

## 3. Чем способ запуска агента отличается от штатного лаунчера

[ФАКТ] Штатный запуск — `Yuri's Echo.exe` / `YurisEcho.dll`. Его лог
(`launcher.log`, 2026-11-30 03:18:28) фиксирует:

```
[STEP] launch: game executable = gamemd-spawn.exe
[STEP] launch: syringe argv = -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG
[STEP] launch: exec Syringe.exe -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG
[STEP] inject: waiting for gamemd-spawn.exe (timeout 30000 ms), dll = D:\Games\Red Alert 2 LuaAPI\LuaAPI.dll
[STEP] inject: gamemd-spawn.exe found, pid=17168
[STEP] inject: LuaAPI.dll loaded
[STEP] watch: gamemd-spawn.exe survived the mission load (+8192 ms)
```

| параметр | лаунчер | контрольный прогон агента |
|---|---|---|
| исполняемый файл | `gamemd-spawn.exe` | `gamemd-spawn.exe` |
| загрузчик | `Syringe.exe` | `Syringe.exe` |
| `-i=` список | `Ares.dll`, `Phobos.dll`, `CnCNet-Spawner.dll` | те же три |
| argv | `--args=-SPAWN -LOG` | `--args=-SPAWN -LOG` |
| рабочая папка | корень игры | корень игры |
| карта / режим | `Barrel.mmx` (`spawnmap.ini`, `[2] Barrel`), 1 AI | те же файлы, не менялись |
| `spawn.ini` | генерирует лаунчер | взят готовый от 30.11 03:18 |
| `ra2md.ini` | правит (`GameSpeed`, скорость) | не менялся |
| инжект `LuaAPI.dll` | да, `LMM.exe`-механизм после старта `gamemd-spawn.exe` | **нет** (это и было целью) |
| окно/`watch` | окно лаунчера, «survived the mission load» | нет |

[ВЫВОД] Различий в способе запуска по существу нет: argv, cwd, файлы карты и конфиги совпадают.
Единственное отличие контрольного прогона — отсутствие инжекта `LuaAPI.dll`, и именно оно не
помогло. Значит, гипотеза «краш от способа запуска агента» не подтверждается: штатный лаунчер
запускает игру точно так же.

[ФАКТ] Флаг `-LOG` для Syringe бесполезен: `Unknown flag "-LOG", skipping.` — он уходит в
аргументы уже запускаемой игры (`gamemd-spawn.exe -SPAWN`), а не в Syringe.

## 4. Состояние файлов после прогона

[ФАКТ] Прогон изменил только `syringe.log`. Его содержимое выписано в разделе 2 выше, затем
исходный `syringe.log` восстановлен из копии (md5 `b131b2fad36ee8cbc3db84357f539190`, mtime 01.12 13:47:40). Добавленный прогоном
каталог `debug\snapshot-20261201-142038` удалён. `LuaAPI.dll`, `LMM.exe`, `ra2md.ini`,
`spawn.ini`, `LuaAPI.log` не изменились (сверка списка mtime до/после). Временные копии в
`%TEMP%` удалены после аудита.

## Что не удалось проверить

- Стек падения: дампа нет, отладчика в системе нет (см. `crash-analysis.md`).
- Запуск без Ares/Phobos (только `CnCNet-Spawner.dll`) — менял бы конфиг стенда, не выполнялось.
- Не проверялось, падает ли так же обычный скирмиш через меню игры (`-CD`-путь из
  `launcher_config.json`, где в `SyringeArgs` указан `LuaAPI.dll`).

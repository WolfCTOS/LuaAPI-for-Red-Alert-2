# test-run.md — сборка и запуск в игре

## Сборка

[ФАКТ] Ветка `pilot/trigger-tag`, MSVC 2022 (VS 17.14), Win32, Release:

```
/d/Soft/CMake/bin/cmake -S . -B build      # нужен после добавления нового .cpp (GLOB)
/d/Soft/CMake/bin/cmake --build build --config Release
  LuaAPI.vcxproj -> D:\Projects\LuaAPI\build\Release\LuaAPI.dll
  Copying Lua scripts to output directory / Deploying LuaAPI to game directory
```

[ФАКТ] Первая сборка после добавления `src/bindings_tag_trigger.cpp` упала
`LNK2019` — новый файл не попал в `vcxproj` (GLOB без `CONFIGURE_DEPENDS`); лечится
повторным `cmake -S . -B build`. Вторая ошибка компиляции — C2027
(`TriggerTypeClass` неполный): добавлен явный `#include <TriggerTypeClass.h>`.
Обе правки — в репозитории, сборка после них чистая.

## Запуск

[ФАКТ] Игра: `D:\Games\Red Alert 2 LuaAPI`, `gamemd-spawn.exe`, Syringe с
`Ares.dll` + `Phobos.dll` + `CnCNet-Spawner.dll`, `spawn.ini` (UIMapName `[2] Barrel`,
AIPlayers=1), карта содержит секцию `[Tags]`.

[ФАКТ] Инжект `LuaAPI.dll` сделан штатным путём проекта — загрузчиком:

```
Syringe.exe -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG
LMM.exe --attach=gamemd-spawn.exe        # ждёт Ares/Phobos и инжектит LuaAPI.dll
```

[ФАКТ] Внешний самодельный инжектор (CreateRemoteThread + LoadLibraryW) роняет игру
(`0xC0000005`) — причём с **любой** сборкой `LuaAPI.dll`, включая эталонный
`LuaAPI.game-backup-20261127.dll`; поэтому использован только `LMM.exe --attach`.

[ФАКТ] Пилотный мод `mods/pilot_trigger_tag/main.lua` (id добавлен в
`mods/active_mods.txt`) вызывает биндинги в момент загрузки мода.

## Фрагменты LuaAPI.log (13:47:3x)

```
[13:47:35.397] [info] LuaAPI bootstrap thread started
[13:47:35.508] [info] module Ares.dll   base=0x702C0000 size=0xDB000 end=0x7039B000
[13:47:35.707] [info] [WeaponOverride] live bytes at 0x70E1A0: E9 2E 95 E6 00 FF 90 84 (vanilla 56 8B F1 8B 06)
[13:47:39.627] [info] [WeaponOverride] GetPrimaryWeapon hook fired! (first execution)
[13:47:40.219] [info] MainLoop hook fired! (first execution)
[13:47:40.222] [script] [pilot] load: Tag.GetCount()=2 Trigger.GetCount()=2
[13:47:40.222] [script] [pilot] tag0 type=08C0015C inst=0 destroyed=false executing=false
                       coords=0,0 crossV=false crossH=false zone=false allowWin=false only=true replace=false
[13:47:40.222] [script] [pilot] tag0.firstTrigger type=08C00DAC enabled=true destroyed=false
                       occured=0x0 timer=0 contains=true
[13:47:40.222] [script] [pilot] trigger0 type=08C00DAC enabled=true destroyed=false
                       occured=0x0 timer=0 house=nil crossV=false crossH=false zone=false allowWin=false
[13:47:40.223] [script] [LuaAPI] [+] Mod active: 'pilot_trigger_tag'
[13:47:40.223] [info] Lua engine initialized on game thread, script executed
```

[ВЫВОД] Биндинги доходят до движка: массивы читаются (`Tag`=2, `Trigger`=2 на карте
Barrel), поля тега/триггера возвращают осмысленные значения (`type` — это ID типа из
карты, `contains=true` для `FirstTrigger`, `Enabled=true`, `occured=0x0`),
`GetHouse()` для map-триггера вернул `nil` (владельца нет).

[ФАКТ] Диагностика `0x70E1A0`: живые байты — `E9 2E 95 E6 00 FF 90 84`, т.е. вместо
ванильного `56 8B F1 8B 06` уже стоит `jmp` (Phobos/Syringe), и наш детур сработал
(`hook fired!`). Поведение хука не менялось — только две строки лога.

## Что случилось после скрипта

[ФАКТ] Через ~0.03 с после `script executed` игра падает:

```
[13:47:40:224] SyringeDebugger::HandleException: Exception (Code: 0xC00000FD at 0x777726E6)!
[13:47:40:229] SyringeDebugger::HandleException: Exception (Code: 0xC0000005 at 0x70338457)!
[13:47:40:229] SyringeDebugger::Run: Done with exit code C0000005
```

`0xC00000FD` — stack overflow; следом AV по адресу `0x70338457` = `Ares.dll+0x78457`.

[ФАКТ] Контрольные прогоны:

1. без мода (пустой `active_mods.txt`) — тот же краш по тому же смещению в Ares;
2. эталонный `LuaAPI.game-backup-20261127.dll` (сборка до пилота) — тот же краш.

[ВЫВОД] Падение не связано с биндингами Tag/Trigger и не связано с моими коммитами:
оно воспроизводится на эталонной DLL без Lua-мода. Это состояние стенда
(Ares + текущий `spawn.ini`), а не пилота; дамп биндингов успевает записаться в лог до падения.

[ГИПОТЕЗА] Stack overflow может быть следствием конкретной сборки Ares/Phobos или
автоспавна матча без валидного сценария; для проверки нужен прогон на стенде, где
матч живёт дольше (например, запуск через GUI-загрузчик с обычной скирмиш-настройкой).

## Не удалось проверить

- Тики с биндингами (`Update` каждого кадра) — игра падает раньше первого кадра после
  загрузки мода.
- `Trigger:GetHouse()` на триггере с владельцем и `GetTimerRemaining()` на идущем
  таймере (на этой карте таймер = 0).
- Поведение `ShouldReplace()`, `IsOnlyInstanceOfType()` на тегах с несколькими
  владельцами (на карте один тег/триггер на объект).

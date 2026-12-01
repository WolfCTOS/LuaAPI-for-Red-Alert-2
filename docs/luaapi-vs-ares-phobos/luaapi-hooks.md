# Хуки и патчи LuaAPI

[ФАКТ] LuaAPI — **не** Syringe-плагин. В `LuaAPI.dll` нет секции `.syhks00`
(секции: `.text`, `.rdata`, `.data`, `.fptable`, `.rsrc`, `.reloc`), и игра не запускает его
через Syringe: `syringe.log` показывает только `-i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll`.
Перехваты ставятся позже, в рантайме, своим инжектором (`injector_log.txt`) через **MinHook**.

[ФАКТ] Механизм MinHook (из `third_party/minhook`, версия 1.3.4): в начало целевой функции
пишется `E9 <rel32>` (5 байт, `hook.c`), а «оригинал» — это трамплин, куда скопированы **целые
инструкции** пролога, пока их суммарная длина не станет ≥ 5 байт (`trampoline.c`,
`if (oldPos >= sizeof(JMP_REL))`), с переносом относительных переходов.
Поэтому длина реально перезаписанного блока — от 5 до 8 байт, а не всегда 5.

[ФАКТ] Значения «перезаписано байт» в таблице ниже получены дизассемблированием
`gamemd.exe` по адресу хука (capstone) и суммированием длин целых инструкций до ≥ 5 —
это ровно то, что сделает MinHook. Для `0x55D360` расчёт подтверждён рантаймом: в логе
сигнатура до хука была `[A0 A0 E9 A8 00 81 EC B4]`, и именно `5 + 3` байта.

## Хуки в текущем `src\`

| # | файл:строка | что перехватывается | адрес | перезаписано | первые инструкции | условие установки | статус в рантайме |
|---|---|---|---|---|---|---|---|
| 1 | `lua_engine.cpp:979` | `ScenarioClass::Update` (`MainLoop`) | `0x0055D360` | 5 | `mov al,[0xA8E9A0]` | всегда; сигнатура — только лог | `MH_OK`, enabled, «hook fired» |
| 2 | `lua_engine.cpp:1028` | `StringTable::LoadString` | `0x00734E60` | 6 | `push ebx; push esi; mov esi,edx; mov ebx,ecx` | всегда; сигнатура — только лог | `MH_OK`, enabled |
| 3 | `weapon_override.cpp:249` | `0x0070E1A0` (LuaAPI зовёт его `GetPrimaryWeapon`) | `0x0070E1A0` | 5 | `push esi; mov esi,ecx; mov eax,[esi]` | всегда; сигнатуры нет | `MH_OK`, enabled |
| 4 | `harvester_return.cpp:183` | `Mission_Harvest` | `0x0073E5E0` | 5 | `sub esp,0x54; push ebx; push ebp` | сигнатура **блокирующая** (8 байт) | в задеплоенном DLL не вызывался |
| 5 | `dynamic_fow_poc.cpp:2032` | `DrawFog` | `0x004801F0` | 5 | `push ebx; push ebp; push esi; mov esi,ecx` | `LUAAPI_DFOW_HOOKS=1` | skipped (`hooks SKIPPED`) |
| 6 | `dynamic_fow_poc.cpp:2049` | frame resolver | `0x0069E7E0` | 5 | `call 0x69E580` | тот же env-флаг | skipped |
| 7 | `dynamic_fow_poc.cpp:2071` | pixel resolver | `0x0069E740` | 6 | `sub esp,0x6C; push esi; mov esi,ecx` | тот же env-флаг | skipped |

[ФАКТ] Порядок установки в `Engine` (по `lua_engine.cpp` и логу): MainLoop → LoadString →
CrashReporter → WeaponOverride → DynamicFowPoc → FogGapProbe → HarvesterReturn; между
`MH_CreateHook` и `MH_EnableHook` у MainLoop в логе 63 мс (включение с приостановкой потоков).

[ФАКТ] Сигнатуры-«отпечатки» (используются до установки хука):

- `0x0055D360`: `A0 A0 E9 A8 00 81 EC B4` — в живом процессе при загруженных Ares/Phobos
  не совпала: `E9 69 01 05 01 81 EC B4` (см. `overlaps.md`), хук всё равно поставлен;
- `0x00734E60`: `53 56 8B F2 8B D9 85 F6` — совпала;
- `0x0073E5E0`: `83 EC 54 53 55 8B E9 56` — блокирующая проверка (`SigMatches`): при
  несовпадении хук не ставится вовсе.

[ФАКТ] `fog_gap_probe.cpp` (перехватчик не создаёт) и `hook_profiler.cpp` хуков не добавляют.

## Хук, которого уже нет в исходниках

[ФАКТ] Задеплоенный `LuaAPI.dll` содержит ещё один хук: `[BarrelPitch] DrawAsVXL hook
installed @ 0x73B470` (`LuaAPI.log`). В текущем дереве `src\barrel_pitch.cpp` отсутствует —
он удалён в 0.3.0 вместе с 10 бидингами (`Changelog.md`, `API.md`). Для полноты:
`0x0073B470`, перезаписано 6 байт (`sub esp,0x1B4`).

[ВЫВОД] Задеплоенный DLL старше текущего `src\`: он зовёт `barrel_pitch` и не зовёт
`HarvesterReturn::Install` (в логе нет ни одной строки `[HarvesterReturn]`).
Путь в логах (`...\LuaAPI-for-Red-Alert-2\src\...`) — это `__FILE__` при сборке; такого
каталога на диске уже нет, поэтому исходники именно этой сборки недоступны.

## Патчи

[ФАКТ] Патчей байтов LuaAPI не делает: нет записи констант в код игры, нет таблицы патчей,
`VirtualProtect(PAGE_EXECUTE_READWRITE)` вызывается только перед `MH_CreateHook`
(8 мест: 2 в `lua_engine.cpp`, по 1 в `weapon_override.cpp` и `harvester_return.cpp`,
3 в `dynamic_fow_poc.cpp`). MinHook сам ставит `E9` — это и есть единственная модификация кода.

[ФАКТ] Единственная ссылка на фиксированный адрес данных — `0xA8B230` в
`dynamic_fow_poc.cpp:1470`; она только читается (`IdentifySheet`), не пишется.

[ВЫВОД] Все вмешательства LuaAPI — детуры (MinHook), 4 активных + 3 под env-флагом
+ 1 исторический. В отличие от Ares (1460 хуков Syringe) и Phobos (1088), LuaAPI
не описывает свои хуки таблицей в DLL: список существует только в исходниках.

## Что не удалось проверить

- Точную длину перезаписи для хуков 3–7 в рантайме: она вычислена по коду MinHook и
  дизассемблеру, но в логах не печатается; подтверждён только MainLoop (5 байт по сигнатуре).
- Факт установки `Mission_Harvest` и трёх FOW-хуков: в единственном доступном логе
  (`LuaAPI.log`, 30.11) первый не вызывался, вторые пропущены по env-флагу.
- Полный список хуков удалённых модулей (bounty, veterancy_bar, cell_labels и др.):
  известен только `barrel_pitch` (адрес из лога), остальные без запуска не восстановить.
- Наличие хуков в иных сборках `LuaAPI.dll` (в игре лежит одна).

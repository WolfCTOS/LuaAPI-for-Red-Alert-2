# Порядок инициализации: Syringe → Ares/Phobos/Spawner → LuaAPI

Источник: `syringe.log`, `LuaAPI.log` (оба от запуска 2026-11-30 03:18), `injector_log.txt`,
исходники `injector_gui.cpp`, MinHook. Только чтение, ничего не запускалось.

## Что происходило по времени

[ФАКТ] Один запуск, две независимые подсистемы: Syringe ставит хуки до первого байта кода
игры, LuaAPI инжектится своим инжектором уже после этого.

| время | кто | что |
|---|---|---|
| 03:18:28.183 | Syringe | `-i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe -SPAWN -LOG` |
| .203 | Syringe | прочитан exe: entry `0x007CD80F`, CRC `0x098465B3`, размер `0x00497110` |
| .216 / .229 / .235 | Syringe | распознаны `Ares.dll`, `Phobos.dll`, `CnCNet-Spawner.dll` (handshake у всех пропущен) |
| .235 | Syringe | `Done (2890 hooks added)` — 1460 + 1088 + 342 |
| .247 | Syringe | `Writing DLL loader & caller code`, `pcLoadLibrary = 0x001D0000` |
| .359 | Syringe | разрешены feature flags, `Finished retrieving proc addresses` |
| **.360** | **Syringe** | **`Creating code hooks`** — запись `E9`-переходов в `gamemd.exe` |
| .362–.369 | Syringe | ~40 предупреждений `RebuildInstructions` (пере-кодирование прологов) |
| **.497** | **LuaAPI** | `bootstrap thread started` (DLL уже в процессе) |
| .504 | LuaAPI | список модулей: `Ares.dll`, `Phobos.dll`, `CnCNet-Spawner.dll` **уже загружены** |
| .505 | LuaAPI | `Signature MISMATCH for MainLoop ... live=[E9 69 01 05 01 81 EC B4]` |
| .505 / .568 | LuaAPI | `MH_CreateHook(MainLoop) -> MH_OK` / `MH_EnableHook(MainLoop) -> MH_OK` |
| .569 / .677 | LuaAPI | то же для `LoadString` (сигнатура совпала: `53 56 8B F2 ...`) |
| .677 / .763 | LuaAPI | `MH_CreateHook(GetPrimaryWeapon) -> MH_OK` / enable |
| .809 | LuaAPI | `[BarrelPitch] DrawAsVXL hook installed @ 0x73B470`; FOW-хуки пропущены (env) |
| 32.753 | игра | `MainLoop hook fired! (first execution)` |

[ФАКТ] Разрыв между применением хуков Syringe (.360) и первым `MH_CreateHook` LuaAPI (.505) —
**145 мс**, и всё это время игра стоит на точке входа: Syringe запускает процесс под отладчиком
и патчит прологи до исполнения кода игры.
[ФАКТ] Между `MH_CreateHook` и `MH_EnableHook` у MainLoop 63 мс, у LoadString 108 мс, у
GetPrimaryWeapon 86 мс: MinHook при включении приостанавливает потоки процесса.

## Почему порядок именно такой (и это не случайность)

[ФАКТ] Инжектор LuaAPI специально ждёт загрузки плагинов Syringe (`src/injector_gui.cpp`):

```
// Never race Ares/Phobos prologue patching: wait until the plugins
// are inside the process before LuaAPI installs its MinHook detours.
if (viaSyringe) {
    WaitForModules(pid, syringedDlls, 15000);
    ...
}
```

[ФАКТ] В том же файле: `WaitForModules(pid, syringedDlls, 15000)` — ожидание до 15 секунд,
затем инжект; и отдельно отмечено, что детуры MinHook «никогда не гоняются с патчингом
прологов Ares/Phobos».
[ВЫВОД] «LuaAPI после Syringe» — гарантия загрузчика, а не совпадение таймингов.
Обратный порядок в штатном запуске недостижим: DLL LuaAPI никто не грузит раньше, чем
Syringe применит свои хуки.

## Что происходит при обратном порядке

[ГИПОЗЕЗА] Проверить нельзя без специального запуска (нужен инжект LuaAPI до того, как
Syringe запишет `E9`, либо подмена загрузчика), поэтому всё ниже — рассуждение по коду
MinHook и Syringe/SyringeEx, а не наблюдение.

Сценарий: LuaAPI ставит детур первым (в памяти ванильные прологи, `E9` MinHook на входе,
трамплин с ванильными байтами), затем Syringe применяет свой хук на тот же адрес
(например `0x0055D360` под `MainLoop_FrameStep_Begin`).

1. Syringe читает **текущие** байты по адресу — это уже `E9` MinHook — и сохраняет их как
   «оригинал» в свою заглушку, после чего пишет поверх свой `E9`. Проверки «а не хук ли это
   уже» в коде нет.
2. Вызов игры идёт в заглушку Syringe → хук Phobos → скопированный `E9` → детур LuaAPI →
   трамплин MinHook (ванильный пролог) → возврат в `адрес + 5`, **минуя** `jmp back` заглушки
   Syringe. [ВЫВОД] Оба хука выполнятся, но порядок станет обратным (Phobos раньше LuaAPI),
   а хвост заглушки Syringe окажется мёртвым кодом.
3. [ГИПОЗЕЗА] Если хук Syringe на этом адресе — «return 0» (Ares/Phobos так полностью
   подменяют функцию), скопированный `E9` не исполнится никогда: детур LuaAPI просто не
   вызовется, и его хук будет молча мёртв, хотя `MH_CreateHook` вернул `MH_OK`.
4. [ГИПОЗЕЗА] Если после этого LuaAPI выключит или выгрузит свой хук, MinHook восстановит
   **свои** сохранённые байты — ванильный пролог — поверх `E9` Syringe, то есть уничтожит
   хук Ares/Phobos на этом адресе. В штатном порядке такого не бывает: MinHook сохраняет
   живой `E9` Syringe и при выключении возвращает именно его.
5. [ГИПОЗЕЗА] SyringeEx при `RebuildInstructions` разберёт `E9` как относительный переход и
   пере-кодирует его корректно, так что третий риск (порча пролога) маловероятен — но только
   для SyringeEx; старый Syringe 0.7.x копирует байты без пере-кодирования.

[ВЫВОД] Текущий порядок (Syringe первым) — правильный: MinHook умеет «встать поверх» чужого
`E9` (сохраняет его и переносит в трамплин), а Syringe поверх MinHook — нет: он не знает,
что пишет поверх детура, и при выключении LuaAPI чужая цепочка теряется.

## Что лог говорит про `0x70E1A0` (и чего в нём нет)

[ФАКТ] В `LuaAPI.log` по этому адресу есть ровно три строки:

```
[03:18:28.677] [info] [WeaponOverride] MH_CreateHook(GetPrimaryWeapon @ 0x70E1A0) -> MH_OK (0)
[03:18:28.763] [info] [WeaponOverride] MH_EnableHook(GetPrimaryWeapon) -> MH_OK (0)
[03:18:28.763] [info] [WeaponOverride] GetPrimaryWeapon hook installed successfully
```

[ФАКТ] Чего в логе **нет**:

- **живых байт перед установкой** — в `weapon_override.cpp` нет проверки сигнатуры (в отличие
  от `MainLoop`, где `LogByteSignature` печатает `expected`/`live`);
- **факта срабатывания** — в детуре нет ни одной строки лога; `[WeaponOverride] '...' -> weapon
  '...'` пишет Lua-бидинг при установке оверрайда, а не сам хук.

[ФАКТ] Ванильные первые байты `0x70E1A0` — `56 8B F1 8B 06 FF 90 84`
(`push esi; mov esi,ecx; mov eax,[esi]; call [eax+0x84]`), но Phobos хукает этот же адрес,
поэтому в процессе там ожидается `E9 <rel32>` — то же, что лог показал для `MainLoop`.

[ВЫВОД] Подтвердить коллизию на `0x70E1A0` по текущему логу нельзя: есть только «хук
поставлен», нет ни байтов, ни срабатывания. Достаточно двух строк — их можно добавить,
не меняя логику:

1. перед `MH_CreateHook` в `Install()` (по аналогии с `LogByteSignature` из `lua_engine.cpp`):

```
[WeaponOverride] live bytes at 0x70E1A0: 56 8B F1 8B 06 FF 90 84 (vanilla 56 8B F1 8B 06)
```

(при установленном Phobos там будут `E9 xx xx xx xx ...`, и строка сразу это покажет);

2. в начале детура `Hooked_GetPrimaryWeapon`, один раз на процесс (по образцу
   `MainLoop hook fired! (first execution)` из `lua_engine.cpp:230`):

```
[WeaponOverride] GetPrimaryWeapon hook fired! (first execution)
```

[ВЫВОД] Обе строки не меняют поведение (только лог) и дают ровно те три факта, которых не
хватает: живые байты до установки, результат `MH_CreateHook` (уже есть) и срабатывание.

## Что подтверждено рантаймом, а что нет

[ФАКТ, подтверждено] Порядок «Syringe → LuaAPI», живые байты `E9` на `0x0055D360` в момент
установки детура, `MH_OK` поверх чужого хука, первое срабатывание
`MainLoop hook fired!`, работа игры после этого.

[ГИПОЗЕЗА, не проверено] Любой сценарий обратного порядка: пункты 3–5 выше. Также не
проверено, что произойдёт, если LuaAPI вызовет `MH_DisableHook` на адресе, где стоит хук
Syringe (по коду MinHook восстановит сохранённые `E9`, но фактически это не запускалось).

[ФАКТ] Ещё одна деталь порядка: `MainLoop hook fired!` появился только в 32.753, через 4
секунды после установки — до старта матча функция просто не вызывается, поэтому «хук
установлен» ≠ «хук сработал».

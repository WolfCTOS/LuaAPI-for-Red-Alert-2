# Хэши и происхождение exe-файлов

Этап: `exe-offset-check`. Дата: 2026-12-01. Режим: только чтение.

## 1. Файлы, размеры, хэши

| файл | размер, байт | md5 | sha256 | mtime (локальное) |
|---|---|---|---|---|
| `D:\Games\Red Alert 2 LuaAPI\gamemd.exe` | 4813072 | `ac18b114f602d87db4690e73b98f5f3f` | `d4ad8c6f6642844cb40b2a45ceb71c6f7a0adff83da921162fdb7cfcf5628c0c` | 2009-03-29 07:46:06 |
| `D:\Games\Red Alert 2 LuaAPI\gamemd-spawn.exe` | 4813072 | `937b14db32f07ee47e92a8114ebdbdde` | `b29c47a94d6d414fad3b53ab0f9ebcd0ce22f0a98ca2be6f0c6920c4dd7e2fe2` | 2026-11-28 20:40:16 |
| `D:\Games\RA2 Decomp test\orig\gamemd.exe` | 4813072 | `937b14db32f07ee47e92a8114ebdbdde` | `b29c47a94d6d414fad3b53ab0f9ebcd0ce22f0a98ca2be6f0c6920c4dd7e2fe2` | 2026-11-28 20:40:16 |

[ФАКТ] Все три файла имеют одинаковый размер: 4 813 072 байт.

[ФАКТ] md5 `gamemd.exe` (Red Alert 2 LuaAPI) = `ac18b114f602d87db4690e73b98f5f3f`,
md5 `gamemd-spawn.exe` (Red Alert 2 LuaAPI) = `937b14db32f07ee47e92a8114ebdbdde`,
md5 `orig/gamemd.exe` (RA2 Decomp test) = `937b14db32f07ee47e92a8114ebdbdde`.

[ФАКТ] `gamemd-spawn.exe` и `orig/gamemd.exe` **побайтово идентичны** (совпадают md5 и sha256),
у них совпадает и mtime (2026-11-28 20:40:16) — то есть это одна и та же копия файла.

[ФАКТ] `gamemd.exe` (LuaAPI) отличается от `orig/gamemd.exe` ровно на **40 байт** в **13 участках**.
Все различия лежат в секции `.text` (исполняемый код). В заголовках PE, `.rdata`, `.data`
и `.rsrc` различий нет вообще.

## 2. Заголовки PE: почему адреса в JSON — абсолютные VA

| поле | значение (одинаково во всех трёх файлах) |
|---|---|
| OptionalHeader.Magic | `0x10b` |
| ImageBase | `0x400000` |
| AddressOfEntryPoint | `0x3cd80f` |
| SectionAlignment | `4096` |
| FileAlignment | `4096` |
| SizeOfImage | `0x793000` |
| SizeOfHeaders | `0x1000` |
| CheckSum | `0x4a6eab` |
| DllCharacteristics | `0x0` |
| NumberOfSections | `4` |
| TimeDateStamp | `1004491854 (2001-10-30 03:50:54 UTC)` |

Секции (одинаковы у всех трёх файлов):

| секция | VirtualAddress | VirtualSize | PointerToRawData | SizeOfRawData |
|---|---|---|---|---|
| `.text` | `0x1000` | `0x3DF38D` | `0x1000` | `0x3E0000` |
| `.rdata` | `0x3E1000` | `0x30074` | `0x3E1000` | `0x31000` |
| `.data` | `0x412000` | `0x367BE4` | `0x412000` | `0x6C000` |
| `.rsrc` | `0x77A000` | `0x18128` | `0x47E000` | `0x19000` |

[ФАКТ] `ImageBase` = `0x00400000`, `DllCharacteristics` = `0x0000` — флага `DYNAMIC_BASE` (0x0040)
нет. Секции `.reloc` в файле тоже нет (всего 4 секции). Значит образ **не может быть
перебазирован**: он всегда грузится по `0x00400000`.

[ФАКТ] В `.text` `VirtualAddress` == `PointerToRawData` == `0x1000`. Поэтому для любого
адреса кода `файловое_смещение = VA - 0x400000`. То же верно и для `.data`
(`0x412000` = `0x412000`). Расхождение RVA и файлового смещения начинается только
в `.rsrc` (`VA 0x77A000`, файл `0x47E000`), но в JSON адресов из `.rsrc` нет.

[ФАКТ] У `.data` `VirtualSize` = `0x367BE4`, а `SizeOfRawData` = `0x6C000`. Значит
адреса `.data` с RVA >= `0x47E000` в файле отсутствуют (это BSS, память выделяется нулями).
Из 50 статических адресов в JSON у 37 файловых байт нет — их содержимое по файлу проверить нельзя.

## 3. Чем именно отличаются файлы

| # | диапазон VA | функция (по `functions.csv`) | смещение в функции | что изменено |
|---|---|---|---|---|
| 1 | `0x0049F7A0`–`0x0049F7A2` | `CopyProtection::CheckProtectedData` | `+0x0` | вход функции переписан на `mov al,1; ret` (всегда «true») |
| 2 | `0x004A80D0`–`0x004A80D3` | `CDDriveManagerClass::GetCDNumber` | `+0x0` | вход функции переписан на `mov eax,2; ret` |
| 3 | `0x004A80D5`–`0x004A80D5` | `CDDriveManagerClass::GetCDNumber` | `+0x5` | хвост того же `mov eax,2; ret` |
| 4 | `0x004E60B8`–`0x004E60BF` | `CDDriveManagerClass::CDDriveManagerClass` | `+0x48` | вместо вызова проверки — запись константы `0x5C2E` («.\\») в буфер |
| 5 | `0x004E60E4`–`0x004E60E5` | `CDDriveManagerClass::CDDriveManagerClass` | `+0x74` | снят `jle` цикла перебора букв дисков |
| 6 | `0x004E60EB`–`0x004E60EB` | `CDDriveManagerClass::CDDriveManagerClass` | `+0x7B` | `jle` заменён на `nop`, следующий `jne` — на безусловный `jmp` |
| 7 | `0x00751C88`–`0x00751C93` | `(без имени, 0x00751C30)` | `+0x58` | `push esi; call` заменён на запись константы `0x5C2E` («.\\»), проверка снята |
| 8 | `0x00751CC1`–`0x00751CC1` | `(без имени, 0x00751C30)` | `+0x91` | `jne` заменён на безусловный `jmp` |
| 9 | `0x00751CE7`–`0x00751CE7` | `(без имени, 0x00751C30)` | `+0xB7` | изменена цель условного перехода (`jne 0x751D30` → `jne 0x751CE8`) |
| 10 | `0x00751D20`–`0x00751D20` | `(без имени, 0x00751C30)` | `+0xF0` | `jne` заменён на безусловный `jmp` |
| 11 | `0x00751D68`–`0x00751D68` | `(без имени, 0x00751C30)` | `+0x138` | `je` заменён на безусловный `jmp` |
| 12 | `0x00751DB0`–`0x00751DB2` | `(без имени, 0x00751C30)` | `+0x180` | `setne al` заменён на `xor eax,eax` (всегда 0) |
| 13 | `0x007899AA`–`0x007899AB` | `(без имени, 0x00789960)` | `+0x4A` | `jle` заменён на `nop` |

[ФАКТ] 6 из 13 участков лежат в трёх именованных функциях проверки CD:
`CopyProtection::CheckProtectedData` (`0x0049F7A0`), `CDDriveManagerClass::GetCDNumber`
(`0x004A80D0`) и `CDDriveManagerClass::CDDriveManagerClass` (`0x004E6070`).

[ФАКТ] Остальные 7 участков — в двух неименованных функциях `0x751C30`
(evidence `PC`) и `0x789960` (evidence `PCG`). Код `0x751C30` работает с теми же
глобалами `0x7E125C`/`0x7E1254` и вызывает `0x7C8B3D`/`0x7C8D20`, что и
`CDDriveManagerClass::CDDriveManagerClass`.

[ГИПОТЕЗА] Неименованная `0x789960` относится к той же проверке: её правка (`jle` → `nop`)
по характеру совпадает с остальными, но прямых вызовов CD-функций в её теле не найдено.

[ВЫВОД] `gamemd.exe` (LuaAPI) — это та же самая сборка 1.001 (TimeDateStamp, entry point,
размер, все секции совпадают), к которой применён **NoCD-патч**: функции проверки
защиты переписаны так, чтобы всегда возвращать успех, а ветки работы с CD-приводом
обойдены. Это подтверждается и логом Ares: `No CD drives detected. Switching to NoCD mode.`
(`debug/debug.log`). Ни одна структура данных, ни один офсет поля не затронут:
в `.data`/`.rdata` различий ноль.

[ВЫВОД] Кто чей:

- `D:\Games\RA2 Decomp test\orig\gamemd.exe` — эталонная «чистая» сборка, с неё снята
  декомпиляция (`data/*.csv`) и сгенерирован `docs/ra2-classes.json`.
- `D:\Games\Red Alert 2 LuaAPI\gamemd-spawn.exe` — побайтовая копия этой эталонной сборки,
  положенная в игровую папку для лаунчера (mtime = время копирования, 2026-11-28 20:40).
- `D:\Games\Red Alert 2 LuaAPI\gamemd.exe` — та же сборка + NoCD-патч (40 байт).
  [ГИПОТЕЗА] mtime 2009-03-29 указывает на файл из старого NoCD-дистрибутива —
  не проверено: патчера и его лога в папке нет. PE TimeDateStamp при этом остался
  оригинальным (`1004491854`, 2001-10-30), т.к. патчер его не менял.

[ФАКТ] Обе сборки реально запускались с LuaAPI:
`LuaAPI.log.prev` (сессия 03:13) — `module gamemd.exe base=0x00400000`;
`LuaAPI.log` (сессия 03:18) — `module gamemd-spawn.exe base=0x00400000`.
В обоих случаях база `0x00400000` = `ImageBase`, перебазировки нет.

[ФАКТ] Лаунчер `Yuri's Echo` запускает именно `gamemd-spawn.exe`:
`launcher.log`: `syringe argv = -i=Ares.dll -i=Phobos.dll -i=CnCNet-Spawner.dll gamemd-spawn.exe --args=-SPAWN -LOG`.

[ВЫВОД] `gamemd.exe` используется только при ручном/старом запуске
(`Syringe.exe ... gamemd.exe`), а актуальный путь — `gamemd-spawn.exe`, и он побайтово
равен эталону, с которого снят JSON.

## 4. Что не удалось проверить

- Кто и чем нанёс NoCD-патч на `gamemd.exe` — в папке нет ни патчера, ни его лога;
  вывод сделан по содержимому байтов и по строке Ares про NoCD-режим.
- Контрольная сумма PE (`CheckSum`) у патченного файла осталась оригинальной
  (`0x4A6EAB`); Windows её не проверяет, но формально она теперь неверна.
- Момент, когда именно лаунчер выбирает `gamemd-spawn.exe` вместо `gamemd.exe`,
  определяется его конфигурацией (`client definition = MISSING` в логе);
  исходников лаунчера в проверяемых папках нет.


# Сверка байтов по адресам из `docs/ra2-classes.json`

Этап: `exe-offset-check`. Дата: 2026-12-01. Режим: только чтение.

Сравниваются `D:\Games\Red Alert 2 LuaAPI\gamemd.exe` (далее **LuaAPI**) и
`D:\Games\RA2 Decomp test\orig\gamemd.exe` (далее **orig**).

## 1. Методика

[ФАКТ] `address`/`address_dec` в JSON — абсолютный VA (`ImageBase + RVA`), форма `0x0041C8B0` (8 hex-цифр).
[ФАКТ] `ImageBase` = `0x00400000`, `DllCharacteristics` = `0`, секции `.reloc` нет →
образ не перебазируется, VA всегда один и тот же.
[ФАКТ] В `.text` `VirtualAddress == PointerToRawData == 0x1000`, поэтому
`файловое_смещение = VA - 0x400000`. Разницы RVA/файловое смещение для кода нет;
она появилась бы только в `.rsrc` (VA `0x77A000` ↔ файл `0x47E000`), но адресов из
`.rsrc` в JSON нет: все адреса функций (586 записей, 576 уникальных) лежат в `.text`.

Процедура: для каждого адреса читаются 16 байт по смещению `VA - 0x400000` из обоих файлов
и сравниваются побайтово. Дополнительно для функций, найденных в `data/manifest.csv`,
считается sha256 всей функции и сверяется с хэшем из manifest — это проверяет не только
первые 16 байт, но и тело функции целиком.

## 2. Выборка: 30 функций из 30 разных классов

[ФАКТ] В `docs/ra2-classes.json` 32 класса, у каждого есть функции; всего 586 функций (576 уникальных адресов).
[ФАКТ] Выборка детерминированная: `random.seed(20261201)`, по одной случайной функции
из 30 случайно выбранных классов (из 32 классов с функциями).

| # | класс | функция | VA | 16 байт в LuaAPI | 16 байт в orig | совпало |
|---|---|---|---|---|---|---|
| 1 | `FootClass` | `FootClass::EnterAsPassenger` | `0x004DE630` | `56578b7c240c8bf157e8322023008b06` | `56578b7c240c8bf157e8322023008b06` | да |
| 2 | `UnitClass` | `UnitClass::MouseOverCell` | `0x007404B0` | `83ec1c5355568bf1578b8e1c020000e8` | `83ec1c5355568bf1578b8e1c020000e8` | да |
| 3 | `FactoryClass` | `FactoryClass::CountTotal` | `0x004CA670` | `538b5c2408568bf15733ff8b4e5885c9` | `538b5c2408568bf15733ff8b4e5885c9` | да |
| 4 | `BuildingTypeClass` | `BuildingTypeClass::BuildingTypeClass` | `0x0045DD90` | `8b44240483ec0853555633db57538bf1` | `8b44240483ec0853555633db57538bf1` | да |
| 5 | `UnitTypeClass` | `UnitTypeClass::FindOrAllocate` | `0x007480D0` | `56578bf9576874748100e8410c080083` | `56578bf9576874748100e8410c080083` | да |
| 6 | `DisplayClass` | `DisplayClass::Submit` | `0x004A9720` | `568b74240885f657743e83be94000000` | `568b74240885f657743e83be94000000` | да |
| 7 | `CellClass` | `CellClass::ChainReaction` | `0x00489270` | `c3909090909090909090909090909090` | `c3909090909090909090909090909090` | да |
| 8 | `AircraftTypeClass` | `AircraftTypeClass::AircraftTypeClass` | `0x0041C8B0` | `8b44240453566a048bf150e830422f00` | `8b44240453566a048bf150e830422f00` | да |
| 9 | `TeamClass` | `TeamClass::LiberateMember` | `0x006EA870` | `51558b6c240c578bf98b85d4050000c6` | `51558b6c240c578bf98b85d4050000c6` | да |
| 10 | `TechnoTypeClass` | `TechnoTypeClass::GetByTypeAndIndex` | `0x0048DCD0` | `8d41ff83f827773533c98a8824dd4800` | `8d41ff83f827773533c98a8824dd4800` | да |
| 11 | `WarheadTypeClass` | `WarheadTypeClass::FindOrAllocate` | `0x0075E3B0` | `56578bf9576874748100e861a9060083` | `56578bf9576874748100e861a9060083` | да |
| 12 | `HouseClass` | `HouseClass::FindByPlayerAt` | `0x00510ED0` | `81f97b11000075046a00eb5281f97c11` | `81f97b11000075046a00eb5281f97c11` | да |
| 13 | `AircraftClass` | `AircraftClass::FindFireLocation` | `0x004197C0` | `558bec83e4f883ec7c53568b7508578b` | `558bec83e4f883ec7c53568b7508578b` | да |
| 14 | `MessageListClass` | `MessageListClass::GetLabel` | `0x005D3F90` | `8b015685c074148b742408397028740d` | `8b015685c074148b742408397028740d` | да |
| 15 | `TeamTypeClass` | `TeamTypeClass::GetGroup` | `0x006F1870` | `8b819c00000083f8fe741583f8ff7510` | `8b819c00000083f8fe741583f8ff7510` | да |
| 16 | `BuildingClass` | `BuildingClass::IsAllFogged` | `0x00457A10` | `83ec0853568bf1578d4c24108b06518b` | `83ec0853568bf1578d4c24108b06518b` | да |
| 17 | `WeaponTypeClass` | `WeaponTypeClass::WeaponTypeClass` | `0x00771C70` | `8b4424045356578bf150e881ebc9ff33` | `8b4424045356578bf150e881ebc9ff33` | да |
| 18 | `InfantryTypeClass` | `InfantryTypeClass::InfantryTypeClass` | `0x005236A0` | `8b44240453555633db57538bf150e83d` | `8b44240453555633db57538bf150e83d` | да |
| 19 | `TacticalClass` | `TacticalClass::SetTacticalPosition` | `0x006D6000` | `83ec0856578b7c24148bf18d5424088b` | `83ec0856578b7c24148bf18d5424088b` | да |
| 20 | `FlyLocomotionClass` | `FlyLocomotionClass::FlyLocomotionClass` | `0x004CC9A0` | `568bf1e818dd080033c08d4e1c884618` | `568bf1e818dd080033c08d4e1c884618` | да |
| 21 | `MissionClass` | `MissionClass::NextMission` | `0x005B3570` | `8b81b400000083ec0c83f8ff744e5689` | `8b81b400000083ec0c83f8ff744e5689` | да |
| 22 | `OverlayTypeClass` | `OverlayTypeClass::OverlayTypeClass` | `0x005FE250` | `8b44240453568bf150e8328effffb801` | `8b44240453568bf150e8328effffb801` | да |
| 23 | `ObjectClass` | `ObjectClass::IsRedHP` | `0x005F5CD0` | `83ec08568bf1db466c8b06dd5c2404ff` | `83ec08568bf1db466c8b06dd5c2404ff` | да |
| 24 | `ScenarioClass` | `ScenarioClass::SaveGame` | `0x0067CEF0` | `81ec90040000535556578bf28bf95657` | `81ec90040000535556578bf28bf95657` | да |
| 25 | `ScriptClass` | `ScriptClass::SetMission` | `0x006915A0` | `8b44240489412cb001c2040090909090` | `8b44240489412cb001c2040090909090` | да |
| 26 | `MissionControlClass` | `MissionControlClass::FindName` | `0x005B3740` | `8b0183f8ff7506b874748100c38b0485` | `8b0183f8ff7506b874748100c38b0485` | да |
| 27 | `TechnoClass` | `TechnoClass::IsMindControlled` | `0x007105E0` | `8b81c002000085c0750d8a81c4020000` | `8b81c002000085c0750d8a81c4020000` | да |
| 28 | `SuperClass` | `SuperClass::HasChargeProgressed` | `0x006CBCA0` | `83ec0c53568bf1578b465085c07e0448` | `83ec0c53568bf1578b465085c07e0448` | да |
| 29 | `AbstractClass` | `AbstractClass::AnnounceExpiredPointer` | `0x007258D0` | `515355568bf1578bfa8b06ff502c8bd8` | `515355568bf1578bfa8b06ff502c8bd8` | да |
| 30 | `MapClass` | `MapClass::PlacePowerupCrate` | `0x0056BEC0` | `83ec080fbf44240e5356578bf98b4c24` | `83ec080fbf44240e5356578bf98b4c24` | да |

[ФАКТ] Совпало 30 из 30.
[ФАКТ] Для 30 из 30 функций sha256 всего тела совпал с `data/manifest.csv` — и в LuaAPI, и в orig.

[ВЫВОД] По 16 первым байтам расхождений нет ни в одной из 30 проверенных функций; по
полному телу функции — тоже. Адреса из JSON указывают на один и тот же код в обоих файлах.

Замечание: `CellClass::ChainReaction` (`0x00489270`) — вырожденная функция-заглушка
(`c3` + `90`), но байты и там совпадают.

## 3. Адреса, которые используют Ares и Phobos

[ФАКТ] `Ares.dll` (md5 см. `hashes.md`) и `Phobos.dll` из игровой папки разобраны
capstone в 32-битном режиме: собраны все инструкции, у которых немедленный операнд
попадает в диапазон кода `0x401000..0x793000`.

[ФАКТ] Найдено 663 различных адресов: Ares ссылается на 390, Phobos — на 306;
199 из них — начала функций по `functions.csv`, 662 лежат внутри известных функций,
не внутри известных функций — 1.

[ФАКТ] Ни один из этих 663 адресов не попадает в участки, изменённые NoCD-патчем (0).

[ВЫВОД] Ссылки на код игры в обеих DLL имеют вид `mov reg, imm32` с абсолютным адресом
внутри функции (а не только на её входе) — это характерно для регистрации точки патча
(хука) по конкретному смещению. Из них отобраны 10 адресов, по 5 из каждой DLL,
из разных классов; все — на границе инструкции внутри функции и не в эпилоге
(адреса, начинающиеся с `pop`/`ret`, отброшены как точки возврата, а не точки патча):

| # | DLL | класс / функция | VA (точка патча) | +смещение | инструкция по адресу | 16 байт в LuaAPI | 16 байт в orig | совпало |
|---|---|---|---|---|---|---|---|---|
| 1 | Ares | `AnimClass::Middle` | `0x0042504D` | `+0x14D` | `mov eax, 0x42504d` | `8b068bceff90c801000083f81e0f8ddf` | `8b068bceff90c801000083f81e0f8ddf` | да |
| 2 | Ares | `BuildingClass::GetCurrentFrame` | `0x0043EFC6` | `+0x36` | `mov eax, 0x43efc6` | `8b8e3405000085c9755c8a88b7160000` | `8b8e3405000085c9755c8a88b7160000` | да |
| 3 | Ares | `BulletClass::Explode` | `0x00468EC7` | `+0x147` | `mov edx, 0x468ec7` | `8a4c244084c975548a889b02000084c9` | `8a4c244084c975548a889b02000084c9` | да |
| 4 | Ares | `CDFileClass::SetFileName` | `0x0047AE3E` | `+0x2E` | `mov eax, 0x47ae3e` | `6a008bcbe8c970fbff84c00f85a10000` | `6a008bcbe8c970fbff84c00f85a10000` | да |
| 5 | Ares | `CellClass::CanThisExistHere` | `0x0047C94F` | `+0x32F` | `mov eax, 0x47c94f` | `8b4424203bc574508a90bf16000084d2` | `8b4424203bc574508a90bf16000084d2` | да |
| 6 | Phobos | `BombClass::Detonate` | `0x00438857` | `+0x137` | `mov eax, 0x438857` | `8b4e2c3bcd0f84270100008b01ff502c` | `8b4e2c3bcd0f84270100008b01ff502c` | да |
| 7 | Phobos | `MapClass::DamageArea` | `0x00489547` | `+0x2C7` | `mov eax, 0x489547` | `b988788800e84fa2f8ff8bd885db0f85` | `b988788800e84fa2f8ff8bd885db0f85` | да |
| 8 | Phobos | `FootClass::Mission_AreaGuard` | `0x004D6FF5` | `+0x555` | `mov eax, 0x4d6ff5` | `4583fd080f8c7bffffffeb2485ff7420` | `4583fd080f8c7bffffffeb2485ff7420` | да |
| 9 | Phobos | `InfantryClass::MouseOverObject` | `0x0051E49E` | `+0xEE` | `mov eax, 0x51e49e` | `8b97c00600008a82c30e000084c00f84` | `8b97c00600008a82c30e000084c00f84` | да |
| 10 | Phobos | `INIClass::ReadString` | `0x00528BB6` | `+0x1A6` | `mov eax, 0x528bb6` | `3bc85e750ec607005f5d33c05b83c40c` | `3bc85e750ec607005f5d33c05b83c40c` | да |

[ФАКТ] Совпало 10 из 10.

[ВЫВОД] Адреса, которые используют Ares/Phobos, не затронуты NoCD-патчем: байты под
ними в LuaAPI-сборке и в эталоне одинаковые. Это и есть проверяемое утверждение —
что бы DLL ни делали с этими байтами в рантайме, исходные байты в обоих файлах одни и те же.

[ГИПОТЕЗА] Что каждая из 10 точек — именно хук (а не, например, адрес для прыжка
возврата или таблицы), из двоичного кода DLL однозначно не следует; вид ссылки
(`mov reg, imm32`) лишь характерен для хуков.

## 4. Что не удалось проверить

- Исходников Ares 3.0p1 нет (закрыты), исходники Phobos в проверяемых папках отсутствуют.
  Поэтому список «10 адресов, которые хукают Ares/Phobos» получен разбором самих DLL,
  а не из исходников: [ФАКТ] — адрес присутствует в DLL как немедленное значение
  и указывает внутрь функции игры; [ВЫВОД] — что это именно точка патча. Какие байты
  DLL туда пишет, статически не определяется: смещение `E9 rel32` вычисляется в рантайме.
- 37 статических адресов из `50` в JSON лежат в BSS-части `.data` (RVA >= `0x47E000`),
  файловых байт по ним нет — содержимое по файлу не проверяется в принципе.
- Сверка шла по файлам на диске, а не по памяти запущенного процесса: не проверялось,
  не патчит ли что-то код игры в рантайме поверх (Ares/Phobos/Syringe это делают по
  определению). Проверялось ровно то, что спрашивалось: совпадает ли файл на диске.

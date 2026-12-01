# Прямые патчи байтов Phobos

Источник: тег `v0.4.0.2`. Три группы по способу применения.

[ФАКТ] Статических записей в секции `.patch` файла `Phobos.dll`: **152** (`Patch{offset,size,pData}`, 12 байт).
[ФАКТ] Объявлений статических патчей в исходнике: **153** (`DEFINE_PATCH`/`DEFINE_PATCH_TYPED` — 34,
переходы `DEFINE_JUMP`/`DEFINE_FUNCTION_JUMP`/`DEFINE_NAKED_HOOK` — 119); в DLL попало 152.
[ФАКТ] Байтовые патчи (не переходы) сверены по содержимому: `33` совпали побайтово с `.patch`,
`0` не совпали. Переходы не сравнивались: их 4 байта — вычисляемое смещение `rel32`.
[ФАКТ] Динамических (`DEFINE_DYNAMIC_*`): 4 — все в `src/Misc/BlittersFix.cpp`, применяются
из `Phobos.INI.cpp:209` при `[General] FixTransparencyBlitters` (по умолчанию `true`).
[ФАКТ] Рантайм-вызовов `Patch::Apply_*`: **58** уникальных мест: 26 патчат gamemd.exe по литералу
адреса, 32 — Ares.dll (`AresBaseAddress + …`).

## 1. Статические патчи и подмены переходов

«в .patch» — есть ли пара `(адрес, размер)` в секции `.patch` файла `Phobos.dll`.

| # | адрес | размер | диапазон | макрос | байты / цель | файл:строка | в .patch |
|---|---|---|---|---|---|---|---|
| 1 | `0x0041B39B` | 6 | `0x0041B39B`–`0x0041B3A0` | FUNCTION_JUMP | `CALL6 -> AircraftClass_Unlimbo_Wrapper` | `src/Misc/Hooks.BugFixes.cpp:143` | да |
| 2 | `0x0041D9FB` | 5 | `0x0041D9FB`–`0x0041D9FF` | JUMP | `LJMP -> 0x41DA05` | `src/Ext/Building/Body.cpp:571` | да |
| 3 | `0x00424538` | 6 | `0x00424538`–`0x0042453D` | PATCH | `0x8B 0x8E 0xCC 0x00 0x00 0x00` | `src/Ext/Anim/Hooks.cpp:36` | да |
| 4 | `0x004250C9` | 7 | `0x004250C9`–`0x004250CF` | PATCH | `0x5F 0x5E 0x5D 0x5B 0x83 0xC4 0x20` | `src/Ext/Anim/Hooks.cpp:467` | да |
| 5 | `0x0042511B` | 7 | `0x0042511B`–`0x00425121` | PATCH | `0x5F 0x5E 0x5D 0x5B 0x83 0xC4 0x20` | `src/Ext/Anim/Hooks.cpp:466` | да |
| 6 | `0x0042513F` | 7 | `0x0042513F`–`0x00425145` | PATCH | `0x5F 0x5E 0x5D 0x5B 0x83 0xC4 0x20` | `src/Ext/Anim/Hooks.cpp:468` | да |
| 7 | `0x0042543A` | 5 | `0x0042543A`–`0x0042543E` | JUMP | `LJMP -> 0x425448` | `src/Ext/Anim/Body.cpp:541` | да |
| 8 | `0x00429E9B` | 1 | `0x00429E9B`–`0x00429E9B` | PATCH | `0xB7` | `src/Misc/Hooks.BugFixes.cpp:2475` | да |
| 9 | `0x0042A46A` | 1 | `0x0042A46A`–`0x0042A46A` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2450` | да |
| 10 | `0x0042A47D` | 1 | `0x0042A47D`–`0x0042A47D` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2455` | да |
| 11 | `0x0042A5C7` | 1 | `0x0042A5C7`–`0x0042A5C7` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2443` | да |
| 12 | `0x0042A752` | 1 | `0x0042A752`–`0x0042A752` | PATCH | `0x08` | `src/Misc/Hooks.BugFixes.cpp:2411` | да |
| 13 | `0x0042A765` | 1 | `0x0042A765`–`0x0042A765` | PATCH | `0x02` | `src/Misc/Hooks.BugFixes.cpp:2416` | да |
| 14 | `0x0042A7E3` | 1 | `0x0042A7E3`–`0x0042A7E3` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2421` | да |
| 15 | `0x0042A7FA` | 1 | `0x0042A7FA`–`0x0042A7FA` | PATCH | `0x02` | `src/Misc/Hooks.BugFixes.cpp:2426` | да |
| 16 | `0x0042A80E` | 1 | `0x0042A80E`–`0x0042A80E` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2431` | да |
| 17 | `0x0042A844` | 1 | `0x0042A844`–`0x0042A844` | PATCH | `0x20` | `src/Misc/Hooks.BugFixes.cpp:2436` | да |
| 18 | `0x0042C34B` | 1 | `0x0042C34B`–`0x0042C34B` | PATCH | `0xB7` | `src/Misc/Hooks.BugFixes.cpp:2465` | да |
| 19 | `0x0042C36B` | 1 | `0x0042C36B`–`0x0042C36B` | PATCH | `0xB7` | `src/Misc/Hooks.BugFixes.cpp:2470` | да |
| 20 | `0x00437F6E` | 6 | `0x00437F6E`–`0x00437F73` | FUNCTION_JUMP | `CALL6 -> Blowfish_Loader` | `src/Misc/Hooks.Blowfish.cpp:51` | да |
| 21 | `0x004387A3` | 5 | `0x004387A3`–`0x004387A7` | FUNCTION_JUMP | `CALL -> _BombClass_Detonate_DamageArea` | `src/Misc/Hooks.BugFixes.cpp:582` | да |
| 22 | `0x0043B694` | 5 | `0x0043B694`–`0x0043B698` | JUMP | `LJMP -> 0x43B6C3` | `src/Misc/Hooks.BugFixes.cpp:863` | да |
| 23 | `0x0043C38D` | 5 | `0x0043C38D`–`0x0043C391` | JUMP | `LJMP -> 0x43C3FF` | `src/Ext/Techno/Hooks.Transport.cpp:292` | да |
| 24 | `0x0044375E` | 5 | `0x0044375E`–`0x00443762` | JUMP | `LJMP -> 0x443767` | `src/Ext/Building/Hooks.Selling.cpp:58` | да |
| 25 | `0x00443A9A` | 5 | `0x00443A9A`–`0x00443A9E` | JUMP | `LJMP -> 0x443AA3` | `src/Ext/Building/Hooks.Selling.cpp:57` | да |
| 26 | `0x00445DDA` | 5 | `0x00445DDA`–`0x00445DDE` | FUNCTION_JUMP | `CALL -> TechnoClass_Limbo_Wrapper` | `src/Ext/Techno/Hooks.cpp:338` | да |
| 27 | `0x00446F67` | 5 | `0x00446F67`–`0x00446F6B` | FUNCTION_JUMP | `CALL -> AircraftClass_PoseDir_Wrapper` | `src/Ext/Aircraft/Hooks.cpp:319` | да |
| 28 | `0x00447380` | 5 | `0x00447380`–`0x00447384` | JUMP | `LJMP -> 0x44739E` | `src/Misc/Hooks.BugFixes.cpp:666` | да |
| 29 | `0x00447709` | 5 | `0x00447709`–`0x0044770D` | JUMP | `LJMP -> 0x447727` | `src/Misc/Hooks.BugFixes.cpp:667` | да |
| 30 | `0x00448CEF` | 6 | `0x00448CEF`–`0x00448CF4` | FUNCTION_JUMP | `CALL6 -> BuildingClass_Place_Wrapper` | `src/Ext/Building/Hooks.cpp:567` | да |
| 31 | `0x0044D1F9` | 6 | `0x0044D1F9`–`0x0044D1FE` | FUNCTION_JUMP | `CALL6 -> BuildingClass_GetFireCoords_Wrapper` | `src/Ext/Building/Hooks.cpp:180` | да |
| 32 | `0x0044F602` | 5 | `0x0044F602`–`0x0044F606` | JUMP | `LJMP -> 0x44F60B` | `src/Ext/Building/Hooks.Selling.cpp:59` | да |
| 33 | `0x0044F8D5` | 5 | `0x0044F8D5`–`0x0044F8D9` | JUMP | `LJMP -> 0x44F8E1` | `src/Ext/Scenario/Hooks.cpp:66` | да |
| 34 | `0x00457779` | 5 | `0x00457779`–`0x0045777D` | FUNCTION_JUMP | `CALL -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:59` | да |
| 35 | `0x004578C9` | 5 | `0x004578C9`–`0x004578CD` | FUNCTION_JUMP | `CALL -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:66` | да |
| 36 | `0x00468D08` | 5 | `0x00468D08`–`0x00468D0C` | JUMP | `LJMP -> 0x468D2F` | `src/Ext/Bullet/Hooks.cpp:430` | да |
| 37 | `0x00469EBA` | 6 | `0x00469EBA`–`0x00469EBF` | PATCH | `0x90 0x90 0x90 0x90 0x90 0x90` | `src/Ext/Bullet/Hooks.DetonateLogics.cpp:402` | да |
| 38 | `0x0047CA05` | 5 | `0x0047CA05`–`0x0047CA09` | JUMP | `LJMP -> 0x47CA33` | `src/Misc/Hooks.BugFixes.cpp:243` | да |
| 39 | `0x00489568` | 5 | `0x00489568`–`0x0048956C` | JUMP | `LJMP -> 0x489592` | `src/Misc/Hooks.BugFixes.cpp:2091` | да |
| 40 | `0x004A3E8A` | 5 | `0x004A3E8A`–`0x004A3E8E` | FUNCTION_JUMP | `CALL -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1604` | да |
| 41 | `0x004A3EB7` | 5 | `0x004A3EB7`–`0x004A3EBB` | FUNCTION_JUMP | `CALL -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1605` | да |
| 42 | `0x004A3F7C` | 5 | `0x004A3F7C`–`0x004A3F80` | FUNCTION_JUMP | `CALL -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1606` | да |
| 43 | `0x004ABBD5` | 5 | `0x004ABBD5`–`0x004ABBD9` | JUMP | `LJMP -> 0x4ABBD5 + 7` | `src/Misc/Hooks.BugFixes.cpp:215` | да |
| 44 | `0x004ABCEB` | 5 | `0x004ABCEB`–`0x004ABCEF` | JUMP | `CALL -> GET_OFFSET(ExtSelection::Tactical_MakeFilteredSelection)` | `src/Misc/Selection.cpp:150` | да |
| 45 | `0x004C2BD0` | 5 | `0x004C2BD0`–`0x004C2BD4` | FUNCTION_JUMP | `LJMP -> EBoltFake::_SetOwner` | `src/Ext/WeaponType/Hook.EBolt.cpp:100` | да |
| 46 | `0x004C756B` | 5 | `0x004C756B`–`0x004C756F` | JUMP | `LJMP -> 0x4C757D` | `src/Misc/Hooks.BugFixes.cpp:1185` | да |
| 47 | `0x004CA016` | 5 | `0x004CA016`–`0x004CA01A` | JUMP | `CALL -> 0x4CA19F` | `src/Ext/Building/Hooks.Production.cpp:131` | да |
| 48 | `0x004CD4E7` | 5 | `0x004CD4E7`–`0x004CD4EB` | FUNCTION_JUMP | `CALL -> DisplayClass_Submit_Wrapper` | `src/Ext/Techno/Hooks.Misc.cpp:411` | да |
| 49 | `0x004DA554` | 5 | `0x004DA554`–`0x004DA558` | JUMP | `LJMP -> 0x4DA56E` | `src/Ext/RadSite/Hooks.cpp:211` | да |
| 50 | `0x004DB3B1` | 5 | `0x004DB3B1`–`0x004DB3B5` | FUNCTION_JUMP | `CALL -> TechnoClass_Limbo_Wrapper` | `src/Ext/Techno/Hooks.cpp:337` | да |
| 51 | `0x004DE60B` | 5 | `0x004DE60B`–`0x004DE60F` | FUNCTION_JUMP | `CALL -> TechnoClass_UnInit_Wrapper` | `src/Ext/House/Hooks.cpp:155` | да |
| 52 | `0x004DEDD2` | 5 | `0x004DEDD2`–`0x004DEDD6` | FUNCTION_JUMP | `CALL -> IsAlly_Wrapper` | `src/Ext/Techno/Hooks.cpp:480` | да |
| 53 | `0x00501504` | 1 | `0x00501504`–`0x00501504` | PATCH | `0x01` | `src/Misc/Hooks.BugFixes.cpp:2360` | да |
| 54 | `0x005170CE` | 5 | `0x005170CE`–`0x005170D2` | JUMP | `LJMP -> 0x5170E0` | `src/Misc/Hooks.BugFixes.cpp:859` | да |
| 55 | `0x00517FF5` | 5 | `0x00517FF5`–`0x00517FF9` | JUMP | `LJMP -> 0x518016` | `src/Misc/Hooks.BugFixes.cpp:1010` | да |
| 56 | `0x0051A00B` | 5 | `0x0051A00B`–`0x0051A00F` | FUNCTION_JUMP | `CALL -> BuildingClass_InfiltratedBy_Wrapper` | `src/Ext/Building/Body.cpp:583` | да |
| 57 | `0x005278C6` | 4 | `0x005278C6`–`0x005278C9` | PATCH | `0x5F 0xEB 0x06 0x90` | `src/Misc/Hooks.INIInheritance.cpp:192` | да |
| 58 | `0x0052C9C4` | 5 | `0x0052C9C4`–`0x0052C9C8` | JUMP | `LJMP -> 0x52CA37` | `src/Misc/Hooks.BugFixes.cpp:700` | да |
| 59 | `0x00545CE2` | 5 | `0x00545CE2`–`0x00545CE6` | JUMP | `LJMP -> 0x545CE9` | `src/Misc/Hooks.BugFixes.cpp:48` | да |
| 60 | `0x00545FD4` | 5 | `0x00545FD4`–`0x00545FD8` | FUNCTION_JUMP | `CALL -> IsometricTileTypeClass_ReadINI_TilesInSet_Wrapper` | `src/Misc/Hooks.INIInheritance.cpp:309` | да |
| 61 | `0x00546C23` | 5 | `0x00546C23`–`0x00546C27` | JUMP | `LJMP -> 0x546C8B` | `src/Misc/Hooks.BugFixes.cpp:49` | да |
| 62 | `0x0054B18E` | 5 | `0x0054B18E`–`0x0054B192` | FUNCTION_JUMP | `CALL -> DisplayClass_Submit_Wrapper` | `src/Ext/Techno/Hooks.Misc.cpp:410` | да |
| 63 | `0x0055A814` | 5 | `0x0055A814`–`0x0055A818` | FUNCTION_JUMP | `CALL -> sub7559B0` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:261` | да |
| 64 | `0x005F3E70` | 5 | `0x005F3E70`–`0x005F3E74` | PATCH | `0x83 0xEC 0x10 0x55 0x56` | `src/Misc/Hooks.AlphaImage.cpp:7` | да |
| 65 | `0x0063B100` | 5 | `0x0063B100`–`0x0063B104` | FUNCTION_JUMP | `CALL -> Fake_HouseIsAlliedWith` | `src/Misc/Hooks.UI.cpp:386` | да |
| 66 | `0x0063B136` | 5 | `0x0063B136`–`0x0063B13A` | FUNCTION_JUMP | `CALL -> Fake_HouseIsAlliedWith` | `src/Misc/Hooks.UI.cpp:385` | да |
| 67 | `0x0063B17F` | 5 | `0x0063B17F`–`0x0063B183` | FUNCTION_JUMP | `CALL -> Fake_HouseIsAlliedWith` | `src/Misc/Hooks.UI.cpp:387` | да |
| 68 | `0x0063B1BA` | 5 | `0x0063B1BA`–`0x0063B1BE` | FUNCTION_JUMP | `CALL -> Fake_HouseIsAlliedWith` | `src/Misc/Hooks.UI.cpp:388` | да |
| 69 | `0x0063B2CE` | 5 | `0x0063B2CE`–`0x0063B2D2` | FUNCTION_JUMP | `CALL -> Fake_HouseIsAlliedWith` | `src/Misc/Hooks.UI.cpp:389` | да |
| 70 | `0x00642213` | 5 | `0x00642213`–`0x00642217` | FUNCTION_JUMP | `CALL -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1607` | да |
| 71 | `0x006423D6` | 5 | `0x006423D6`–`0x006423DA` | FUNCTION_JUMP | `CALL -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1608` | да |
| 72 | `0x0065B3F7` | 5 | `0x0065B3F7`–`0x0065B3FB` | JUMP | `LJMP -> 0x65B416` | `src/Misc/Hooks.BugFixes.cpp:860` | да |
| 73 | `0x00663428` | 5 | `0x00663428`–`0x0066342C` | JUMP | `LJMP -> 0x663445` | `src/Misc/Hooks.BugFixes.cpp:858` | да |
| 74 | `0x006656B3` | 2 | `0x006656B3`–`0x006656B4` | PATCH | `0x89 0x4E` | `src/Misc/Hooks.Crates.cpp:48` | да |
| 75 | `0x0067E3BD` | 5 | `0x0067E3BD`–`0x0067E3C1` | JUMP | `LJMP -> 0x67E3D3` | `src/Misc/Hooks.BugFixes.cpp:865` | да |
| 76 | `0x0067F72E` | 5 | `0x0067F72E`–`0x0067F732` | JUMP | `LJMP -> 0x67F744` | `src/Misc/Hooks.BugFixes.cpp:866` | да |
| 77 | `0x006A8D07` | 5 | `0x006A8D07`–`0x006A8D0B` | JUMP | `LJMP -> 0x6A8D17` | `src/Ext/SWType/Hooks.cpp:253` | да |
| 78 | `0x006B0BF7` | 2 | `0x006B0BF7`–`0x006B0BF8` | PATCH | `0x6A 0x01` | `src/Ext/Techno/Hooks.Misc.cpp:54` | да |
| 79 | `0x006BEDDD` | 6 | `0x006BEDDD`–`0x006BEDE2` | FUNCTION_JUMP | `CALL6 -> Blowfish_Loader` | `src/Misc/Hooks.Blowfish.cpp:50` | да |
| 80 | `0x006D9430` | 5 | `0x006D9430`–`0x006D9434` | JUMP | `LJMP -> 0x6D95A1` | `src/Misc/Hooks.BugFixes.cpp:784` | да |
| 81 | `0x006D9FF0` | 5 | `0x006D9FF0`–`0x006D9FF4` | JUMP | `LJMP -> GET_OFFSET(ExtSelection::Tactical_MakeFilteredSelection)` | `src/Misc/Selection.cpp:153` | да |
| 82 | `0x006DF77A` | 1 | `0x006DF77A`–`0x006DF77A` | PATCH | `0x01` | `src/Misc/Hooks.BugFixes.cpp:2361` | да |
| 83 | `0x006E0BD4` | 5 | `0x006E0BD4`–`0x006E0BD8` | JUMP | `LJMP -> 0x6E0BFE` | `src/Misc/Hooks.BugFixes.cpp:821` | да |
| 84 | `0x006E0C1D` | 5 | `0x006E0C1D`–`0x006E0C21` | JUMP | `LJMP -> 0x6E0C8B` | `src/Misc/Hooks.BugFixes.cpp:822` | да |
| 85 | `0x006E5FA6` | 5 | `0x006E5FA6`–`0x006E5FAA` | FUNCTION_JUMP | `CALL -> HexStr2Int_replacement` | `src/Misc/Hooks.BugFixes.cpp:1388` | да |
| 86 | `0x006E8305` | 5 | `0x006E8305`–`0x006E8309` | FUNCTION_JUMP | `CALL -> HexStr2Int_replacement` | `src/Misc/Hooks.BugFixes.cpp:1387` | да |
| 87 | `0x006F4317` | 5 | `0x006F4317`–`0x006F431B` | JUMP | `LJMP -> 0x6F43AB` | `src/Misc/Hooks.BugFixes.cpp:861` | да |
| 88 | `0x006F43B5` | 5 | `0x006F43B5`–`0x006F43B9` | JUMP | `LJMP -> 0x6F43C7` | `src/Misc/Hooks.BugFixes.cpp:862` | да |
| 89 | `0x006F7F51` | 5 | `0x006F7F51`–`0x006F7F55` | FUNCTION_JUMP | `CALL -> HealthRatio_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:192` | да |
| 90 | `0x006F8CE3` | 6 | `0x006F8CE3`–`0x006F8CE8` | FUNCTION_JUMP | `CALL6 -> TechnoClass_EvaluateCellGetWeaponWrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:144` | да |
| 91 | `0x006F8DD2` | 6 | `0x006F8DD2`–`0x006F8DD7` | FUNCTION_JUMP | `CALL6 -> TechnoClass_EvaluateCellGetWeaponRangeWrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:145` | да |
| 92 | `0x006FBC0B` | 5 | `0x006FBC0B`–`0x006FBC0F` | JUMP | `LJMP -> 0x6FBC80` | `src/Misc/Hooks.BugFixes.cpp:2324` | да |
| 93 | `0x0070054D` | 5 | `0x0070054D`–`0x00700551` | JUMP | `LJMP -> 0x70056C` | `src/Misc/Hooks.BugFixes.cpp:2368` | да |
| 94 | `0x007032BA` | 5 | `0x007032BA`–`0x007032BE` | JUMP | `LJMP -> 0x7032C6` | `src/Misc/Hooks.BugFixes.cpp:517` | да |
| 95 | `0x007062FB` | 5 | `0x007062FB`–`0x007062FF` | FUNCTION_JUMP | `CALL -> IsControlledByCurrentPlayer_Wrapper` | `src/Ext/Techno/Hooks.cpp:483` | да |
| 96 | `0x00706BDD` | 5 | `0x00706BDD`–`0x00706BE1` | JUMP | `LJMP -> 0x706C01` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:626` | да |
| 97 | `0x00707CF2` | 1 | `0x00707CF2`–`0x00707CF2` | PATCH | `0x55` | `src/Misc/Hooks.BugFixes.cpp:54` | да |
| 98 | `0x007098E6` | 6 | `0x007098E6`–`0x007098EB` | FUNCTION_JUMP | `CALL6 -> TechnoClass_TargetSomethingNearby_CanFire_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:36` | да |
| 99 | `0x0070EE5D` | 5 | `0x0070EE5D`–`0x0070EE61` | FUNCTION_JUMP | `CALL -> IsControlledByCurrentPlayer_Wrapper` | `src/Ext/Techno/Hooks.cpp:481` | да |
| 100 | `0x0070EE70` | 5 | `0x0070EE70`–`0x0070EE74` | FUNCTION_JUMP | `CALL -> IsControlledByCurrentPlayer_Wrapper` | `src/Ext/Techno/Hooks.cpp:482` | да |
| 101 | `0x00719CBC` | 5 | `0x00719CBC`–`0x00719CC0` | JUMP | `LJMP -> 0x719CD8` | `src/Misc/Hooks.BugFixes.cpp:856` | да |
| 102 | `0x0072A16A` | 5 | `0x0072A16A`–`0x0072A16E` | JUMP | `LJMP -> 0x72A186` | `src/Misc/Hooks.BugFixes.cpp:857` | да |
| 103 | `0x007389B1` | 5 | `0x007389B1`–`0x007389B5` | JUMP | `LJMP -> 0x7389C4` | `src/Ext/Techno/Hooks.cpp:640` | да |
| 104 | `0x0073C41B` | 5 | `0x0073C41B`–`0x0073C41F` | JUMP | `LJMP -> 0x73C431` | `src/Misc/Hooks.BugFixes.cpp:1941` | да |
| 105 | `0x00749CAC` | 5 | `0x00749CAC`–`0x00749CB0` | FUNCTION_JUMP | `CALL -> BounceClass_ShadowMatrix` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:717` | да |
| 106 | `0x0075546D` | 1 | `0x0075546D`–`0x0075546D` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:731` | да |
| 107 | `0x00755484` | 1 | `0x00755484`–`0x00755484` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:732` | да |
| 108 | `0x007554A1` | 1 | `0x007554A1`–`0x007554A1` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:733` | да |
| 109 | `0x007554BE` | 1 | `0x007554BE`–`0x007554BE` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:734` | да |
| 110 | `0x00755656` | 1 | `0x00755656`–`0x00755656` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:735` | да |
| 111 | `0x00755677` | 1 | `0x00755677`–`0x00755677` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:736` | да |
| 112 | `0x00755698` | 1 | `0x00755698`–`0x00755698` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:737` | да |
| 113 | `0x007556B9` | 1 | `0x007556B9`–`0x007556B9` | PATCH | `0x55` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:738` | да |
| 114 | `0x007CD8EA` | 5 | `0x007CD8EA`–`0x007CD8EE` | NAKED_HOOK | `LJMP -> _ExeTerminate` | `src/Phobos.cpp:170` | нет (`#ifdef DEBUG`) |
| 115 | `0x007E2098` | 4 | `0x007E2098`–`0x007E209B` | FUNCTION_JUMP | `VTABLE -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1609` | да |
| 116 | `0x007E212C` | 4 | `0x007E212C`–`0x007E212F` | FUNCTION_JUMP | `VTABLE -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1610` | да |
| 117 | `0x007E2268` | 4 | `0x007E2268`–`0x007E226B` | FUNCTION_JUMP | `VTABLE -> AircraftClass_IFlyControl_IsStrafe` | `src/Ext/Aircraft/Hooks.cpp:106` | да |
| 118 | `0x007E2328` | 4 | `0x007E2328`–`0x007E232B` | JUMP | `VTABLE -> 0x41C200` | `src/Ext/Techno/Hooks.cpp:21` | да |
| 119 | `0x007E2544` | 4 | `0x007E2544`–`0x007E2547` | FUNCTION_JUMP | `VTABLE -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:54` | да |
| 120 | `0x007E2548` | 4 | `0x007E2548`–`0x007E254B` | FUNCTION_JUMP | `VTABLE -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:61` | да |
| 121 | `0x007E266C` | 4 | `0x007E266C`–`0x007E266F` | FUNCTION_JUMP | `VTABLE -> AircraftClass_SetTarget_Wrapper` | `src/Ext/Aircraft/Hooks.cpp:252` | да |
| 122 | `0x007E3F40` | 4 | `0x007E3F40`–`0x007E3F43` | JUMP | `VTABLE -> 0x459EE0` | `src/Ext/Techno/Hooks.cpp:22` | да |
| 123 | `0x007E3FB4` | 4 | `0x007E3FB4`–`0x007E3FB7` | FUNCTION_JUMP | `VTABLE -> TechnoClass_UnInit_Wrapper` | `src/Ext/House/Hooks.cpp:156` | да |
| 124 | `0x007E4290` | 4 | `0x007E4290`–`0x007E4293` | FUNCTION_JUMP | `VTABLE -> BuildingClass_SetOwningHouse_Wrapper` | `src/Misc/Hooks.BugFixes.cpp:820` | да |
| 125 | `0x007E85FC` | 4 | `0x007E85FC`–`0x007E85FF` | FUNCTION_JUMP | `VTABLE -> XSurfaceFake::_GetPixel` | `src/Misc/Hooks.BugFixes.cpp:1611` | да |
| 126 | `0x007E8F34` | 4 | `0x007E8F34`–`0x007E8F37` | FUNCTION_JUMP | `VTABLE -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:55` | да |
| 127 | `0x007E8F38` | 4 | `0x007E8F38`–`0x007E8F3B` | FUNCTION_JUMP | `VTABLE -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:62` | да |
| 128 | `0x007EB0CC` | 4 | `0x007EB0CC`–`0x007EB0CF` | FUNCTION_JUMP | `VTABLE -> InfantryClass__WhatAction_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:304` | да |
| 129 | `0x007EB0DC` | 4 | `0x007EB0DC`–`0x007EB0DF` | JUMP | `VTABLE -> 0x51FAF0` | `src/Ext/Techno/Hooks.cpp:23` | да |
| 130 | `0x007EB1AC` | 4 | `0x007EB1AC`–`0x007EB1AF` | JUMP | `VTABLE -> 0x4DEAE0` | `src/Ext/Techno/Hooks.cpp:593` | да |
| 131 | `0x007EB2F8` | 4 | `0x007EB2F8`–`0x007EB2FB` | FUNCTION_JUMP | `VTABLE -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:56` | да |
| 132 | `0x007EB2FC` | 4 | `0x007EB2FC`–`0x007EB2FF` | FUNCTION_JUMP | `VTABLE -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:63` | да |
| 133 | `0x007EB418` | 4 | `0x007EB418`–`0x007EB41B` | FUNCTION_JUMP | `VTABLE -> InfantryClass__GetFireError_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:286` | да |
| 134 | `0x007EB448` | 4 | `0x007EB448`–`0x007EB44B` | FUNCTION_JUMP | `VTABLE -> InfantryClass__GetDeployWeapon_Wrapper` | `src/Misc/Hooks.BugFixes.cpp:2272` | да |
| 135 | `0x007ECD8C` | 4 | `0x007ECD8C`–`0x007ECD8F` | FUNCTION_JUMP | `VTABLE -> JumpjetLocomotionClass_Draw_Matrix` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:192` | да |
| 136 | `0x007ECD98` | 4 | `0x007ECD98`–`0x007ECD9B` | FUNCTION_JUMP | `VTABLE -> JumpjetLoco_ILoco_Shadow_Point` | `src/Misc/Hooks.BugFixes.cpp:1323` | да |
| 137 | `0x007ECDB4` | 4 | `0x007ECDB4`–`0x007ECDB7` | FUNCTION_JUMP | `VTABLE -> JumpjetLocomotionClass_DoTurn` | `src/Ext/Unit/Hooks.Jumpjet.cpp:95` | да |
| 138 | `0x007ECDB8` | 4 | `0x007ECDB8`–`0x007ECDBB` | FUNCTION_JUMP | `VTABLE -> JumpjetLocomotionClass_Unlimbo` | `src/Ext/Unit/Hooks.Jumpjet.cpp:211` | да |
| 139 | `0x007ECDF4` | 4 | `0x007ECDF4`–`0x007ECDF7` | FUNCTION_JUMP | `VTABLE -> JumpjetLocomotionClass_Can_Fire` | `src/Ext/Unit/Hooks.Jumpjet.cpp:168` | да |
| 140 | `0x007F0B4C` | 4 | `0x007F0B4C`–`0x007F0B4F` | JUMP | `VTABLE -> 0x4CF940` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:625` | да |
| 141 | `0x007F4A34` | 4 | `0x007F4A34`–`0x007F4A37` | FUNCTION_JUMP | `VTABLE -> TechnoClass_Limbo_Wrapper` | `src/Ext/Techno/Hooks.cpp:336` | да |
| 142 | `0x007F4C00` | 4 | `0x007F4C00`–`0x007F4C03` | FUNCTION_JUMP | `VTABLE -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:57` | да |
| 143 | `0x007F4C04` | 4 | `0x007F4C04`–`0x007F4C07` | FUNCTION_JUMP | `VTABLE -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:64` | да |
| 144 | `0x007F5024` | 4 | `0x007F5024`–`0x007F5027` | FUNCTION_JUMP | `VTABLE -> TeleportLocomotionClass_Draw_Matrix` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:232` | да |
| 145 | `0x007F5A4C` | 4 | `0x007F5A4C`–`0x007F5A4F` | FUNCTION_JUMP | `VTABLE -> TunnelLocomotionClass_ShadowMatrix` | `src/Ext/TechnoType/Hooks.MatrixOp.cpp:303` | да |
| 146 | `0x007F5CE4` | 4 | `0x007F5CE4`–`0x007F5CE7` | FUNCTION_JUMP | `VTABLE -> UnitClass__WhatAction_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:295` | да |
| 147 | `0x007F5CF4` | 4 | `0x007F5CF4`–`0x007F5CF7` | JUMP | `VTABLE -> 0x741490` | `src/Ext/Techno/Hooks.cpp:24` | да |
| 148 | `0x007F5D20` | 4 | `0x007F5D20`–`0x007F5D23` | FUNCTION_JUMP | `VTABLE -> GetFLHTemp::UnitClassFake::_GetFLH` | `src/Ext/Techno/Hooks.Firing.cpp:729` | да |
| 149 | `0x007F5F10` | 4 | `0x007F5F10`–`0x007F5F13` | FUNCTION_JUMP | `VTABLE -> TechnoClass_IsReadyToCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:58` | да |
| 150 | `0x007F5F14` | 4 | `0x007F5F14`–`0x007F5F17` | FUNCTION_JUMP | `VTABLE -> TechnoClass_ShouldNotCloak_Wrapper` | `src/Ext/Techno/Hooks.Cloak.cpp:65` | да |
| 151 | `0x007F6030` | 4 | `0x007F6030`–`0x007F6033` | FUNCTION_JUMP | `VTABLE -> UnitClass__GetFireError_Wrapper` | `src/Ext/Techno/Hooks.TargetEvaluation.cpp:277` | да |
| 152 | `0x00825F9B` | 1 | `0x00825F9B`–`0x00825F9B` | PATCH | `'\n'` | `src/Utilities/Debug.cpp:89` | да |
| 153 | `0x008332F4` | 46 | `0x008332F4`–`0x00833321` | PATCH | `строка "-------- Loading RA2MD.INI settings --------\n" (+NUL)` | `src/Utilities/Debug.cpp:94` | да |

## 2. Динамические патчи (`DEFINE_DYNAMIC_*`)

| # | адрес | размер | тип | байты | файл:строка |
|---|---|---|---|---|---|
| 1 | `0x004985FE` | 73 | DEFINE_DYNAMIC_PATCH | `name=Blit75TranslucencyFix, 0x66 0xBE 0xDE 0xF7 0x66 0x8B 0x0A 0x31 0xC0 0x66 0x8B 0x44 0x4D 0x00 0x8B 0x4C 0x` | `src/Misc/BlittersFix.cpp:23` |
| 2 | `0x004987F7` | 4 | DEFINE_DYNAMIC_PATCH | `name=Blit50TranslucencyFix1, 0x66 0xBA 0xDE 0xF7` | `src/Misc/BlittersFix.cpp:8` |
| 3 | `0x00498817` | 19 | DEFINE_DYNAMIC_PATCH | `name=Blit50TranslucencyFix2, 0x8B 0x04 0x41 0x89 0xC1 0x33 0x0B 0x21 0xD1 0xD1 0xE9 0x0B 0x03 0x29 0xC8 0x90 0` | `src/Misc/BlittersFix.cpp:12` |
| 4 | `0x004989EE` | 69 | DEFINE_DYNAMIC_PATCH | `name=Blit25TranslucencyFix, 0x66 0xBE 0xDE 0xF7 0x66 0x8B 0x0A 0x31 0xC0 0x66 0x8B 0x44 0x4D 0x00 0x8B 0x4C 0x` | `src/Misc/BlittersFix.cpp:53` |

## 3. Рантайм-патчи (`Patch::Apply_*`)

«Цель» — по выражению адреса: литерал → gamemd.exe, `AresBaseAddress + …` → Ares.dll.
Применяются не всегда: часть только при найденном Ares или при определённых ключах
командной строки / настройках INI (см. `файл:строка`).

| # | адрес | размер | цель | аргументы | файл:строка |
|---|---|---|---|---|---|
| 1 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x4C0C6 ; { 0x5E }` | `src/Misc/Hooks.Ares.cpp:63` |
| 2 | — | 2 | Ares.dll | `AresHelper::AresBaseAddress + 0x4C0C7 ; { 0x33, 0xC0 }` | `src/Misc/Hooks.Ares.cpp:64` |
| 3 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x4CD26 ; { 0x5E }` | `src/Misc/Hooks.Ares.cpp:96` |
| 4 | — | 2 | Ares.dll | `AresHelper::AresBaseAddress + 0x4CD27 ; { 0x33, 0xC0 }` | `src/Misc/Hooks.Ares.cpp:97` |
| 5 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x54CDF ; AresHelper::AresBaseAddress + 0x54D3C` | `src/Misc/Hooks.Ares.cpp:40` |
| 6 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x3207C ; AresHelper::AresBaseAddress + 0x320DF` | `src/Misc/Hooks.Ares.cpp:54` |
| 7 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x4C0A9 ; AresHelper::AresBaseAddress + 0x4C0C6` | `src/Misc/Hooks.Ares.cpp:65` |
| 8 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x5598F ; AresHelper::AresBaseAddress + 0x559EC` | `src/Misc/Hooks.Ares.cpp:73` |
| 9 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x32A5C ; AresHelper::AresBaseAddress + 0x32ABF` | `src/Misc/Hooks.Ares.cpp:87` |
| 10 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x4CD09 ; AresHelper::AresBaseAddress + 0x4CD26` | `src/Misc/Hooks.Ares.cpp:98` |
| 11 | — | 6 | Ares.dll | `AresHelper::AresBaseAddress + 0x43D5D ; &CreateInitialPayload` | `src/Misc/Hooks.Ares.cpp:48` |
| 12 | — | 6 | Ares.dll | `AresHelper::AresBaseAddress + 0x4483D ; &CreateInitialPayload` | `src/Misc/Hooks.Ares.cpp:81` |
| 13 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x62267 ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:43` |
| 14 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x528C8 ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:44` |
| 15 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x5273A ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:45` |
| 16 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x436DA ; &LetGo` | `src/Misc/Hooks.Ares.cpp:51` |
| 17 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x039DAE ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:57` |
| 18 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x046C6D ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:58` |
| 19 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x04B397 ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:59` |
| 20 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x04C099 ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:60` |
| 21 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x62FB7 ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:76` |
| 22 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x53578 ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:77` |
| 23 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x533EA ; &Helpers::Alex::getCellSpreadItems` | `src/Misc/Hooks.Ares.cpp:78` |
| 24 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x441BA ; &LetGo` | `src/Misc/Hooks.Ares.cpp:84` |
| 25 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x3A82E ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:90` |
| 26 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x4780D ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:91` |
| 27 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x4BFF7 ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:92` |
| 28 | — | 5 | Ares.dll | `AresHelper::AresBaseAddress + 0x4CCF9 ; &ConvertToType` | `src/Misc/Hooks.Ares.cpp:93` |
| 29 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x4C0EB ; { 0x5C }` | `src/Utilities/AresAddressInit.cpp:26` |
| 30 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x48C69 ; { 0x30 }` | `src/Utilities/AresAddressInit.cpp:27` |
| 31 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x4CD4B ; { 0x5C }` | `src/Utilities/AresAddressInit.cpp:51` |
| 32 | — | 1 | Ares.dll | `AresHelper::AresBaseAddress + 0x498B9 ; { 0x30 }` | `src/Utilities/AresAddressInit.cpp:52` |
| 33 | `0x0041AA80` | 7 | gamemd.exe | `0x41AA80 ; { 0x53, 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x10 }` | `src/Phobos.cpp:272` |
| 34 | `0x0041BB30` | 6 | gamemd.exe | `0x41BB30 ; { 0x8B, 0x81, 0xAC, 0x0, 0x0, 0x0 }` | `src/Phobos.cpp:284` |
| 35 | `0x0043FB23` | 5 | gamemd.exe | `0x43FB23 ; { 0x53, 0x55, 0x56, 0x8B, 0xF1 }` | `src/Phobos.cpp:249` |
| 36 | `0x00443B90` | 11 | gamemd.exe | `0x443B90 ; { 0x56, 0x8B, 0xF1, 0x57, 0x83, 0xBE, 0xAC, 0x0, 0x0, 0x0, 0x13 }` | `src/Phobos.cpp:266` |
| 37 | `0x00455D50` | 10 | gamemd.exe | `0x455D50 ; { 0x56, 0x8B, 0xF1, 0x83, 0xBE, 0xAC, 0x0, 0x0, 0x0, 0x13 }` | `src/Phobos.cpp:275` |
| 38 | `0x00474200` | 6 | gamemd.exe | `0x474200 ; { 0x8B, 0xF1, 0x8D, 0x54, 0x24, 0x0C }` | `src/Phobos.cpp:71` |
| 39 | `0x00474230` | 5 | gamemd.exe | `0x474230 ; { 0x8B, 0xE8, 0x88, 0x5E, 0x40 }` | `src/Phobos.cpp:81` |
| 40 | `0x00474314` | 6 | gamemd.exe | `0x474314 ; { 0x81, 0xC4, 0xA8, 0x00, 0x00, 0x00 }` | `src/Phobos.cpp:75` |
| 41 | `0x004C9300` | 5 | gamemd.exe | `0x4C9300 ; { 0x83, 0xEC, 0x10, 0x53, 0x56 }` | `src/Phobos.cpp:260` |
| 42 | `0x004D8F40` | 5 | gamemd.exe | `0x4D8F40 ; { 0x8B, 0x54, 0x24, 0x4, 0x56 }` | `src/Phobos.cpp:287` |
| 43 | `0x004F7877` | 5 | gamemd.exe | `0x4F7877 ; { 0x53, 0x55, 0x8B, 0xE9, 0x56 }` | `src/Ext/BuildingType/Hooks.Upgrade.cpp:127` |
| 44 | `0x004F8361` | 5 | gamemd.exe | `0x4F8361 ; { 0xC2, 0x0C, 0x00, 0x6E, 0x7D }` | `src/Ext/BuildingType/Hooks.Upgrade.cpp:123` |
| 45 | `0x0051AA40` | 5 | gamemd.exe | `0x51AA40 ; { 0x83, 0xEC, 0x2C, 0x53, 0x55 }` | `src/Phobos.cpp:278` |
| 46 | `0x0051B1F0` | 5 | gamemd.exe | `0x51B1F0 ; { 0x53, 0x56, 0x8B, 0xF1, 0x57 }` | `src/Phobos.cpp:263` |
| 47 | `0x00526CC0` | 7 | gamemd.exe | `0x526CC0 ; { 0x8B, 0x54, 0x24, 0x04, 0x83, 0xEC, 0x0C }` | `src/Phobos.cpp:92` |
| 48 | `0x00528A10` | 5 | gamemd.exe | `0x528A10 ; { 0x83, 0xEC, 0x0C, 0x33, 0xC0 }` | `src/Phobos.cpp:88` |
| 49 | `0x00528BAC` | 10 | gamemd.exe | `0x528BAC ; { 0x8B, 0x7C, 0x24, 0x2C, 0x33, 0xC0, 0x8B, 0x4C, 0x24, 0x28 }` | `src/Phobos.cpp:98` |
| 50 | `0x0055D77A` | 1 | gamemd.exe | `0x55D77A ; { temp }` | `src/Phobos.INI.cpp:90` |
| 51 | `0x0055D78D` | 1 | gamemd.exe | `0x55D78D ; { temp }` | `src/Phobos.INI.cpp:91` |
| 52 | `0x0065C7D0` | 5 | gamemd.exe | `0x65C7D0 ; { 0xC3, 0x90, 0x90, 0x90, 0x90 }` | `src/Phobos.cpp:254` |
| 53 | `0x0065C88A` | 5 | gamemd.exe | `0x65C88A ; { 0xC2, 0x08, 0x00, 0x90, 0x90 }` | `src/Phobos.cpp:257` |
| 54 | `0x0069A310` | 7 | gamemd.exe | `0x69A310 ; { 0x8B, 0x44, 0x24, 0x04, 0xD1, 0xE0, 0x40 }` | `src/Phobos.INI.cpp:214` |
| 55 | `0x006CDE40` | 5 | gamemd.exe | `0x6CDE40 ; { 0xC2, 0x08, 0x00, 0x90, 0x67 }` | `src/Utilities/AresAddressInit.cpp:72` |
| 56 | `0x006FCDB0` | 5 | gamemd.exe | `0x6FCDB0 ; { 0x83, 0xEC, 0x0C, 0x53, 0x56 }` | `src/Phobos.cpp:269` |
| 57 | `0x007013A0` | 5 | gamemd.exe | `0x7013A0 ; { 0x8B, 0x54, 0x24, 0x4, 0x56 }` | `src/Phobos.cpp:290` |
| 58 | `0x00741970` | 6 | gamemd.exe | `0x741970 ; { 0x81, 0xEC, 0x80, 0x0, 0x0, 0x0 }` | `src/Phobos.cpp:281` |

## Что не удалось проверить

- Для рантайм-патчей нельзя статически сказать, применятся ли они в конкретном запуске:
  часть привязана к наличию Ares (`AresBaseAddress`) и к значениям INI.
- `DEFINE_DYNAMIC_*` не попадают в `.patch` (применяются вручную), поэтому их адреса
  в DLL не сверялись — проверены только по исходнику.
- Смысл каждого патча (зачем он) взят из комментариев в исходнике, а не из анализа игры.

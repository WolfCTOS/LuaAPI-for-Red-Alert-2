# coverage - что привязано, что нет и почему

Сгенерировано `tools/gen_bindings.py` из `docs/ra2-classes-all.json`,
`docs/yrpp-bindings/classification.csv` и `tools/binding_denylist.txt`.
Ручные правки потеряются при перегенерации.

[ФАКТ] Классов в каталоге: **283**. Привязано: **54** (из них с массивом объектов: 34).

[ФАКТ] Полей привязано: **1337**, функций движка: **16**.

[ВЫВОД] Класс попадает в сборку, если до его объекта можно добраться из Lua:
через `DEFINE_REFERENCE(... Array ...)` в YRpp или через указатель уже
привязанного класса. Остальные классы в Lua недостижимы, их поля привязать
незачем - объект всё равно неоткуда взять.

## Привязанные классы

| класс | полей | функций | массив объектов | исключено функций |
|---|---|---|---|---|
| AbstractClass | 3 | 0 | `AbstractClass::Array` | 7 |
| AircraftClass | 9 | 0 | `AircraftClass::Array` | 2 |
| AirstrikeClass | 13 | 0 | `AirstrikeClass::Array` | 5 |
| AlphaShapeClass | 3 | 0 | `AlphaShapeClass::Array` | 1 |
| AnimClass | 31 | 0 | `AnimClass::Array` | 5 |
| AnimTypeClass | 65 | 0 | нет (только через поля) | 2 |
| BombClass | 9 | 1 | нет (только через поля) | 5 |
| BuildingClass | 46 | 1 | `BuildingClass::Array` | 40 |
| BuildingTypeClass | 169 | 0 | нет (только через поля) | 7 |
| BulletClass | 16 | 0 | `BulletClass::Array` | 9 |
| BulletTypeClass | 42 | 0 | нет (только через поля) | 3 |
| CaptureManagerClass | 6 | 3 | `CaptureManagerClass::Array` | 11 |
| CellClass | 43 | 1 | нет (только через поля) | 61 |
| ColorScheme | 4 | 0 | `ColorScheme::Array` | 6 |
| ConvertClass | 8 | 0 | `ConvertClass::Array` | 4 |
| DiskLaserClass | 4 | 0 | `DiskLaserClass::Array` | 3 |
| EBolt | 5 | 0 | `EBolt::Array` | 6 |
| FactoryClass | 9 | 3 | `FactoryClass::Array` | 13 |
| FootClass | 34 | 0 | `FootClass::Array` | 19 |
| InfantryTypeClass | 31 | 0 | нет (только через поля) | 2 |
| LightConvertClass | 5 | 0 | `LightConvertClass::Array` | 3 |
| LineTrail | 3 | 0 | `LineTrail::Array` | 4 |
| MixFileClass | 7 | 0 | `MixFileClass::Array` | 5 |
| NodeNameType | 12 | 0 | `NodeNameType::Array` | 0 |
| ObjectClass | 23 | 0 | нет (только через поля) | 17 |
| OverlayTypeClass | 18 | 0 | нет (только через поля) | 1 |
| ParasiteClass | 6 | 0 | `ParasiteClass::Array` | 7 |
| ParticleClass | 8 | 0 | `ParticleClass::Array` | 1 |
| ParticleSystemTypeClass | 20 | 0 | нет (только через поля) | 2 |
| ParticleTypeClass | 25 | 0 | нет (только через поля) | 1 |
| PlanningTokenClass | 7 | 0 | `PlanningTokenClass::Array` | 0 |
| RGBClass | 2 | 0 | нет (только через поля) | 0 |
| RadBeam | 3 | 0 | `RadBeam::Array` | 1 |
| RadSiteClass | 10 | 2 | `RadSiteClass::Array` | 11 |
| SHPStruct | 4 | 0 | нет (только через поля) | 8 |
| ScriptTypeClass | 3 | 0 | нет (только через поля) | 3 |
| SlaveManagerClass | 6 | 0 | `SlaveManagerClass::Array` | 8 |
| SpawnManagerClass | 7 | 0 | `SpawnManagerClass::Array` | 9 |
| SuperClass | 14 | 3 | `SuperClass::Array` | 17 |
| SuperWeaponTypeClass | 23 | 0 | нет (только через поля) | 2 |
| TaskForceClass | 3 | 0 | нет (только через поля) | 1 |
| TeamClass | 30 | 0 | `TeamClass::Array` | 7 |
| TeamTypeClass | 42 | 1 | нет (только через поля) | 12 |
| TechnoTypeClass | 272 | 0 | `TechnoTypeClass::Array` | 5 |
| TemporalClass | 7 | 0 | `TemporalClass::Array` | 7 |
| UnitClass | 14 | 1 | `UnitClass::Array` | 30 |
| UnitTypeClass | 34 | 0 | нет (только через поля) | 2 |
| VeinholeMonsterClass | 10 | 0 | `VeinholeMonsterClass::Array` | 31 |
| VocClass | 13 | 0 | `VocClass::Array` | 4 |
| VoxelAnimClass | 6 | 0 | `VoxelAnimClass::Array` | 1 |
| VoxelAnimTypeClass | 24 | 0 | нет (только через поля) | 1 |
| WarheadTypeClass | 52 | 0 | нет (только через поля) | 2 |
| WaveClass | 17 | 0 | `WaveClass::Array` | 5 |
| WeaponTypeClass | 57 | 0 | нет (только через поля) | 4 |

## Классы вне сборки

| класс | причина |
|---|---|
| HouseClass | привязан вручную: src/bindings_house.cpp (LuaAPI.House) |
| TagClass | привязан вручную: src/bindings_tag_trigger.cpp (LuaAPI.Tag) |
| TechnoClass | привязан вручную: src/bindings_techno.cpp (LuaAPI.Techno) |
| TriggerClass | привязан вручную: src/bindings_tag_trigger.cpp (LuaAPI.Trigger) |
| IsometricTileClass | third_party/YRpp/IsometricTileClass.h не компилируется: Draw() объявлен const override, а ObjectClass::Draw не const (error C3668); класс исключён из сборки целиком |
| TActionClass | action dispatch: хуки Ares/Phobos в обработке действий; по ТЗ отдаётся nil/true |
| TEventClass | event dispatch: хуки Ares/Phobos в обработке событий; по ТЗ отдаётся nil/true |
| остальные 222 | нет массива объектов в YRpp и нет указателя от
привязанного класса - объект недостижим из Lua |

## Почему исключены функции привязанных классов

| причина | функций |
|---|---|
| verdict | 418 |
| parameter is not a scalar | 2 |
| static engine function | 2 |
| return type is not a scalar | 1 |

Полный построчный разбор - `docs/yrpp-bindings/classification.csv`
(класс, функция, адрес, вердикт, причина) и `tools/binding_denylist.txt`.

## Что не проверено

- Привязка полей не проверена в живой игре: это делает владелец через LMM
  (`mods/yrpp_bindings_test`).
- Функции классов вне сборки не биндятся даже при вердикте SAFE_READ:
  объект такого класса в Lua получить неоткуда.
- Наследованные поля не биндятся: только собственные поля класса из JSON.

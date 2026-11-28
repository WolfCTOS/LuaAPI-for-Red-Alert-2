# План YRpp-биндингов для LuaAPI 0.3.0

Дата: 2026-11-28. Ветка: `api-cleanup`. База: `1c8cb04` (0.2.0).
Грейд: **STATIC VERIFIED** по заголовкам `third_party/YRpp` и регистрационным
таблицам `src/*`. Рантайм-поведение новых биндингов — **UNKNOWN**, пока нет
матч-лога; в документации так и помечать.

---

## 0. Блокирующий шаг: привести версию к 0.3.0 — ВЫПОЛНЕНО

Было: коммит `a2bec63` поднял `Engine.version` и GUI-строку до `0.4.0`,
документация тоже писала 0.4.0 при целевой версии 0.3.0.

Сделано:

1. `Engine.version` и GUI-строка в `src/lua_engine.cpp` возвращены на `0.3.0`.
2. Заголовки приведены к `0.3.0` в `Changelog.md`, `API.md`, `README.md`,
   `docs/FRAMEWORK.md`, `PROJECT/CAPABILITIES.md`, `PROJECT/AI_CONTEXT.md`,
   `PROJECT/API_FREEZE_AUDIT.md` и
   `PROJECT/BINDINGS_INVENTORY_AND_MOD_IDEAS.md`. Breaking-заметка про
   удалённые 43 функции оставлена **внутри** 0.3.0. Исторические записи в
   `PROJECT/CHANGELOG.md` не трогались.
3. Отложенные правки остаются в `git status`; коммит — перед реализацией P0,
   чтобы `git diff 1c8cb04..HEAD` не смешивал cleanup и новые биндинги.

---

## 1. Правила отбора биндингов

1. **Только read-only snapshot'ы сначала.** Возвращать плоские Lua-таблицы, не
   userdata на engine-типы/ячейки/пули. Никаких raw-указателей в Lua.
2. **SEH на каждом чтении движка.** POD-локальные переменные внутри `__try`,
   `nil` при ошибке/невалидном вводе — как в `World_GetCell`
   (`src/bindings_techno.cpp:2483`) и `House_GetSupers`
   (`src/bindings_house.cpp:484`).
3. **Не дублировать INI / Ares / Phobos.** Если механика уже есть в правилах
   или в Ares/Phobos, Lua-биндинг не делаем.
4. **Не добавлять hook-зависимые вещи в 0.3.0.** `OnPreDamage`,
   `OnUnitDestroyed`, production-complete, draw-only оверлеи — отдельные гейты
   (см. §5).
5. **Детерминизм.** Без `os.clock()/os.time()` и client-local состояния в
   значениях, влияющих на геймплей. Чтение состояния движка безопасно.
6. **Не делать per-frame полных обходов массивов.** Bulk-функции — по
   требованию, с лимитом и SEH на каждом элементе.
7. **Источник фиксируем в комментарии:** заголовок YRpp, поле/метод и адрес
   (`JMP_THIS`/`ABSTRACTTYPE_ARRAY`). Грейд `STATIC VERIFIED` ≠ `LIVE VERIFIED`.
8. **Каждый биндинг = 4 файла:** реализация, регистрация, `API.md`,
   `PROJECT/BINDINGS_INVENTORY_AND_MOD_IDEAS.md`, тест в
   `mods/LuaAPI_030_Test/` и строка в `Changelog.md`.
9. **Аудит Ares/Phobos обязателен** (приоритет над остальными правилами):
   `PROJECT/AUDIT_ARES_PHOBOS.md`. Не добавлять геймплейные механики,
   которые Ares/Phobos включают INI-тегом; не копировать их имена и
   терминологию. Приоритет — read-only introspection и композиция данных.
   Возвращаемые значения — **только ванильные YRpp**; если Ares/Phobos
   хранят эффективное значение в ext-данных, это явно документируется.

---

## 2. Текущая поверхность и где пробелы

Инвентарь: **111 функций + `Engine.version`**. Удалено в cleanup: 43
(bounty, barrel pitch, veterancy bar/xp, cell labels, radiation, crates,
`AttachParticleSystem`, `AI.QueueUnit`, `__SmartAILose`, `Techno:Disable`).

Что уже есть и **не надо добавлять**: `World.GetTechnoType`, `World.GetCell`,
`house:GetSupers`, `World.GetAITeams`, `Engine.WeaponExists/WarheadExists`,
`World.GetWaypoint`, все FOW-функции, `WeaponOverride`, `DynamicFow`.

Главный пробел: LuaAPI умеет **проверить, что ID существует**, но не умеет
**прочитать параметры оружия/боеголовки/типа**. Из-за этого идея мода
«Phobos-aware targeting» из инвентаря (`#3`) нереализуема без внешних INI.

---

## 3. P0 — три биндинга на ближайший спринт

### 3.1 `World.GetWeaponType(id)` → table | nil

Источник: `third_party/YRpp/WeaponTypeClass.h:15-127`.

- Массив: `ABSTRACTTYPE_ARRAY(WeaponTypeClass, 0x887568u)` (строка 21).
- Поиск: `WeaponTypeClass::Find(id)` из макроса
  `ABSTRACTTYPE_ARRAY` (`AbstractTypeClass.h:13-28`) — case-insensitive,
  **read-only**. ❗Не использовать `FindOrAllocate(0x772FA0)`: он создаст
  тип для неизвестного ID.
- Поля: `Damage`, `ROF`, `Range` (в лептотах, `int(256 * ini)`, строка 71),
  `MinimumRange`, `Burst`, `Speed`, `AmbientDamage`, `Projectile->ID`,
  `Warhead->ID`; флаги `OmniFire`, `IsLaser`, `IsRailgun`, `Spawner`,
  `AreaFire`, `IsSonic`, `FireWhileMoving`, `DisguiseFireOnly`,
  `InfiniteMindControl`, `Charges`, `IsElectricBolt`.
- Отдавать и `Range` (сырой), и `RangeCells = Range / 256`, чтобы не
  повторить историю с `SetHealthRatio` (документация про 0–100 vs 0–1).
- Неизвестный ID / пустая строка / AV → `nil`.
- **Граница по аудиту (`PROJECT/AUDIT_ARES_PHOBOS.md`):** возвращаются
  **только ванильные поля YRpp**. `ExtraWarheads`, `.DamageOverrides`,
  `.DetonationChances` хранятся в Phobos ext WeaponType и сюда **не попадают**;
  Ares лишь объявляет типы в `[WeaponTypes]` и не даёт API чтения.

Риск: низкий. Ценность: высокая (база для Comparison/targeting модов).

### 3.2 `World.GetWarheadType(id)` → table | nil

Источник: `third_party/YRpp/WarheadTypeClass.h:22-130`.

- Массив: `ABSTRACTTYPE_ARRAY(WarheadTypeClass, 0x8874C0u)` (строка 28).
- Поиск: `WarheadTypeClass::Find(id)` (макрос, read-only). ❗Не
  `FindOrAllocate(0x75E3B0)`.
- Поля: `Verses[0xB]` (11 значений, индексы перечисления `Armor` — не
  переименовывать без проверки порядка), `ProneDamage`, `InfDeath`,
  `CellSpread`, `CellInset`, `PercentAtMax`, `Deform`, `CombatLightSize`,
  `Paralyzes`, `ShakeXlo/hi`, `ShakeYlo/hi`.
- Флаги собрать в подтаблицу `Flags`: `Radiation`, `Wall`,
  `WallAbsoluteDestroyer`, `Wood`, `Tiberium`, `MindControl`,
  `Psychedelic`, `AffectsAllies`, `Bullets`, `Conventional`,
  `PsychicDamage`, `IvanBomb`, `Temporal`, `Poison`, `Fire`, `Sonic`,
  `Culling`, `BombDisarm`, `NukeMaker` — чтобы не раздувать плоский
  результат десятками ключей.
- Неизвестный ID / AV → `nil`.
- **Граница по аудиту:** возвращаются **только ванильные поля YRpp**.
  `Shield.Penetrate/Break`, `Crit.*`, `TransactMoney`,
  `DetonateOnAllMapObjects`, `EffectsRequireVerses` — Phobos ext WarheadType,
  в снимок не входят; Ares объявляет `[Warheads]` без API чтения.

Риск: низкий. Ценность: высокая (уже есть `WarheadExists`, но нет данных).

### 3.3 Расширить `World.GetTechnoType(id)` (без нового имени)

Реализация: `src/bindings_techno.cpp:2573`. Добавить **только новые ключи**,
старые не трогать — обратная совместимость.

Источники:

- `TechnoTypeClass.h:390-392` — `Weapon[MaxWeapons]`, `EliteWeapon[MaxWeapons]`;
  `WeaponStruct` (строки 55-72) даёт `WeaponType->ID`, `FLH`, `BarrelLength`,
  `TurretLocked`. Отдавать ID/FLH, не указатели.
- `TechnoTypeClass.h:315-316` — `Prerequisite`, `PrerequisiteOverride`
  (TypeList<int>) → массив строк/чисел по правилам текущего парсера ID.
- `TechnoTypeClass.h:349,508,509` — `OwnerFlags`, `RequiredHouses`,
  `ForbiddenHouses` (DWORD-биты; `InOwners/InRequiredHouses/InForbiddenHouses`
  на строках 140-158 показывают семантику `-1` = «все/никто»).
- `ObjectTypeClass.h:76` — `Armor`.
- `TechnoTypeClass.h:429,452-453,461` — `Cloakable`, `Crusher`,
  `OmniCrusher`, `DetectDisguise`.
- `TechnoTypeClass.h:285,293-294,303,320` — `MovementZone`,
  `ResourceGatherer`, `OpenTopped`, `BuildTimeMultiplier`, `SpeedType`.
- `TechnoTypeClass.h:194-195` — `VeteranAbilities` / `EliteAbilities`
  (AbilitiesStruct, строки 20-45) — биты veteran/elite-апгрейдов.

**Граница по аудиту:** все новые ключи — **ванильные значения YRpp**.
Если Ares/Phobos меняют эффективное значение через свои ext-данные, снимок
его не показывает: `Armor` может переопределяться щитом Phobos и новыми
`ArmorTypes` Ares; `WeaponX`/`EliteWeaponX` не показывают слоты >18 (Ares)
и `ExtraWarheads` (Phobos); `Prerequisite` — только базовый список
(Ares добавляет `Negative`, `Lists`, `StolenTechs`, `RequiredTheaters`);
`VeteranAbilities` — только ванильные биты. Каждая оговорка попадает в `API.md`.

Риск: низкий (изменение существующей функции). Ценность: высокая.

**Итог спринта:** 2 новые функции (111 → 113) + расширение существующей.
Инвентарь, `API.md`, `Changelog.md`, тесты T11–T13 — обязательны.

---

## 4. P1 — следующий спринт (после подтверждения P0 в игре)

| # | Биндинг | Источник YRpp | Что даёт | Риск |
|---|---|---|---|---|
| 4 | `World.GetMapInfo()` / `World.CellExists(x,y)` | `MapClass.h:588,592-593` (`MapCoordBounds`, `MaxWidth`, `MaxHeight`); `:243` (`CellExists`) | Реальные границы карты вместо хардкода `kFogMapSide`/`[0,512)` в `src/bindings_house.cpp:245-246`; безопасный спавн/телепорт | низкий |
| 5 | Расширить `World.GetCell(x,y)` | `CellClass.h:61-81` (`GetBuilding/GetInfantry/GetUnit/GetTerrain`), `:409` (`AttachedTag`), `:458` (`TubeIndex`), `:134` (`GetNeighbourCell`) | ID объекта в ячейке, таблица соседей, наличие туннеля/тэга. **Не** добавлять `Passability` — `src/bindings_techno.cpp:2548-2550` уже объясняет, что это контекстное понятие | низкий |
| 6 | `house:GetFactories()` | `FactoryClass.h:19` (Array `0xA83E30`), `:54-87` (`GetBuildTimeFrames` `0x4C9FB0`, `GetProgress` `0x4CA120`, `IsDone` `0x4CA130`, `CountTotal` `0x4CA670`, `IsQueued` `0x4CA6B0`), `:117-120` (`QueuedObjects`, `Object`, `OnHold`) | Read-only перепись очередей: владелец, продукт, прогресс, `OnHold`. Явно документировать: **только чтение**, production-control остаётся BLOCKED | средний (обход массива, лимит + SEH) |
| 7 | `World.GetBullets()` | `BulletClass.h:128-152` (`Type`, `Owner`, `Velocity`, `Target`, `WH`, `WeaponType`, `TargetCoords`, `DamageMultiplier`); `:103` (`GetTargetCoords`) | Диагностика снарядов: чей выстрел, какое оружие/БЧ, куда летит. Только ID, не userdata; лимит, по требованию | средний |

---

## 5. P2 — НЕ в 0.3.0 (отдельные гейты)

- **`OnPreDamage` (ReceiveDamage hook).** Адреса из старого модуля
  `veterancy_xp`: `BuildingClass::ReceiveDamage = 0x442230`,
  `FootClass::ReceiveDamage = 0x4D7330`. Проблемы: конфликт хуков с
  Ares/Phobos, reentrancy, детерминизм в CnCNet. Требует отдельный
  mini-gate и live-доказательство. В 0.3.0 только текущий статус
  «collected but never invoked».
- **`OnUnitDestroyed` с payload.** Нет нативного death hook; текущий
  ID-diff — официальный workaround. Не обещать dispatch.
- **Production-complete события.** `AI.QueueUnit` BLOCKED в Gate 2;
  read-only перепись из §4, строка 6 — максимум без гейта.
- **Write-глаголы** (`SetFacing`, `SetCloak`, alliance switching, superweapon
  trigger, spawn bullet, forced production) — дублируют Ares/Phobos или
  ломают детерминизм. В 0.3.0 не добавлять.
- **Draw-only оверлеи/подсветка** (bounty, cell labels, veterancy bar) —
  уже удалены в cleanup; возвращать только по отдельному запросу и с
  отдельной проверкой на `0xC0000005` (история в `PROJECT/GATES.md`).

---

## 6. Шаблон реализации

Копировать стиль `World_GetCell` / `World_GetTechnoType`:

```cpp
static int World_GetWeaponType(lua_State* L) {
    const char* id = luaL_checkstring(L, 1);
    if (!id || !id[0]) { lua_pushnil(L); return 1; }

    struct Fields { /* только POD */ } f{};
    bool ok = false;
    __try {
        WeaponTypeClass* p = WeaponTypeClass::Find(id);   // НЕ FindOrAllocate
        if (p) { /* читаем поля в f */ ok = true; }
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; }

    if (!ok) { lua_pushnil(L); return 1; }
    lua_newtable(L);
    /* ... lua_push... / lua_setfield ... */
    return 1;
}
```

Регистрация — рядом с `World_GetTechnoType` в `src/bindings_techno.cpp:2673`.
Имена полей: PascalCase как в API; старые alias'ы добавлять только если они
уже есть в API.md (не плодить «casing variants» без нужды).

---

## 7. Критерии приёмки

- Сборка: `cmake --build build --config Release` → EXIT 0.
- Тесты: `mods/LuaAPI_030_Test` — T11 `GetWeaponType`, T12 `GetWarheadType`,
  T13 расширенный `GetTechnoType`, T14 `GetMapInfo`, T15 `GetFactories`.
- Smoke: 100 случайных/невалидных ID подряд → `nil`, без AV и без Lua-error.
- Инвентарь: число зарегистрированных функций пересчитано по
  `kHouseMethods`, `kTechnoMethods`, `kProductionFunctions` и `lua_setfield`;
  документация называет 0.3.0.
- Каждый новый биндинг помечен грейдом: `STATIC VERIFIED` (YRpp) +
  `LIVE VERIFIED` только после матч-лога. До матча — `UNVERIFIED LIVE`.
- `Engine.version == "0.3.0"` и строка в GUI тоже `0.3.0`.

---

## 8. Результат аудита Ares/Phobos

Полная таблица: `PROJECT/AUDIT_ARES_PHOBOS.md`.

- Ares 3.0p1 и Phobos v0.4 **не имеют Lua/скриптового интерфейса** и не
  открывают состояние игры скрипту. Все пересечения — INI-теги, триггеры
  карты или display-only счётчики.
- **Полных дублей нет ни у одной из 111 функций** → удалять ничего не
  предлагается, имена и терминологию LuaAPI менять не нужно.
- P0 и P1 остаются в плане, но с обязательной оговоркой «только ванильные
  значения YRpp; расширения Ares/Phobos из ext-данных не отражаются».
- Hook-зависимые и write-глаголы остаются вне 0.3.0 (§5).

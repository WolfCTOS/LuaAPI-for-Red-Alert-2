# LuaAPI 0.3.0 Isolated Test Mod — TEST_REPORT

Статус отчёта: **выполнен фактический игровой прогон (автоматический harness), но покрытие ограничено условиями сценария**.  
По итогам прогона: `PASS=0, FAIL=0, INCONCLUSIVE=10, RUNNING=0, NOT_TESTED=0` (runtime summary мода).

## Сводка
- Мод: `mods/LuaAPI_030_Test`
- Покрытие: T01–T10 (House / Techno / Visual)
- Дата подготовки: 2026-11-14 (workspace)
- Фактический in-game прогон: **да** (2026-11-14 18:28:39–18:44:23 по `LuaAPI.log`)
- Источник доказательств: `D:\Games\Red Alert 2 LuaAPI\LuaAPI.log`
  - загрузка: `[LuaAPI] [+] Mod active: 'LuaAPI_030_Test'` (line 110)
  - старт/расписание/выполнение/итог: lines 115–296, 473+ (timing)

## Результаты

| ID | API / Feature | Status | Evidence | Notes |
|---|---|---|---|---|
| T01 | `house:SpawnInfantry(typeId, count?, x, y)` | INCONCLUSIVE | `LuaAPI.log:134-137` START/RESULT: `INCONCLUSIVE notes=No anchor cell: nil` | Harness не нашёл якорную клетку рядом с объектом игрока на момент запуска; создание/координаты/владелец/invalid typeId не проверены. Нужен повтор в сценарии с доступным player-объектом/позицией. |
| T02 | `obj:GetPassengerCount()` | INCONCLUSIVE | `LuaAPI.log:138-155` START, `candidate transport type=AMCV passenger_count=0`, `GetPassengerCount ok=true value=0 type=number`, `GetPassengers length=0 (cross-check at same moment)`, RESULT INCONCLUSIVE | Пустой транспорт (AMCV): count и длина списка согласованы (0==0) в момент чтения, но переходы пусто→загружено→после высадки не проверены. |
| T03 | `obj:GetPassengers()` | INCONCLUSIVE | `LuaAPI.log:140-141,146-147,156-159` `candidate AMCV passenger_count=0`, `list_type=table count=0`, RESULT INCONCLUSIVE | Возвращён пустой список для пустого транспорта; содержимое/безопасность элементов и поведение после высадки не проверены (нет пассажиров). |
| T04 | `obj:HealPassengers(amount)` | INCONCLUSIVE | `LuaAPI.log:142-143,148-149,160-161` RESULT `No passengers available to heal...` | Нет доступных пассажиров для лечения; дельта/кап/max HP/несколько пассажиров не проверены. |
| T07 | `obj:ChronoWarpTo(cellX, cellY)` | INCONCLUSIVE | `LuaAPI.log:172-177` `selected unit type=AMCV id=1127379 at (nil,nil)`, RESULT `Selected unit has no readable position` | Кандидат выбран (AMCV, метод доступен в тестовой логике), но позиция не прочитана; перенос/координаты/недопустимые координаты не проверены. Нужен юнит с читаемой позицией и валидным chrono-контекстом. |
| T08 | `Engine.SetVeterancyBar/GetVeterancyBar/SetVeterancyBarMode/GetVeterancyBarMode` | INCONCLUSIVE | `LuaAPI.log:180-229` APIs exist=true; `initial enabled=true(mode=2)`; `SetVeterancyBar(true)->true`, get true; режимы 0–3 set/get round-trip OK; `SetVeterancyBarMode(99)->false`; disable/get false; состояние восстановлено; RESULT INCONCLUSIVE | **Программно:** toggle/геттеры/режимы 0–3 и отклонение out-of-range отработали ожидаемо. **Не подтверждено:** визуальное отображение, прогресс при XP, уровни veterancy, эффект отключения на экране (ручная проверка). |
| T09 | `Engine.SetVeterancyXpPopups/GetVeterancyXpPopups` | INCONCLUSIVE | `LuaAPI.log:230-246` APIs exist=true; `initial value=true`; `set(true)->true/true get->true/true; set(false)->true/false get->true/false`; восстановление; RESULT INCONCLUSIVE | **Программно:** toggle/get корректны. **Не подтверждено:** появление попапов, значения, дубликаты/ложные срабатывания, множественные события XP (ручная проверка при получении опыта). |
| T10 | `Engine.SetCellLabel/ClearCellLabel/ClearCellLabels/GetCellLabelCount` | INCONCLUSIVE | `LuaAPI.log:247-272` APIs exist=true; `test cells: (10,10),(12,10)`; initial/after clear `count=0`; `set A ok=true ret=false; set B ok=true ret=false; count=0`; update/clear-one `ret=false,count=0`; `ClearCellLabels ok=true ret=0; final count=0`; RESULT INCONCLUSIVE | Вызовы API выполнены без Lua-ошибок, но `Set/Clear` вернули `false` и счётчик не увеличился для выбранных клеток (10,10/12,10) — вероятно клетки недоступны/невалидны в данном контексте. Также по реализации/API метки рендерятся только на клетках с crate overlay, визуализация не подтверждена. Нужен повтор на валидных клетках (в т.ч. crate-клетках). |

## Наблюдения по прогону
- Мод успешно загружен и выполнялся на протяжении сессии (`Mod timing [LuaAPI_030_Test]` в логе: ~0.00–0.01 ms avg, max 0.99–2.00 ms, тысячи вызовов) — критических ошибок/FAIL не зафиксировано.
- Все 10 тестов завершились как `INCONCLUSIVE` из-за отсутствия подходящих условий сценария (якорь/пассажиры/бомба/читаемая позиция/валидные label-клетки) и необходимости ручной визуальной проверки (T08–T10).
- **PASS не выставлялся:** программно подтверждённые под-проверки T08/T09 (и частично поведение API T10 без ошибок) недостаточны для полного PASS по критериям тест-плана без фактической визуальной/сценарной верификации.

## Примечания для последующих прогонов
- В `Evidence` указывать конкретные строки/фрагменты из `LuaAPI.log` (`[LuaAPI_030_Test][Txx] ...`), скриншоты/наблюдения (для визуальных тестов) и условия сценария.
- `PASS` ставить только при подтверждённом фактическом ожидаемом поведении (не по отсутствию ошибок).
- Использовать `INCONCLUSIVE`, если результат невозможно объективно подтвердить имеющейся инфраструктурой/сценарием.
- `FAIL` — при воспроизводимом неправильном поведении/ошибке с доказательствами.

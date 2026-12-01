# Pilot: TagClass / TriggerClass Lua bindings

## Итог (кратко)

- [ФАКТ] В ветке `pilot/trigger-tag` добавлены read-only биндинги: глобальные таблицы `Tag` / `Trigger` и userdata `LuaAPI.Tag` / `LuaAPI.Trigger` (13 + 11 методов), без новых `MH_CreateHook` и без патчей байтов.
- [ФАКТ] Стиль повторяет `bindings_house.cpp`: кэш `T* -> luaL_ref` (стабильное `==`), `nullptr`-проверки, `SEH __try/__except` вокруг каждого обращения к движку, очистка кэша в `ResetSession` до `lua_close`.
- [ФАКТ] Смещения полей закреплены `static_assert`-ами: TagClass `Type 0x24 / FirstTrigger 0x28 / InstanceCount 0x2C / DefaultCoords 0x30 / Destroyed 0x34 / IsExecuting 0x35`, TriggerClass `Type 0x24 / NextTrigger 0x28 / House 0x2C / Destroyed 0x30 / Timer 0x34 / OccuredEvents 0x40 / Enabled 0x44`; все совпали с `docs/ra2-classes-all.json` (offset-check.md).
- [ФАКТ] Сборка Release проходит; игра запущена через `Syringe` (Ares + Phobos + CnCNet-Spawner) и загрузчик `LMM.exe --attach=gamemd-spawn.exe`; карта `[2] Barrel` (в `.mmx` есть секция `[Tags]`).
- [ФАКТ] В `LuaAPI.log` биндинги отработали на живых данных: `Tag.GetCount()=2`, `Trigger.GetCount()=2`, поля тега/триггера прочитаны (`test-run.md`).
- [ФАКТ] Диагностика `0x70E1A0` добавлена отдельным коммитом: живые байты `E9 2E 95 E6 00 FF 90 84` (не ванильные — адрес уже перехвачен Phobos, `E9` = jmp) и одноразовая строка `GetPrimaryWeapon hook fired!`.
- [ВЫВОД] Пилот достиг цели: Lua-вызов биндингов реально доходит до `TagClass`/`TriggerClass` в работающей игре; схему можно тиражировать на остальные классы.
- [ВЫВОД] Краш `0xC00000FD` (stack overflow) → AV внутри `Ares.dll` сразу после загрузки Lua-скрипта воспроизводится и на старом (эталонном) `LuaAPI.dll` без мода — к биндингам отношения не имеет (test-run.md, «Не удалось проверить»).
- [ГИПОТЕЗА] Краш связан с текущей конфигурацией `spawn.ini`/сборкой Ares, а не с LuaAPI; для чистой проверки нужен прогон на «эталонном» стенде.

## Не удалось проверить

- Длительную работу матча с биндингами (тики после старта): процесс падает в Ares через ~0.03 с после загрузки скрипта, ещё до первого `Update`.
- Значения `Trigger:GetHouse()` на карте: вернулось `nil` (для map-триггеров это ожидаемо, но на триггере с владельцем не проверено).
- State-changing часть API (RaiseEvent, AddTrigger/RemoveTrigger и пр.) намеренно не биндилась и не тестировалась.

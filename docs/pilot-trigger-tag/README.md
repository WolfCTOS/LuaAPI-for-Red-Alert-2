# Pilot: TagClass / TriggerClass Lua bindings

- [ФАКТ] В ветке `pilot/trigger-tag`: таблицы `Tag`/`Trigger` (`GetCount`, `GetByIndex`) и userdata `LuaAPI.Tag`/`LuaAPI.Trigger` (13 + 11 read-only методов); без новых `MH_CreateHook` и патчей байтов.
- [ФАКТ] Стиль как в `bindings_house.cpp`: кэш `T* -> luaL_ref` (стабильное `==`), `nullptr`-проверки, `SEH` вокруг каждого дерефа, чистка кэша в `ResetSession` до `lua_close`.
- [ФАКТ] Смещения закреплены `static_assert`-ами и совпали с `ra2-classes-all.json` (offset-check.md), размеры 0x38 / 0x48.
- [ФАКТ] Исключены `RegisterEvent`, `GetFlags`, `HasGlobalSetOrClearedEvent`, `HasLocalSetOrClearedEvent` (внутри хуки Phobos) и все state-changing функции (design.md, §3).
- [ФАКТ] Сборка Release проходит; игра запущена Syringe (Ares + Phobos + Spawner) с инжектом через `LMM.exe --attach`, карта `[2] Barrel` с `[Tags]`.
- [ФАКТ] В `LuaAPI.log`: `Tag.GetCount()=2`, `Trigger.GetCount()=2`, поля тега/триггера прочитаны, `contains=true`, `Enabled=true` (test-run.md).
- [ФАКТ] Диагностика `0x70E1A0`: живые байты `E9 2E 95 E6 00 FF 90 84` (уже jmp Phobos) + `hook fired!`; отдельный коммит, поведение не менялось.
- [ВЫВОД] Цель пилота достигнута: Lua-вызов доходит до `TagClass`/`TriggerClass` в живой игре; схему можно тиражировать.
- [ВЫВОД] Падение `0xC00000FD`→AV в `Ares.dll+0x78457` сразу после загрузки скрипта воспроизводится на эталонной DLL без мода — к биндингам не относится.
- [ГИПОТЕЗА] Краш — свойство стенда (Ares + текущий `spawn.ini`).
- Не проверено: тики после старта, `GetHouse` у триггера с владельцем, ненулевой таймер.

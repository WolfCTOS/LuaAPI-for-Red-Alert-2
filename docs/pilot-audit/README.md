# pilot-audit — аудит пилота Tag/Trigger и краша Ares

Дата: 2026-12-01. Только чтение и анализ: игровые файлы, репозиторий и ветки не менялись, коммитов нет. Игра запускалась (см. baseline-run.md); изменённые ею логи восстановлены, каталог debug/snapshot-20261201-142038 удалён.

- [ФАКТ] `Ares.dll+0x78457` — не тело хука, а `test byte ptr [eax],0` внутри `_alloca_probe` (RVA `0x78430`–`0x7845B`), сразу за `ret` экспорта `Game_DialogFunc_Subtext_Propagate` (`0x76FE0`).
- [ФАКТ] Краш воспроизводится без `LuaAPI.dll` и без Lua-мода: `0xC00000FD`, затем AV по тому же `Ares.dll+0x78457`, выход `0xC0000005`.
- [ФАКТ] argv агента посимвольно совпадает с argv штатного лаунчера (`launcher.log`, 30.11 03:18); отличие одно — нет инжекта LuaAPI.
- [ВЫВОД] Ни LuaAPI, ни биндинги `TagClass`/`TriggerClass` к крашу отношения не имеют.
- [ФАКТ] Из 31 функции двух классов привязано 11; все 4 функции с хуками Phobos исключены.
- [ФАКТ] Копии `LuaAPI.dll` от 19.10.2026 нет ни в игре, ни в `build/`, ни в `Backup/`.
- [ГИПОТЕЗА] Стек `0xC00000FD` не восстановлен: дампа нет, отладчика в системе нет.

Файлы: [file-changes.md](file-changes.md), [crash-analysis.md](crash-analysis.md), [baseline-run.md](baseline-run.md), [bindings-audit.md](bindings-audit.md).

Не проверено: стек падения; запуск без Ares/Phobos; скирмиш через меню игры.

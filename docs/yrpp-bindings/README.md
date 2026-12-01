# YRpp bindings — generated read-only surface

[ФАКТ] `tools/classify_ra2_functions.py` classifies `docs/ra2-classes-all.json` into `classification.csv`; `tools/gen_bindings.py` emits `src/generated` + `include/LuaAPI/generated`.
[ФАКТ] `tools/binding_denylist.txt` blocks `HOOK_REACHABLE`/`UNKNOWN` and curated Phobos/Ares traps; no new hooks or byte patches.
[ФАКТ] Phase A only: fields + `SAFE_READ`, instance methods, scalar/pointer returns, <=3 scalar params; no `STATE_CHANGE`.
[ФАКТ] Every field uses `static_assert(offsetof(...))`; every class size uses `static_assert(sizeof(...))`; MSVC Release build passed.
[ФАКТ] `classification.csv`: 1360 funcs; `HOOK_REACHABLE` 634, `SAFE_READ` 91, `STATE_CHANGE` 524, `UNKNOWN` 111.
[ФАКТ] Generated surface: 54 classes, 1337 fields, 16 engine funcs; `coverage.md` / `coverage-data.json`.
[ФАКТ] Hooks scanned: `.syhks00` Ares.dll 1460 + Phobos.dll 1088 + CnCNet-Spawner.dll 342 = 2890; 2721 unique addresses.
[ФАКТ] Step2 checks passed: no denylisted func in `src/generated`; all 16 generated funcs `SAFE_READ`; 1337 fields static-asserted.
[ВЫВОД] `offset-check.md`, `risks.md`, `state-change.md`, `safe-read-whitelist-impact.md`; original `classification.csv` not overwritten by Step4.
[ВЫВОД] Phase B / `STATE_CHANGE` not started; owner decision required.
[ГИПОТЕЗА] Runtime in game not verified by this read-only build; no game launch, no game-file changes.

# state-change.md — STATE_CHANGE groups; Phase B not started

[ФАКТ] Current `classification.csv`: `STATE_CHANGE` 524; `HOOK_REACHABLE` 634; `SAFE_READ` 91; `UNKNOWN` 111; total 1360. `docs/yrpp-bindings/classification-summary.md:5`.
[ФАКТ] `STATE_CHANGE` is not emitted by `gen_bindings.py`; only `SAFE_READ` instance methods are bound. `tools/gen_bindings.py:246-291`. No Phase B.
[ВЫВОД] Owner must explicitly approve any Phase B; no new `MH_CreateHook`, no byte patches; no state-changing binding just because `STATE_CHANGE` is known.

## Groups

[ФАКТ] `name_kind` uses `STATE_NAME_PARTS`; `constructor/operator` separately. `tools/classify_ra2_functions.py:230-263`.
[ФАКТ] Non-stack memory writes: `writes field`; absolute writes: `writes global`; opaque string/buffer instructions: `opaque buffer/string instruction`. `tools/classify_ra2_functions.py:214-224,407-412`.
[ФАКТ] Propagation: callers of `STATE_CHANGE` become `STATE_CHANGE` (`calls STATE_CHANGE ...`). `tools/classify_ra2_functions.py:414-426`.
[ФАКТ] `HOOK_REACHABLE` has priority over `STATE_CHANGE`; reason may append `; also ...`. `tools/classify_ra2_functions.py:473-483`.
[ФАКТ] `UNKNOWN` is not `STATE_CHANGE`; it is not safe to bind.

### STATE_NAME_PARTS verbatim

```text
Add, Remove, Set, Create, Destroy, Delete, Load, Save, Process, Fire, Raise,
Start, Stop, Init, Reset, Clear, Insert, Append, Allocate, Free, Update,
Change, Toggle, Enable, Disable, Register, Unregister, Attach, Detach, Apply,
Execute, Perform, Run, Build, Place, Spawn, Destroy, Notify, Sync, Write, Read,
Copy, Move, Assign, Sort, Push, Pop, Put, Store, Bind, Call, Send, Post, Handle,
Kill, Die, Unload, Scan, Compute, Recalc, Refresh
```

[ФАКТ] `name_kind` checks `short.startswith(part)`, except `not short.startswith(part + "Flags")`, and `Get`/`Is`/`Has` break to getter check. `tools/classify_ra2_functions.py:243-257`. `STATE_NAME_PARTS` currently contains `Destroy` twice. Not a correctness proof.

## Phase B recommendation (not started)

[ВЫВОД] Do not start Phase B in this stage. If owner later approves:
- keep `tools/binding_denylist.txt`; exclude `HOOK_REACHABLE` and `UNKNOWN`; 
- audit indirect calls, vtable, no-size functions, external calls, `jump_outside`;
- audit ownership/lifetime/SEH; no raw state writes from Lua; 
- generate wrappers only after owner chooses exact `STATE_CHANGE` functions; 
- no new hooks or byte patches without separate owner decision (`RULES.md` §4); 
- no game run by agent; owner runs `LMM` smoke tests.

## Что не проверено

- `STATE_CHANGE` groups are read from `classification.csv`, not each row audited.
- `STATE_NAME_PARTS` matching is heuristic; `name` matching does not prove runtime mutation.
- Phase B not started; no state-changing Lua API added; no runtime verification.

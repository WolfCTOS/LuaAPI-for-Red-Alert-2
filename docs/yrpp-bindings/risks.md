# risks.md — ограничения classifier/generator

## Ошибки эвристики

[ФАКТ] `classify_ra2_functions.py` is conservative but not proof. `docs/yrpp-bindings/classification-summary.md:161-165`, `OPEN-ISSUES.md` §6.
[ФАКТ] `SAFE_READ` requires getter/predicate name + pure body + no hooks; any doubt should be `UNKNOWN`, but completeness is not guaranteed. `tools/classify_ra2_functions.py:1-17,463-504`.
[ГИПОТЕЗА] Heuristic false negatives (extra `UNKNOWN`) are safer than false `SAFE_READ`; actual false `SAFE_READ` cases are not proven absent.
[ФАКТ] `WRITE_MNEMONICS` is a blacklist, not a complete x86 write semantics model. `tools/classify_ra2_functions.py:122-127`. Step4 proposes read-whitelist + unknown->UNKNOWN, not applied. `safe-read-whitelist-impact.md`.
[ФАКТ] Linear sweep by function size can decode embedded data as instructions. `classification-summary.md:161-165`.
[ФАКТ] Conditional branches / exits outside body are ignored for reachability; only unconditional `jmp` outside known code is conservative. `tools/classify_ra2_functions.py:188-224`.
[ФАКТ] Functions with no size in `functions.csv` and no JSON size -> `UNKNOWN`. `tools/classify_ra2_functions.py:291-339,471-473`.
[ФАКТ] `STATE_CHANGE` propagation and purity are separate; `HOOK_REACHABLE` has priority. `tools/classify_ra2_functions.py:414-504`.

## Косвенные вызовы

[ФАКТ] `call [reg]`, `call [mem]`, `jmp [reg]`, `jmp [mem]` set `indirect` and make function `UNKNOWN`. `tools/classify_ra2_functions.py:194-223`.
[ФАКТ] Reachability to hooks follows direct known `call`/`jmp`, incl. `jmp trampolines`; indirect calls are not expanded. `tools/classify_ra2_functions.py:365-388`.
[ФАКТ] `external_call`, `jump_outside`, unknown targets -> `UNKNOWN`/non-pure. `tools/classify_ra2_functions.py:202-223,428-461`.
[ВЫВОД] `0 HOOK_REACHABLE` does not prove safety through indirect calls.

## Vtable

[ФАКТ] Vtable calls are indirect calls; they are not expanded. `docs/bindings-plan/pilot-gaps.md`, `OPEN-ISSUES.md` §6.
[ФАКТ] `HookSafety::Inspect` only inspects first 5 bytes for existing `E9`/`E8`/`FF`; it does not prove vtable safety. `src/hook_safety.h:29-64`. No new hooks added.
[ВЫВОД] `SAFE_READ` instance methods require YRpp declaration; virtual/indirect engine dispatch and Phobos/Ares hook reachability need separate review. Phase A does not bind state-changing virtuals.

## Hook overlap

[ФАКТ] 4 functions excluded because Phobos hook inside body; `TagTypeClass::GetFlags` excluded because it calls excluded `TriggerTypeClass::GetFlags`. `docs/bindings-plan/pilot-gaps.md` §1/§4; `tools/binding_denylist.txt`.
[ФАКТ] `HOOK_REACHABLE` worst-first. `tools/classify_ra2_functions.py:463-504`.

## Что не проверено

- No runtime proof in this read-only step; no game launch, no fresh runtime log.
- No complete disassembly/CFG recovery; no vtable reconstruction; no Ares/Phobos interop API.
- `UNKNOWN` rows are not audited individually here.
- Step4 read-whitelist is a proposal with a prototype count, not owner-approved implementation.

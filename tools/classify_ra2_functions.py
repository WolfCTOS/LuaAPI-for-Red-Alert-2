"""Classify every RA2/YRpp function in docs/ra2-classes-all.json.

Read-only: opens the game executables/plugins with read access only, writes
nothing except the CSV/markdown it is asked for.

Verdicts (one per (class, function) pair, worst first):
  HOOK_REACHABLE  a hook address from Ares/Phobos/Spawner `.syhks00` lies inside
                  the body of the function itself or of any function reachable
                  from it through direct call/jump edges (incl. jmp trampolines)
  STATE_CHANGE    name says so, body writes non-stack memory, or it calls a
                  function classified STATE_CHANGE
  SAFE_READ       getter/predicate by name AND provably pure by body analysis
  UNKNOWN         anything else: no size, indirect call, non-pure callee,
                  not a getter by name, opaque string/buffer instruction

Any doubt resolves to UNKNOWN, never to SAFE_READ.
"""

from __future__ import annotations

import argparse
import csv
import os
import struct
import sys
from collections import defaultdict, deque
from typing import Dict, List, Optional, Set, Tuple

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
DEFAULT_GAME_DIR = r"D:\Games\Red Alert 2 LuaAPI"
DEFAULT_DECOMP = r"D:\Games\RA2 Decomp test"
HOOK_DLLS = ("Ares.dll", "Phobos.dll", "CnCNet-Spawner.dll")

IMAGE_BASE = 0x400000

try:
    import capstone
    from capstone import Cs, CS_ARCH_X86, CS_MODE_32, CS_GRP_CALL, CS_GRP_JUMP
    from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG
except ImportError:  # pragma: no cover
    sys.exit("capstone is required: pip install capstone")

try:
    import pefile
except ImportError:  # pragma: no cover
    sys.exit("pefile is required: pip install pefile")


# --------------------------------------------------------------------------- PE


class Image:
    """Read-only view of a PE file: VA -> file offset, raw bytes."""

    def __init__(self, path: str) -> None:
        self.path = path
        self.data = open(path, "rb").read()
        self.pe = pefile.PE(data=self.data, fast_load=True)
        self.image_base = self.pe.OPTIONAL_HEADER.ImageBase
        self.sections = []
        for s in self.pe.sections:
            self.sections.append(
                (
                    self.image_base + s.VirtualAddress,
                    s.Misc_VirtualSize,
                    s.PointerToRawData,
                    s.SizeOfRawData,
                    s.Name.rstrip(b"\x00").decode("latin-1"),
                )
            )
        self.size_of_image = self.pe.OPTIONAL_HEADER.SizeOfImage
        self.highest = self.image_base + self.size_of_image

    def va_to_offset(self, va: int) -> Optional[int]:
        for start, vsize, raw_ptr, raw_size, _ in self.sections:
            if start <= va < start + max(vsize, raw_size):
                delta = va - start
                if delta < raw_size:
                    return raw_ptr + delta
        return None

    def read(self, va: int, size: int) -> Optional[bytes]:
        off = self.va_to_offset(va)
        if off is None:
            return None
        return self.data[off:off + size]

    def section_of(self, va: int) -> Optional[str]:
        for start, vsize, _, raw_size, name in self.sections:
            if start <= va < start + max(vsize, raw_size):
                return name
        return None


def read_hook_section(path: str) -> List[Tuple[int, int, str]]:
    """Parse a Syringe `.syhks00` section: hookdecl{addr,size,name*}."""
    img = Image(path)
    for s in img.pe.sections:
        if s.Name.rstrip(b"\x00") == b".syhks00":
            raw = s.get_data()
            hooks = []
            for i in range(0, len(raw) - 15, 16):
                addr, size, name_ptr = struct.unpack_from("<III", raw, i)
                if not addr or not name_ptr:
                    continue
                name = ""
                noff = img.va_to_offset(name_ptr)
                if noff is not None:
                    end = img.data.find(b"\x00", noff)
                    if end > 0:
                        name = img.data[noff:end].decode("latin-1", "replace")
                hooks.append((addr, size, name))
            return hooks
    return []


# ------------------------------------------------------------------- disasm


WRITE_MNEMONICS = {
    "mov", "movzx", "movsx", "movsxd", "add", "sub", "and", "or", "xor", "adc", "sbb",
    "inc", "dec", "not", "neg", "shl", "shr", "sal", "sar", "rol", "ror", "imul",
    "xchg", "stosb", "stosd", "stosw", "movsb", "movsd", "movsw", "movd", "movq",
    "fst", "fstp", "fld", "fild", "fistp", "fadd", "fsub", "fmul", "fdiv",
}


def disassemble(img: Image, addr: int, size: int, md: "Cs") -> List["capstone.CsInsn"]:
    code = img.read(addr, size)
    if not code:
        return []
    out = []
    for insn in md.disasm(code, addr):
        out.append(insn)
    return out


class Body:
    __slots__ = (
        "calls", "indirect", "writes_field", "writes_global", "opaque",
        "external_call", "jump_outside", "instr_count",
    )

    def __init__(self) -> None:
        self.calls: List[int] = []
        self.indirect = False
        self.writes_field: List[str] = []
        self.writes_global: List[str] = []
        self.opaque = False
        self.external_call: List[int] = []
        self.jump_outside: List[int] = []
        self.instr_count = 0


STACK_REGS = {"esp", "ebp"}


def analyse_body(img: Image, addr: int, size: int, md: "Cs", known: Set[int]) -> Body:
    b = Body()
    # Linear sweep with a dead zone: after `ret` or an unconditional `jmp` the
    # following bytes may be padding or another function's entry, so decoding
    # resumes only at a jump target seen earlier in this body.
    targets: Set[int] = set()
    dead = False
    pos = 0
    while pos < size:
        chunk = img.read(addr + pos, size - pos)
        if not chunk:
            break
        restart = False
        for insn in md.disasm(chunk, addr + pos):
            if dead and insn.address not in targets:
                pos = insn.address - addr + 1
                restart = True
                break
            dead = False
            _analyse_insn(img, insn, b, known, targets)
            if insn.mnemonic == "jmp" or insn.mnemonic.startswith("ret") or insn.mnemonic == "iret":
                dead = True
        if restart:
            continue
        break
    return b


def _analyse_insn(img: "Image", insn, b: Body, known: Set[int], targets: Set[int]) -> None:
    if True:
        b.instr_count += 1
        mnem = insn.mnemonic
        base_mnem = mnem.split()[-1]
        # control flow
        if insn.group(CS_GRP_CALL) or insn.group(CS_GRP_JUMP):
            is_call = bool(insn.group(CS_GRP_CALL))
            target = None
            for op in insn.operands:
                if op.type == X86_OP_IMM:
                    target = op.imm
                elif op.type in (X86_OP_MEM, X86_OP_REG):
                    b.indirect = True
            if target is not None:
                targets.add(target)
                if target in known:
                    b.calls.append(target)
                elif is_call:
                    # call into code we cannot analyse -> purity unknown
                    b.external_call.append(target)
                elif base_mnem == "jmp":
                    # unconditional tail jump outside the analysed set
                    b.jump_outside.append(target)
                # a conditional jump outside the body is just an exit
        # writes
        if insn.operands and insn.operands[0].type == X86_OP_MEM and base_mnem in WRITE_MNEMONICS:
            mem = insn.operands[0].mem
            base = insn.reg_name(mem.base) if mem.base else ""
            if base in STACK_REGS:
                pass  # stack write: fine
            elif not base:
                b.writes_global.append("%s [0x%08X]" % (mnem, mem.disp & 0xFFFFFFFF))
            else:
                b.writes_field.append("%s [%s+0x%X]" % (mnem, base, mem.disp & 0xFFFFFFFF))
        if base_mnem.startswith("rep") or base_mnem in ("stosb", "stosd", "movsb", "movsd"):
            b.opaque = True


# ---------------------------------------------------------------- classifier


STATE_NAME_PARTS = (
    "Add", "Remove", "Set", "Create", "Destroy", "Delete", "Load", "Save", "Process",
    "Fire", "Raise", "Start", "Stop", "Init", "Reset", "Clear", "Insert", "Append",
    "Allocate", "Free", "Update", "Change", "Toggle", "Enable", "Disable", "Register",
    "Unregister", "Attach", "Detach", "Apply", "Execute", "Perform", "Run", "Build",
    "Place", "Spawn", "Destroy", "Notify", "Sync", "Write", "Read", "Copy", "Move",
    "Assign", "Sort", "Push", "Pop", "Put", "Store", "Bind", "Call", "Send", "Post",
    "Handle", "Kill", "Die", "Unload", "Scan", "Compute", "Recalc", "Refresh",
)

GETTER_PREFIXES = ("Get", "Is", "Has", "Can", "Should", "Are", "Was", "Exists", "Contains")


def name_kind(name: str, is_ctor: bool) -> str:
    """'state' / 'getter' / 'other' from the function name alone."""
    short = name.split("::")[-1]
    if is_ctor:
        return "state"
    for part in STATE_NAME_PARTS:
        if short.startswith(part) and not short.startswith(part + "Flags"):
            # "Get"+"..." never starts with a state verb first, checked below
            if short.startswith("Get") or short.startswith("Is") or short.startswith("Has"):
                break
            return "state"
    for pref in GETTER_PREFIXES:
        if short.startswith(pref):
            return "getter"
    return "other"


def is_ctor(name: str) -> bool:
    short = name.split("::")[-1]
    cls = name.split("::")[0]
    return short == cls or short == "~" + cls or short.startswith("operator")


def classify(args: argparse.Namespace) -> int:
    import json

    game_dir = args.game_dir
    exe_path = os.path.join(game_dir, args.exe)
    if not os.path.exists(exe_path):
        sys.exit("executable not found: %s" % exe_path)

    img = Image(exe_path)
    print("[ФАКТ] exe: %s (image base 0x%08X, %d sections, size 0x%X)"
          % (exe_path, img.image_base, len(img.sections), img.size_of_image))

    # --- hooks -------------------------------------------------------------
    hooks: Dict[int, Tuple[int, str]] = {}
    for dll in HOOK_DLLS:
        path = os.path.join(game_dir, dll)
        if not os.path.exists(path):
            print("[!] missing plugin: %s" % path)
            continue
        got = read_hook_section(path)
        print("[ФАКТ] %s: %d hook entries in .syhks00" % (dll, len(got)))
        for addr, size, name in got:
            hooks.setdefault(addr, (size, dll))
    print("[ФАКТ] unique hook addresses (Ares+Phobos+Spawner): %d" % len(hooks))

    # --- sizes -------------------------------------------------------------
    funcs_csv = os.path.join(args.decomp, "data", "functions.csv")
    sizes: Dict[int, int] = {}
    if os.path.exists(funcs_csv):
        with open(funcs_csv, encoding="utf-8") as fh:
            for row in csv.DictReader(fh):
                try:
                    sizes[int(row["address"], 16)] = int(row["size"])
                except (KeyError, ValueError):
                    continue
        print("[ФАКТ] functions.csv sizes: %d" % len(sizes))
    else:
        print("[!] functions.csv not found, using JSON sizes only")

    data = json.load(open(args.json, encoding="utf-8"))
    classes = data["classes"]

    # function universe: every function we may need to walk through
    pairs: List[Tuple[str, dict]] = []
    for cls in sorted(classes):
        for fn in classes[cls]["functions"]:
            pairs.append((cls, fn))

    def size_of(fn: dict) -> Optional[int]:
        s = fn.get("size")
        if s:
            return int(s)
        return sizes.get(int(fn["address_dec"]))

    known: Set[int] = set(sizes)
    for _, fn in pairs:
        known.add(int(fn["address_dec"]))

    # --- body analysis -----------------------------------------------------
    md = Cs(CS_ARCH_X86, CS_MODE_32)
    md.detail = True

    bodies: Dict[int, Body] = {}
    for addr in sorted(known):
        size = sizes.get(addr)
        if size is None:
            for _, fn in pairs:
                if int(fn["address_dec"]) == addr:
                    size = fn.get("size")
                    break
        if not size:
            continue
        bodies[addr] = analyse_body(img, addr, size, md, known)
    print("[ФАКТ] bodies analysed: %d" % len(bodies))

    # function extent -> address, for hook containment checks
    extents: Dict[int, Tuple[int, int]] = {}
    for addr, b in bodies.items():
        size = sizes.get(addr)
        if size is None:
            for _, fn in pairs:
                if int(fn["address_dec"]) == addr:
                    size = int(fn["size"] or 0)
                    break
        extents[addr] = (addr, addr + (size or 0))

    def hook_in(addr: int) -> Optional[Tuple[int, int, str]]:
        lo, hi = extents.get(addr, (addr, addr))
        for haddr, (hsize, dll) in hooks.items():
            if lo <= haddr < hi:
                return (haddr, hsize, dll)
        return None

    own_hook: Dict[int, Tuple[int, int, str]] = {}
    for addr in bodies:
        h = hook_in(addr)
        if h:
            own_hook[addr] = h

    # --- forward reachability ---------------------------------------------
    reachable_hook: Dict[int, Tuple[int, int, str]] = {}
    for addr in bodies:
        if addr in own_hook:
            reachable_hook[addr] = own_hook[addr]
            continue
        seen = {addr}
        queue = deque([addr])
        hit = None
        while queue and hit is None:
            cur = queue.popleft()
            b = bodies.get(cur)
            if b is None:
                continue
            for tgt in b.calls:
                if tgt in seen:
                    continue
                seen.add(tgt)
                if tgt in own_hook:
                    hit = own_hook[tgt]
                    break
                queue.append(tgt)
        if hit:
            reachable_hook[addr] = hit

    # --- name-based verdict seed ------------------------------------------
    names: Dict[int, List[str]] = defaultdict(list)
    for cls, fn in pairs:
        names[int(fn["address_dec"])].append(fn["name"])

    state_reason: Dict[int, str] = {}
    for addr, b in bodies.items():
        fn_names = names.get(addr, [])
        for n in fn_names:
            if is_ctor(n):
                state_reason[addr] = "constructor/operator: %s" % n
                break
            if name_kind(n, False) == "state":
                state_reason[addr] = "name: %s" % n
                break
        if addr in state_reason:
            continue
        if b.writes_field:
            state_reason[addr] = "writes field: %s" % b.writes_field[0]
        elif b.writes_global:
            state_reason[addr] = "writes global: %s" % b.writes_global[0]
        elif b.opaque:
            state_reason[addr] = "opaque buffer/string instruction (%s)" % "rep"

    # propagate: callers of STATE_CHANGE become STATE_CHANGE
    callers: Dict[int, List[int]] = defaultdict(list)
    for addr, b in bodies.items():
        for tgt in b.calls:
            callers[tgt].append(addr)
    queue = deque(state_reason)
    while queue:
        cur = queue.popleft()
        for caller in callers.get(cur, ()):
            if caller in state_reason:
                continue
            state_reason[caller] = "calls STATE_CHANGE 0x%08X" % cur
            queue.append(caller)

    # --- purity (for SAFE_READ) -------------------------------------------
    # A function is pure when it has no writes, no indirect/unknown calls and
    # every known callee is pure.  Computed as a greatest fixpoint.
    impure: Dict[int, str] = {}
    for addr, b in bodies.items():
        if b.indirect:
            impure[addr] = "indirect call/jump"
        elif b.external_call:
            impure[addr] = "call outside analysed code 0x%08X" % b.external_call[0]
        elif b.jump_outside:
            impure[addr] = "jmp outside analysed code 0x%08X" % b.jump_outside[0]
        elif b.writes_field:
            impure[addr] = "writes memory %s" % b.writes_field[0]
        elif b.writes_global:
            impure[addr] = "writes global %s" % b.writes_global[0]
        elif b.opaque:
            impure[addr] = "opaque buffer/string instruction"
        elif not b.instr_count:
            impure[addr] = "empty/undecodable body"
    callees: Dict[int, Set[int]] = {a: set(b.calls) for a, b in bodies.items()}
    changed = True
    hops = 0
    while changed:
        changed = False
        hops += 1
        for addr, targets in callees.items():
            if addr in impure:
                continue
            for tgt in targets:
                if tgt in impure:
                    impure[addr] = "calls non-pure 0x%08X (%s)" % (tgt, impure[tgt])
                    changed = True
                    break
    print("[ФАКТ] purity fixpoint passes: %d" % hops)

    # --- verdicts ----------------------------------------------------------
    rows = []
    summary: Dict[str, int] = defaultdict(int)
    for cls, fn in pairs:
        addr = int(fn["address_dec"])
        name = fn["name"]
        short = name.split("::")[-1]

        if size_of(fn) is None or addr not in bodies:
            verdict, reason = "UNKNOWN", "no size in functions.csv and JSON"
        elif addr in reachable_hook:
            haddr, hsize, dll = reachable_hook[addr]
            if addr in own_hook:
                verdict = "HOOK_REACHABLE"
                reason = "hook 0x%08X (%s, %d bytes) inside own body" % (haddr, dll, hsize)
            else:
                verdict = "HOOK_REACHABLE"
                reason = "reaches hook 0x%08X (%s) through direct calls" % (haddr, dll)
            if addr in state_reason:
                reason += "; also %s" % state_reason[addr]
        elif addr in state_reason:
            verdict, reason = "STATE_CHANGE", state_reason[addr]
        elif name_kind(name, is_ctor(name)) != "getter":
            verdict = "UNKNOWN"
            reason = "name is not a getter/predicate"
            if addr not in bodies:
                reason = "no body"
        elif addr in impure:
            verdict, reason = "UNKNOWN", "impure body: %s" % impure[addr]
        else:
            verdict, reason = "SAFE_READ", "getter/predicate, pure body, no hooks"

        rows.append(
            {
                "class": cls,
                "function": name,
                "address": fn["address"],
                "verdict": verdict,
                "reason": reason.replace(";", ","),
            }
        )
        summary[verdict] += 1

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    with open(args.out, "w", encoding="utf-8", newline="") as fh:
        w = csv.DictWriter(fh, fieldnames=["class", "function", "address", "verdict", "reason"])
        w.writeheader()
        for r in rows:
            w.writerow(r)
    print("[ФАКТ] wrote %s (%d rows)" % (args.out, len(rows)))
    print("[ФАКТ] verdicts: %s" % dict(sorted(summary.items())))

    # --- per-class summary -------------------------------------------------
    per_class: Dict[str, Dict[str, int]] = defaultdict(lambda: defaultdict(int))
    for r in rows:
        per_class[r["class"]][r["verdict"]] += 1
        per_class[r["class"]]["total"] += 1
    with open(args.summary, "w", encoding="utf-8") as fh:
        fh.write("# classification: сводка по классам\n\n")
        fh.write("Сгенерировано `tools/classify_ra2_functions.py` "
                 "(`--json %s`).\n\n" % os.path.relpath(args.json, ROOT).replace("\\", "/"))
        fh.write("[ФАКТ] Всего функций в каталоге: **%d**; вердиктов: %s.\n\n"
                 % (len(rows), ", ".join("%s %d" % kv for kv in sorted(summary.items()))))
        fh.write("[ФАКТ] Хуков в наборе: %d уникальных адресов из `.syhks00` "
                 "%s.\n\n" % (len(hooks), ", ".join(HOOK_DLLS)))
        fh.write("| класс | всего | SAFE_READ | STATE_CHANGE | HOOK_REACHABLE | UNKNOWN |\n")
        fh.write("|---|---|---|---|---|---|\n")
        for cls in sorted(per_class):
            c = per_class[cls]
            fh.write("| %s | %d | %d | %d | %d | %d |\n" % (
                cls, c["total"], c["SAFE_READ"], c["STATE_CHANGE"],
                c["HOOK_REACHABLE"], c["UNKNOWN"]))
        fh.write("\n## Что не проверено\n\n")
        fh.write("- Косвенные вызовы (`call [reg]`, vtable) не разворачиваются: функция с ними "
                 "помечена UNKNOWN, но её собственные чистые ветки не оценены.\n")
        fh.write("- Линейный дизассемблер по границам функций из `functions.csv`: данные "
                 "внутри тела могут дать ложные «инструкции».\n")
        fh.write("- Достижимость считается только по прямым `call`/`jmp` и не учитывает "
                 "переходы через указатели в таблицах.\n")
    print("[ФАКТ] wrote %s" % args.summary)

    write_denylist(args.denylist, rows)
    return 0


CURATED_DENY = [
    ("TriggerClass::RegisterEvent", "0x007264C0",
     "hook 0x00726577 (Phobos) inside own body; docs/bindings-plan/pilot-gaps.md §1"),
    ("TriggerTypeClass::GetFlags", "0x007271E0",
     "hook 0x007271F9 (Phobos) inside own body; pilot-gaps.md §1"),
    ("TriggerTypeClass::HasGlobalSetOrClearedEvent", "0x00727010",
     "hook 0x00727024 (Phobos) inside own body; pilot-gaps.md §1"),
    ("TriggerTypeClass::HasLocalSetOrClearedEvent", "0x00727050",
     "hook 0x00727064 (Phobos) inside own body; pilot-gaps.md §1"),
    ("TagTypeClass::GetFlags", "0x006E61F0",
     "calls 0x007271E0 at +0x10 (the excluded TriggerTypeClass::GetFlags); pilot-gaps.md §4"),
]


def write_denylist(path: str, rows: List[dict]) -> None:
    """Every name the generator must never bind, each with its reason."""
    seen = set()
    lines = [
        "# binding denylist - written by tools/classify_ra2_functions.py, read by tools/gen_bindings.py",
        "#",
        "# Format: Class::Function | address | reason",
        "#",
        "# Section 1: hand-picked entries. Four functions have a Phobos hook inside",
        "# their body and TagTypeClass::GetFlags calls one of them transitively.",
    ]
    for name, addr, reason in CURATED_DENY:
        lines.append("%s | %s | %s" % (name, addr, reason))
        seen.add(name)
    lines.append("#")
    lines.append("# Section 2: every HOOK_REACHABLE and UNKNOWN verdict from classification.csv.")
    deny_rows = [r for r in rows if r["verdict"] in ("HOOK_REACHABLE", "UNKNOWN")]
    deny_rows.sort(key=lambda r: (r["class"], r["function"]))
    for r in deny_rows:
        if r["function"] in seen:
            continue
        lines.append("%s | %s | %s: %s" % (r["function"], r["address"], r["verdict"], r["reason"]))
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")
    print("[ФАКТ] wrote %s (%d entries)" % (path, len(lines) - 6))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--json", default=os.path.join(ROOT, "docs", "ra2-classes-all.json"))
    ap.add_argument("--game-dir", default=DEFAULT_GAME_DIR)
    ap.add_argument("--exe", default="gamemd-spawn.exe")
    ap.add_argument("--decomp", default=DEFAULT_DECOMP)
    ap.add_argument("--out", default=os.path.join(ROOT, "docs", "yrpp-bindings", "classification.csv"))
    ap.add_argument("--summary", default=os.path.join(ROOT, "docs", "yrpp-bindings", "classification-summary.md"))
    ap.add_argument("--denylist", default=os.path.join(ROOT, "tools", "binding_denylist.txt"))
    return classify(ap.parse_args())


if __name__ == "__main__":
    sys.exit(main())

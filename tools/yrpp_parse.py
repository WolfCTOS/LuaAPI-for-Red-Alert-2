"""Read-only parser for the YRpp headers in third_party/YRpp.

Used by tools/classify_ra2_functions.py and tools/gen_bindings.py so that
generated bindings never invent a class, member or function name: every name
they emit is looked up here first.  Nothing in this module writes to disk.
"""

from __future__ import annotations

import glob
import os
import re
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Tuple

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
YRPP_DIR = os.path.join(ROOT, "third_party", "YRpp")


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    return text


def _brace_block(text: str, start: int) -> Tuple[str, int]:
    i = text.find("{", start)
    if i < 0:
        return "", len(text)
    depth = 0
    for j in range(i, len(text)):
        ch = text[j]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return text[i + 1:j], j
    return "", len(text)


CLASS_RE = re.compile(
    r"\b(class|struct)\s+((?:NOVTABLE\s+|YRPP_[A-Z_]+\s+|[A-Z][A-Z_]*_API\s+)*)(\w+)\s*(?::([^{;]*))?\{"
)
JMP_RE = re.compile(
    r"([\w:\*&<>\s]*?)\b(\w+)\s*\(([^;{)]*(?:\([^;{)]*\)[^;{)]*)*)\)\s*(?:const\s*)?"
    r"(?:override\s*)?(?:\{\s*)?(JMP_THIS|JMP_STD)\(\s*(0x[0-9A-Fa-f]+)[uU]?\s*\)",
    re.S,
)
REFERENCE_RE = re.compile(r"DEFINE_REFERENCE\(\s*([^,]+?)\s*,\s*(\w+)\s*,\s*(0x[0-9A-Fa-f]+)[uU]?\s*\)")


@dataclass
class Method:
    name: str
    ret: str
    params: List[Tuple[str, str]]  # (type, name)
    address: int  # absolute VA from JMP_THIS/JMP_STD
    is_static: bool
    raw_params: str


@dataclass
class YrppClass:
    name: str
    header: str
    kind: str
    bases: List[str]
    fields: Dict[str, str] = field(default_factory=dict)  # member -> declared type
    methods: List[Method] = field(default_factory=list)
    references: Dict[str, Tuple[str, int]] = field(default_factory=dict)  # name -> (type, VA)


def _split_params(raw: str) -> List[Tuple[str, str]]:
    raw = raw.strip()
    if not raw or raw == "void":
        return []
    out = []
    depth = 0
    cur = ""
    for ch in raw:
        if ch in "<(":
            depth += 1
        elif ch in ">)":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    out.append(cur)
    params = []
    for p in out:
        p = " ".join(p.split())
        if not p:
            continue
        m = re.match(r"(.+?)\s*(\w+)\s*$", p)
        if m:
            params.append((m.group(1), m.group(2)))
        else:
            params.append((p, ""))
    return params


def _parse_fields(body: str, default_access: str = "public") -> Dict[str, str]:
    """Own public non-static data members, name -> declared type (best effort).

    Non-public members are dropped: offsetof() on them does not compile, and
    YRpp hides padding there, so nothing bindable lives behind those labels.
    """
    fields: Dict[str, str] = {}
    access = default_access
    # Statements at brace depth 0 of the class body only.  A member declaration
    # ends at ';' or at the '}' that closes an inline body, because YRpp writes
    # many methods as `{ JMP_THIS(0x...); }` and some macros without a ';'.
    depth = 0
    stmt = ""
    stmts = []
    access_of = []
    for ch in body:
        if ch in "{(":
            depth += 1
        elif ch in "})":
            depth -= 1
        if ch == ":" and depth == 0 and stmt.strip() in ("public", "protected", "private"):
            access = stmt.strip()
            stmt = ""
            continue
        end = (ch == ";" and depth == 0) or (ch == "}" and depth == 0)
        if end:
            if ch == "}":
                stmt += ch
            stmts.append((stmt, access))
            stmt = ""
        elif depth >= 0:
            stmt += ch
    for s, access in stmts:
        s = " ".join(s.split())
        if not s or access != "public":
            continue
        if s.startswith("PROTECTED_PROPERTY"):
            continue  # the macro itself makes the member protected: not offsetof-able
        # drop leftover access specifiers glued to the front of a declaration
        s = re.sub(r"^(?:(?:public|protected|private)\s*:\s*)+", "", s)
        if "(" in s or "}" in s:
            continue
        if re.match(r"^(virtual|static|typedef|using|friend|template|explicit)\b", s):
            continue
        # bitfields / arrays: strip trailing bit width and array dims for the name
        s2 = re.sub(r"\s*:\s*\d+\s*$", "", s)
        m = re.match(r"^([A-Za-z_][\w:<>,\s\*&\[\]]*?)\s+(\*{0,2}\w+)\s*(\[[^\]]*\])*$", s2)
        if not m:
            continue
        typ = m.group(1).strip()
        name = m.group(2).lstrip("*").strip()
        if not re.match(r"^\w+$", name):
            continue
        if name in ("return", "public", "private", "protected"):
            continue
        fields[name] = typ
    return fields


class Yrpp:
    def __init__(self) -> None:
        self.classes: Dict[str, YrppClass] = {}
        self.by_address: Dict[int, List[Tuple[str, Method]]] = {}
        self.enums: set[str] = set()
        self.typedefs: Dict[str, str] = {}
        self._load()

    def _load(self) -> None:
        paths = sorted(glob.glob(os.path.join(YRPP_DIR, "**", "*.h"), recursive=True))
        for path in paths:
            try:
                raw = open(path, encoding="utf-8", errors="ignore").read()
            except OSError:
                continue
            text = strip_comments(raw)
            header = os.path.relpath(path, YRPP_DIR).replace(os.sep, "/")
            for m in CLASS_RE.finditer(text):
                name = m.group(3)
                body, _ = _brace_block(text, m.start())
                bases = []
                if m.group(4):
                    for b in m.group(4).split(","):
                        b = re.sub(r"\b(public|private|protected|virtual)\b", " ", b)
                        b = b.strip()
                        b = re.sub(r"<.*", "", b).strip()
                        if b:
                            bases.append(b)
                cls = self.classes.get(name)
                if cls is None:
                    cls = YrppClass(name=name, header=header, kind=m.group(1), bases=bases)
                    self.classes[name] = cls
                for fname, ftype in _parse_fields(body, "public" if m.group(1) == "struct" else "private").items():
                    cls.fields.setdefault(fname, ftype)
                for ref in REFERENCE_RE.finditer(body):
                    cls.references[ref.group(2)] = (ref.group(1).strip(), int(ref.group(3), 16))
                for jm in JMP_RE.finditer(body):
                    ret = " ".join(jm.group(1).split())
                    mname = jm.group(2)
                    if mname in ("if", "while", "for", "switch", "return"):
                        continue
                    addr = int(jm.group(5), 16)
                    meth = Method(
                        name=mname,
                        ret=ret,
                        params=_split_params(jm.group(3)),
                        address=addr,
                        is_static=(jm.group(4) == "JMP_STD"),
                        raw_params=jm.group(3),
                    )
                    if any(x.address == addr and x.name == meth.name for x in cls.methods):
                        continue
                    cls.methods.append(meth)
                    self.by_address.setdefault(addr, []).append((name, meth))
            for em in re.finditer(r"\benum\s+(?:class\s+)?(\w+)", text):
                self.enums.add(em.group(1))
            for td in re.finditer(r"\btypedef\s+([^;{}]+?)\s+(\w+)\s*;", text):
                self.typedefs[td.group(2)] = " ".join(td.group(1).split())

    def methods_by_address(self, addr: int) -> List[Tuple[str, Method]]:
        return self.by_address.get(addr, [])

    def field_names(self, cls: str) -> Dict[str, str]:
        c = self.classes.get(cls)
        return c.fields if c else {}

    def entry_array(self, cls: str) -> Optional[Tuple[str, int]]:
        """(element class, VA) when the class has a DEFINE_REFERENCE DynamicVector array."""
        c = self.classes.get(cls)
        if not c:
            return None
        for name, (typ, va) in c.references.items():
            if name != "Array":
                continue
            m = re.match(r"DynamicVectorClass<\s*(?:class\s+)?(\w+)\s*\*\s*>", typ)
            if m:
                return (m.group(1), va)
        return None


if __name__ == "__main__":
    y = Yrpp()
    print("classes:", len(y.classes), "methods:", len(y.by_address), "enums:", len(y.enums))
    print("TagClass fields:", sorted(y.field_names("TagClass")))

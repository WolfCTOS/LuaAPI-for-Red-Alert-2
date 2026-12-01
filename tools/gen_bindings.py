"""Generate read-only YRpp bindings from docs/ra2-classes-all.json.

Phase A only: field reads and SAFE_READ functions (see
docs/yrpp-bindings/classification.csv).  Every name emitted here is looked up
in the YRpp headers first, every field offset is pinned with `static_assert`,
and every function is checked against tools/binding_denylist.txt.

Outputs (all inside the repository):
  include/LuaAPI/generated/support.hpp
  include/LuaAPI/generated/metas.hpp
  include/LuaAPI/generated/bindings_generated.hpp
  src/generated/bindings_generated.cpp
  src/generated/bindings_generated_NN.cpp
  docs/yrpp-bindings/coverage-data.json   (input for coverage.md)
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import re
import sys
from collections import defaultdict
from typing import Dict, List, Optional, Tuple

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from yrpp_parse import ROOT, Yrpp  # noqa: E402

INT_TYPES = {
    "int", "unsigned int", "DWORD", "LONG", "BYTE", "byte", "WORD",
    "unsigned short", "short", "char", "signed int", "unsigned char",
    "signed char", "ULONG", "UINT", "USHORT", "UCHAR", "unsigned long", "long",
    "DWORD_PTR", "intptr_t", "size_t", "__int64", "unsigned __int64",
}
BOOL_TYPES = {"_Bool", "bool", "BOOL"}
FLOAT_TYPES = {"float", "double"}

CXX_KEYWORDS = {
    "class", "struct", "union", "enum", "operator", "new", "delete", "this",
    "template", "typename", "namespace", "default", "register", "auto",
}

# Classes bound by hand elsewhere in src/ (a second metatable for the same
# pointer would give Lua two identities for one object) and classes the task
# explicitly asks to hand out as nil/true instead of objects.
HAND_BOUND = {
    "HouseClass": "src/bindings_house.cpp (LuaAPI.House)",
    "TechnoClass": "src/bindings_techno.cpp (LuaAPI.Techno)",
    "TagClass": "src/bindings_tag_trigger.cpp (LuaAPI.Tag)",
    "TriggerClass": "src/bindings_tag_trigger.cpp (LuaAPI.Trigger)",
}
CLASS_DENY = {
    "TEventClass": "event dispatch: хуки Ares/Phobos в обработке событий; по ТЗ отдаётся nil/true",
    "TActionClass": "action dispatch: хуки Ares/Phobos в обработке действий; по ТЗ отдаётся nil/true",
    "IsometricTileClass": "third_party/YRpp/IsometricTileClass.h не компилируется: Draw() объявлен const override, "
                          "а ObjectClass::Draw не const (error C3668); класс исключён из сборки целиком",
}

# Field types that are pointers to engine-owned strings: reading them is safe but
# the lifetime is the engine's, so they are not exposed as opaque pointers.
STRING_POINTERS = {"char", "wchar_t", "signed char", "unsigned char"}

SKIP_FIELD_PREFIXES = ("padding_", "unknown_", "unused_", "zero_", "__")


def ptr_target(typ: str) -> Optional[str]:
    m = re.match(r"^(?:const\s+)?(?:class\s+|struct\s+)?(\w+)\s*\*\s*$", typ.strip())
    return m.group(1) if m else None


def field_kind(typ: str) -> str:
    t = typ.strip()
    if t in BOOL_TYPES:
        return "bool"
    if t in INT_TYPES:
        return "int"
    if t in FLOAT_TYPES:
        return "float"
    return "other"


def load_denylist(path: str) -> Dict[str, str]:
    denied: Dict[str, str] = {}
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            parts = [p.strip() for p in line.split("|")]
            denied[parts[0]] = parts[-1] if len(parts) > 1 else "denylisted"
    return denied


def load_classification(path: str) -> Dict[Tuple[str, str], Tuple[str, str]]:
    """(function, address) -> (verdict, reason): one class can declare two
    overloads under the same name at different addresses."""
    out: Dict[Tuple[str, str], Tuple[str, str]] = {}
    with open(path, encoding="utf-8") as fh:
        for row in csv.DictReader(fh):
            out[(row["function"], row["address"])] = (row["verdict"], row["reason"])
    return out


class Generator:
    def __init__(self, args: argparse.Namespace) -> None:
        self.args = args
        self.data = json.load(open(args.json, encoding="utf-8"))
        self.classes: Dict[str, dict] = self.data["classes"]
        self.yrpp = Yrpp()
        self.denied = load_denylist(args.denylist)
        self.verdicts = load_classification(args.classification)
        for must in (
            "TriggerClass::RegisterEvent",
            "TriggerTypeClass::GetFlags",
            "TriggerTypeClass::HasGlobalSetOrClearedEvent",
            "TriggerTypeClass::HasLocalSetOrClearedEvent",
            "TagTypeClass::GetFlags",
        ):
            if must not in self.denied:
                sys.exit("denylist is missing the required entry %s" % must)
        self.bound: List[str] = []
        self.roots: List[str] = []
        self.fields: Dict[str, List[Tuple[str, str, int, str]]] = {}
        self.funcs: Dict[str, List[dict]] = {}
        self.coverage: Dict[str, dict] = {}

    # ------------------------------------------------------------- selection
    def bindable_fields(self, cls: str) -> List[Tuple[str, str, int, str]]:
        """(name, type, offset, kind) for members this generator can emit."""
        out: List[Tuple[str, str, int, str]] = []
        if cls not in self.classes:
            return out  # pointer target that has no entry in ra2-classes-all.json
        yc = self.yrpp.classes.get(cls)
        if yc is None:
            return out
        json_fields = {f["name"]: f for f in self.classes[cls]["fields"]}
        for name, ftype in yc.fields.items():
            f = json_fields.get(name)
            if f is None:
                continue  # member not in the JSON layout: nothing to assert against
            if name.startswith(SKIP_FIELD_PREFIXES) or name in CXX_KEYWORDS:
                continue
            if not re.match(r"^[A-Za-z_]\w*$", name):
                continue
            kind = field_kind(f["type"])
            if kind == "other":
                tgt = ptr_target(f["type"])
                if tgt is None:
                    continue
                if tgt in STRING_POINTERS:
                    continue  # string of unknown ownership: not an object, not an int
                kind = "ptr:" + tgt
            out.append((name, f["type"], int(f["offset"]), kind))
        out.sort(key=lambda f: f[2])
        return out

    def usable(self, cls: str) -> bool:
        return (
            cls in self.classes
            and cls in self.yrpp.classes
            and cls not in HAND_BOUND
            and cls not in CLASS_DENY
            and bool(self.bindable_fields(cls))
        )

    def select(self) -> None:
        roots = [c for c in sorted(self.classes) if self.yrpp.entry_array(c) and self.usable(c)]
        bound = set(roots)
        frontier = list(roots)
        while frontier:
            nxt = []
            for cls in frontier:
                for _, _, _, kind in self.bindable_fields(cls):
                    if not kind.startswith("ptr:"):
                        continue
                    tgt = kind[4:]
                    if tgt in bound or not self.usable(tgt):
                        continue
                    bound.add(tgt)
                    nxt.append(tgt)
            frontier = nxt
        self.roots = sorted(roots)
        self.bound = sorted(bound)
        print("[gen] bound classes: %d (enumeration roots: %d)" % (len(self.bound), len(self.roots)))

    # ------------------------------------------------------------- functions
    def select_functions(self) -> None:
        for cls in self.bound:
            chosen: List[dict] = []
            skipped: Dict[str, List[str]] = defaultdict(list)
            used_lua = {"Get" + f[0] for f in self.bindable_fields(cls)}
            used_c: set = set()
            for fn in self.classes[cls]["functions"]:
                got, why = self._function(cls, fn)
                if not got:
                    skipped[why.split(":")[0]].append(fn["name"])
                    continue
                short = got["short"]
                lua_name = short
                n = 2
                while lua_name in used_lua:
                    lua_name = "%s_%d" % (short, n)
                    n += 1
                used_lua.add(lua_name)
                cname = "%s__fn_%s" % (cls, short)
                if cname in used_c:
                    cname = "%s__fn_%s_%X" % (cls, short, got["address"])
                used_c.add(cname)
                got["lua_name"] = lua_name
                got["cname"] = cname
                chosen.append(got)
            self.funcs[cls] = chosen

            skipped_fields = []
            yc = self.yrpp.classes[cls]
            for f in self.classes[cls]["fields"]:
                n = f["name"]
                if n.startswith(SKIP_FIELD_PREFIXES):
                    continue
                if n not in yc.fields:
                    skipped_fields.append([n, f["type"], "member not found in the YRpp header"])
            for name, ftype in yc.fields.items():
                if name in {g[0] for g in self.bindable_fields(cls)}:
                    continue
                jf = next((f for f in self.classes[cls]["fields"] if f["name"] == name), None)
                if jf is None:
                    continue
                skipped_fields.append([name, ftype, "non-scalar / non-bindable type"])

            entry = self.yrpp.entry_array(cls)
            self.coverage[cls] = {
                "size": self.classes[cls].get("size"),
                "fields": len(self.bindable_fields(cls)),
                "functions": len(chosen),
                "entry": {"element": entry[0], "address": entry[1], "bound": entry[0] in self.bound}
                if entry else None,
                "fields_list": [f[0] for f in self.bindable_fields(cls)],
                "functions_list": [f["name"] for f in chosen],
                "skipped_fields": skipped_fields,
                "skipped_functions": {k: sorted(v) for k, v in skipped.items()},
            }

    def _function(self, cls: str, fn: dict) -> Tuple[Optional[dict], str]:
        addr = int(fn["address_dec"])
        name = fn["name"]
        verdict, reason = self.verdicts.get((name, fn["address"]),
                                           ("MISSING", "not in classification.csv"))
        if verdict != "SAFE_READ":
            return None, "verdict: %s - %s" % (verdict, reason)
        if name in self.denied:
            return None, "denylist: %s" % self.denied[name]
        decls = [d for _, d in self.yrpp.methods_by_address(addr)]
        if not decls:
            return None, "no YRpp declaration: nothing to call by name"
        decl = decls[0]
        short = name.split("::")[-1]
        if decl.is_static:
            return None, "static engine function: Phase A binds instance methods only"
        if not re.match(r"^[A-Za-z_]\w*$", short):
            return None, "name is not a C++ identifier"
        ret = decl.ret.strip()
        retkind = "void" if ret == "void" else field_kind(ret)
        if retkind == "other":
            tgt = ptr_target(ret)
            if tgt is None:
                return None, "return type is not a scalar"
            retkind = "cstr" if tgt in ("char", "wchar_t", "unsigned char") else "ptr:" + tgt
        params = []
        for ptype, pname in decl.params:
            k = field_kind(ptype)
            if k == "other":
                base = ptype.strip().replace("const ", "").replace("&", "").strip()
                if base in self.yrpp.enums:
                    k = "int"
                else:
                    return None, "parameter is not a scalar"
            params.append(k)
        if len(params) > 3:
            return None, "more than 3 parameters"
        return {
            "name": name,
            "short": short,
            "address": addr,
            "ret": retkind,
            "params": params,
            "decl_ret": ret,
            "decl_params": decl.raw_params.strip(),
        }, ""


def emit_fields(g: Generator, cls: str) -> List[str]:
    out = ["// --------------------------------------------------------------- %s\n" % cls]
    size = g.coverage[cls]["size"]
    if size:
        out.append('static_assert(sizeof(%s) == %#x, "%s size drifted from ra2-classes-all.json");\n'
                   % (cls, size, cls))
    for name, ftype, off, kind in g.bindable_fields(cls):
        if kind == "int":
            out.append("LUAAPI_FIELD_INT(%s, %s, %#x)\n" % (cls, name, off))
        elif kind == "bool":
            out.append("LUAAPI_FIELD_BOOL(%s, %s, %#x)\n" % (cls, name, off))
        elif kind == "float":
            out.append("LUAAPI_FIELD_FLOAT(%s, %s, %#x)\n" % (cls, name, off))
        else:
            tgt = kind[4:]
            if tgt in g.bound:
                out.append("LUAAPI_FIELD_OBJ(%s, %s, %#x, %s)\n" % (cls, name, off, tgt))
            else:
                out.append("LUAAPI_FIELD_PTR(%s, %s, %#x)\n" % (cls, name, off))
    out.append("\n")
    return out


def emit_function(g: Generator, cls: str, fn: dict) -> List[str]:
    params = fn["params"]
    lines = ["// %s -> %s\n" % (fn["name"], fn["lua_name"])]
    lines.append("static int %s(lua_State* L) {\n" % fn["cname"])
    lines.append("    %s* self = ::LuaAPI::gen::Check<%s>(L, 1);\n" % (cls, cls))
    args = []
    for i, kind in enumerate(params):
        if kind == "bool":
            lines.append("    bool a%d = lua_toboolean(L, %d) != 0;\n" % (i, i + 2))
        elif kind == "float":
            lines.append("    double a%d = static_cast<double>(luaL_checknumber(L, %d));\n" % (i, i + 2))
        else:
            lines.append("    int a%d = static_cast<int>(luaL_checkinteger(L, %d));\n" % (i, i + 2))
        args.append("a%d" % i)
    call = "self->%s(%s)" % (fn["short"], ", ".join(args))
    ret = fn["ret"]
    if ret == "void":
        lines.append("    __try { %s; }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        lines.append("    return 0;\n")
    elif ret == "bool":
        lines.append("    bool v = false;\n")
        lines.append("    __try { v = %s; }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        lines.append("    lua_pushboolean(L, v ? 1 : 0);\n    return 1;\n")
    elif ret == "int":
        lines.append("    int v = 0;\n")
        lines.append("    __try { v = static_cast<int>(%s); }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        lines.append("    lua_pushinteger(L, v);\n    return 1;\n")
    elif ret == "float":
        lines.append("    double v = 0.0;\n")
        lines.append("    __try { v = static_cast<double>(%s); }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        lines.append("    lua_pushnumber(L, v);\n    return 1;\n")
    elif ret == "cstr":
        lines.append("    const char* s = nullptr;\n")
        lines.append("    __try { s = %s; }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        lines.append("    if (!s) { lua_pushnil(L); } else { lua_pushstring(L, s); }\n    return 1;\n")
    else:  # ptr:
        tgt = ret[4:]
        lines.append("    void* raw = nullptr;\n")
        lines.append("    __try { raw = reinterpret_cast<void*>(%s); }\n" % call)
        lines.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
        lines.append("        return ::LuaAPI::gen::FieldError(L, \"%s\");\n    }\n" % fn["name"])
        if tgt in g.bound:
            lines.append("    ::LuaAPI::gen::Push<%s>(L, static_cast<%s*>(raw));\n" % (tgt, tgt))
        else:
            lines.append("    ::LuaAPI::gen::PushOpaquePointer(L, raw);\n")
        lines.append("    return 1;\n")
    lines.append("}\n\n")
    return lines


def emit_array(g: Generator, cls: str) -> List[str]:
    entry = g.coverage[cls]["entry"]
    out = ["// %s::Array (DEFINE_REFERENCE %#x): the engine's own array is the\n" % (cls, entry["address"]),
           "// only instance source for this class.\n"]
    out.append("static int %s__GetCount(lua_State* L) {\n" % cls)
    out.append("    int n = 0;\n")
    out.append("    __try { n = %s::Array.Count; }\n" % cls)
    out.append("    __except (EXCEPTION_EXECUTE_HANDLER) {\n")
    out.append("        return ::LuaAPI::gen::FieldError(L, \"%s::Array.Count\");\n    }\n" % cls)
    out.append("    lua_pushinteger(L, n);\n    return 1;\n}\n\n")
    out.append("static int %s__GetByIndex(lua_State* L) {\n" % cls)
    out.append("    lua_Integer idx = luaL_checkinteger(L, 2);\n")
    out.append("    void* raw = nullptr;\n    int n = 0;\n")
    out.append("    __try {\n        n = %s::Array.Count;\n" % cls)
    out.append("        if (idx >= 0 && idx < n)\n")
    out.append("            raw = reinterpret_cast<void*>(%s::Array.GetItem(static_cast<int>(idx)));\n" % cls)
    out.append("    }\n    __except (EXCEPTION_EXECUTE_HANDLER) { raw = nullptr; }\n")
    out.append("    if (!raw) { lua_pushnil(L); return 1; }\n")
    elem = entry["element"]
    if elem in g.bound:
        out.append("    ::LuaAPI::gen::Push<%s>(L, static_cast<%s*>(raw));\n" % (elem, elem))
    else:
        out.append("    ::LuaAPI::gen::PushOpaquePointer(L, raw);\n")
    out.append("    return 1;\n}\n\n")
    return out


def emit_group(g: Generator, gi: int, chunk: List[str]) -> str:
    out = [gen_header()]
    out.append("\n#include <LuaAPI/generated/support.hpp>\n")
    out.append("#include <LuaAPI/generated/metas.hpp>\n\n")
    out.append("namespace LuaAPI {\nnamespace gen {\nnamespace {\n\n")
    if chunk:
        out.append("// classes in this group: %s\n\n" % ", ".join(chunk))
    for cls in chunk:
        out.extend(emit_fields(g, cls))
    for cls in chunk:
        for fn in g.funcs[cls]:
            out.extend(emit_function(g, cls, fn))
    for cls in chunk:
        out.append("const luaL_Reg kMethods_%s[] = {\n" % cls)
        for name, _, _, _ in g.bindable_fields(cls):
            out.append('    { "Get%s", %s__get_%s },\n' % (name, cls, name))
        for fn in g.funcs[cls]:
            out.append('    { "%s", %s },\n' % (fn["lua_name"], fn["cname"]))
        out.append("    { nullptr, nullptr }\n};\n\n")
        out.append("// Every method name registered on %s, so a Lua test can\n" % cls)
        out.append("// walk the surface without hard-coding it.\n")
        out.append("// surface without hard-coding it.\n")
        names = ["Get" + f[0] for f in g.bindable_fields(cls)] + [fn["lua_name"] for fn in g.funcs[cls]]
        out.append("const char* const kMembers_%s[] = {\n" % cls)
        for n in names:
            out.append('    "%s",\n' % n)
        out.append("    nullptr\n};\n\n")
    for cls in chunk:
        if g.coverage[cls]["entry"]:
            out.extend(emit_array(g, cls))
    out.append("} // namespace\n\n")
    out.append("void RegisterGroup%02d(lua_State* L, int yrppIndex) {\n" % gi)
    for cls in chunk:
        out.append("    RegisterMeta<%s>(L, kMethods_%s);\n" % (cls, cls))
    for cls in chunk:
        out.append("    lua_newtable(L);\n")
        if g.coverage[cls]["entry"]:
            out.append('    lua_pushcfunction(L, %s__GetCount);\n    lua_setfield(L, -2, "GetCount");\n' % cls)
            out.append('    lua_pushcfunction(L, %s__GetByIndex);\n    lua_setfield(L, -2, "GetByIndex");\n' % cls)
        out.append("    lua_newtable(L);\n")
        out.append("    for (int i = 0; kMembers_%s[i]; ++i) {\n" % cls)
        out.append("        lua_pushstring(L, kMembers_%s[i]);\n" % cls)
        out.append("        lua_rawseti(L, -2, i + 1);\n    }\n")
        out.append('    lua_setfield(L, -2, "Members");\n')
        out.append('    lua_setfield(L, yrppIndex, "%s");\n' % cls)
    out.append("}\n\n")
    out.append("void ClearGroup%02d(lua_State* L) {\n" % gi)
    for cls in chunk:
        out.append("    ClearCache<%s>(L);\n" % cls)
    out.append("}\n\n")
    out.append("} // namespace gen\n} // namespace LuaAPI\n")
    return "".join(out)


def gen_header() -> str:
    return (
        "// GENERATED by tools/gen_bindings.py - do not edit by hand.\n"
        "// Source: docs/ra2-classes-all.json + docs/yrpp-bindings/classification.csv\n"
        "// + tools/binding_denylist.txt, cross-checked against third_party/YRpp.\n"
    )


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--json", default=os.path.join(ROOT, "docs", "ra2-classes-all.json"))
    ap.add_argument("--classification",
                    default=os.path.join(ROOT, "docs", "yrpp-bindings", "classification.csv"))
    ap.add_argument("--denylist", default=os.path.join(ROOT, "tools", "binding_denylist.txt"))
    ap.add_argument("--src-out", default=os.path.join(ROOT, "src", "generated"))
    ap.add_argument("--include-out", default=os.path.join(ROOT, "include", "LuaAPI", "generated"))
    ap.add_argument("--data-out", default=os.path.join(ROOT, "docs", "yrpp-bindings", "coverage-data.json"))
    ap.add_argument("--coverage-md", default=os.path.join(ROOT, "docs", "yrpp-bindings", "coverage.md"))
    ap.add_argument("--groups", type=int, default=8)
    args = ap.parse_args()

    g = Generator(args)
    g.select()
    g.select_functions()

    os.makedirs(args.src_out, exist_ok=True)
    os.makedirs(args.include_out, exist_ok=True)
    os.makedirs(os.path.dirname(args.data_out), exist_ok=True)

    with open(os.path.join(args.include_out, "support.hpp"), "w", encoding="utf-8") as fh:
        fh.write(gen_header())
        fh.write(SUPPORT_HPP)

    headers = sorted({g.yrpp.classes[c].header for c in g.bound})
    metas = [gen_header(), "#pragma once\n\n#include <LuaAPI/generated/support.hpp>\n\n"
             "// Every header that declares a bound class, so the specialisation below\n"
             "// always sees a complete type.\n"]
    for h in headers:
        metas.append("#include <%s>\n" % h)
    metas.append("\nnamespace LuaAPI {\nnamespace gen {\n\n")
    for cls in g.bound:
        metas.append('template <> struct Meta<%s> { static constexpr const char* name = "LuaAPI.YRpp.%s"; };\n'
                     % (cls, cls))
    metas.append("\n} // namespace gen\n} // namespace LuaAPI\n")
    with open(os.path.join(args.include_out, "metas.hpp"), "w", encoding="utf-8") as fh:
        fh.write("".join(metas))

    with open(os.path.join(args.include_out, "bindings_generated.hpp"), "w", encoding="utf-8") as fh:
        fh.write(gen_header())
        fh.write("#pragma once\n\nstruct lua_State;\n\nnamespace LuaAPI {\nnamespace gen {\n\n")
        fh.write("// Registers the global `YRpp` table and every generated metatable.\n")
        fh.write("void RegisterGeneratedBindings(lua_State* L);\n\n")
        fh.write("// Releases every cached userdata ref before lua_close().\n")
        fh.write("void ClearGeneratedCache(lua_State* L);\n\n")
        for i in range(args.groups):
            fh.write("void RegisterGroup%02d(lua_State* L, int yrppIndex);\n" % i)
            fh.write("void ClearGroup%02d(lua_State* L);\n" % i)
        fh.write("\n} // namespace gen\n} // namespace LuaAPI\n")

    per_group = max(1, (len(g.bound) + args.groups - 1) // args.groups)
    for gi in range(args.groups):
        chunk = g.bound[gi * per_group:(gi + 1) * per_group]
        path = os.path.join(args.src_out, "bindings_generated_%02d.cpp" % gi)
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(emit_group(g, gi, chunk))
        print("[gen] %s: %d classes" % (os.path.relpath(path, ROOT), len(chunk)))

    with open(os.path.join(args.src_out, "bindings_generated.cpp"), "w", encoding="utf-8") as fh:
        fh.write(gen_header())
        fh.write("\n#include <LuaAPI/generated/support.hpp>\n")
        fh.write("#include <LuaAPI/generated/bindings_generated.hpp>\n\n")
        fh.write("namespace LuaAPI {\nnamespace gen {\n\n")
        fh.write("void RegisterGeneratedBindings(lua_State* L) {\n")
        fh.write("    lua_newtable(L);\n    int yrppIndex = lua_gettop(L);\n")
        for i in range(args.groups):
            fh.write("    RegisterGroup%02d(L, yrppIndex);\n" % i)
        fh.write('    lua_setglobal(L, "YRpp");\n}\n\n')
        fh.write("void ClearGeneratedCache(lua_State* L) {\n")
        for i in range(args.groups):
            fh.write("    ClearGroup%02d(L);\n" % i)
        fh.write("}\n\n} // namespace gen\n} // namespace LuaAPI\n")

    with open(args.data_out, "w", encoding="utf-8") as fh:
        json.dump(
            {
                "classes_total": len(g.classes),
                "classes_bound": len(g.bound),
                "roots": g.roots,
                "hand_bound": HAND_BOUND,
                "class_deny": CLASS_DENY,
                "coverage": g.coverage,
            },
            fh, ensure_ascii=False, indent=1,
        )
    total_fields = sum(c["fields"] for c in g.coverage.values())
    total_fns = sum(c["functions"] for c in g.coverage.values())
    print("[gen] %d classes, %d fields, %d functions" % (len(g.bound), total_fields, total_fns))

    write_coverage_md(g, args.coverage_md)
    return 0


def write_coverage_md(g: "Generator", path: str) -> None:
    cov = g.coverage
    total_fields = sum(c["fields"] for c in cov.values())
    total_fns = sum(c["functions"] for c in cov.values())
    arrays = [c for c in g.bound if cov[c]["entry"]]
    lines = [
        "# coverage - что привязано, что нет и почему\n\n",
        "Сгенерировано `tools/gen_bindings.py` из `docs/ra2-classes-all.json`,\n",
        "`docs/yrpp-bindings/classification.csv` и `tools/binding_denylist.txt`.\n",
        "Ручные правки потеряются при перегенерации.\n\n",
        "[ФАКТ] Классов в каталоге: **%d**. Привязано: **%d** (из них с массивом объектов: %d).\n\n"
        % (len(g.classes), len(g.bound), len(arrays)),
        "[ФАКТ] Полей привязано: **%d**, функций движка: **%d**.\n\n" % (total_fields, total_fns),
        "[ВЫВОД] Класс попадает в сборку, если до его объекта можно добраться из Lua:\n",
        "через `DEFINE_REFERENCE(... Array ...)` в YRpp или через указатель уже\n",
        "привязанного класса. Остальные классы в Lua недостижимы, их поля привязать\n",
        "незачем - объект всё равно неоткуда взять.\n\n",
        "## Привязанные классы\n\n",
        "| класс | полей | функций | массив объектов | исключено функций |\n",
        "|---|---|---|---|---|\n",
    ]
    for cls in g.bound:
        c = cov[cls]
        arr = "`%s::Array`" % cls if c["entry"] else "нет (только через поля)"
        skipped = sum(len(v) for v in c["skipped_functions"].values())
        lines.append("| %s | %d | %d | %s | %d |\n" % (cls, c["fields"], c["functions"], arr, skipped))

    lines.append("\n## Классы вне сборки\n\n")
    lines.append("| класс | причина |\n|---|---|\n")
    for cls, why in sorted(HAND_BOUND.items()):
        lines.append("| %s | привязан вручную: %s |\n" % (cls, why))
    for cls, why in sorted(CLASS_DENY.items()):
        lines.append("| %s | %s |\n" % (cls, why))
    unreachable = [c for c in sorted(g.classes) if c not in g.bound
                   and c not in HAND_BOUND and c not in CLASS_DENY]
    lines.append("| остальные %d | нет массива объектов в YRpp и нет указателя от\n"
                 "привязанного класса - объект недостижим из Lua |\n" % len(unreachable))

    lines.append("\n## Почему исключены функции привязанных классов\n\n")
    reasons = defaultdict(int)
    for cls in g.bound:
        for why, names in cov[cls]["skipped_functions"].items():
            reasons[why] += len(names)
    lines.append("| причина | функций |\n|---|---|\n")
    for why, n in sorted(reasons.items(), key=lambda kv: -kv[1]):
        lines.append("| %s | %d |\n" % (why, n))
    lines.append("\nПолный построчный разбор - `docs/yrpp-bindings/classification.csv`\n")
    lines.append("(класс, функция, адрес, вердикт, причина) и `tools/binding_denylist.txt`.\n")

    lines.append("\n## Что не проверено\n\n")
    lines.append("- Привязка полей не проверена в живой игре: это делает владелец через LMM\n")
    lines.append("  (`mods/yrpp_bindings_test`).\n")
    lines.append("- Функции классов вне сборки не биндятся даже при вердикте SAFE_READ:\n")
    lines.append("  объект такого класса в Lua получить неоткуда.\n")
    lines.append("- Наследованные поля не биндятся: только собственные поля класса из JSON.\n")
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("".join(lines))
    print("[gen] wrote %s" % os.path.relpath(path, ROOT))


SUPPORT_HPP = r"""
#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

// YRpp uses an unqualified 'byte' type but does not define it itself.
using byte = unsigned char;

#include <YRPP.h>

namespace LuaAPI {
namespace gen {

// Per-class metatable name, specialised in metas.hpp.
template <class T> struct Meta;

// One T* -> registry ref map per class keeps userdata identity stable inside a
// match, exactly like the hand-written Tag/Trigger pilot.
template <class T>
std::unordered_map<T*, int>& Cache() {
    static std::unordered_map<T*, int> map;
    return map;
}

template <class T>
T* Check(lua_State* L, int idx) {
    void* ud = luaL_checkudata(L, idx, Meta<T>::name);
    T* p = *static_cast<T**>(ud);
    if (!p)
        luaL_error(L, "%s object is no longer valid", Meta<T>::name);
    return p;
}

template <class T>
void Push(lua_State* L, T* p) {
    if (!p) {
        lua_pushnil(L);
        return;
    }
    auto& cache = Cache<T>();
    auto it = cache.find(p);
    if (it != cache.end()) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, it->second);
        return;
    }
    T** ud = static_cast<T**>(lua_newuserdatauv(L, sizeof(T*), 0));
    *ud = p;
    luaL_getmetatable(L, Meta<T>::name);
    lua_setmetatable(L, -2);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    cache.emplace(p, ref);
    lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
}

template <class T>
void ClearCache(lua_State* L) {
    auto& cache = Cache<T>();
    if (L) {
        for (auto& kv : cache)
            luaL_unref(L, LUA_REGISTRYINDEX, kv.second);
    }
    cache.clear();
}

template <class T>
void RegisterMeta(lua_State* L, const luaL_Reg* methods) {
    luaL_newmetatable(L, Meta<T>::name);
    lua_newtable(L);
    luaL_setfuncs(L, methods, 0);
    lua_setfield(L, -2, "__index");
    lua_pop(L, 1);
}

inline int FieldError(lua_State* L, const char* what) {
    return luaL_error(L, "read of %s failed (guard page)", what);
}

// Pointers to classes this build does not expose are handed out as nil/true,
// never as a userdata: an unbound pointer must not become an object.
inline void PushOpaquePointer(lua_State* L, const void* p) {
    if (p)
        lua_pushboolean(L, 1);
    else
        lua_pushnil(L);
}

} // namespace gen
} // namespace LuaAPI

// --- field readers ---------------------------------------------------------
// Each macro pins the offset with static_assert against ra2-classes-all.json
// and guards the dereference with SEH: a stale offset fails the build, a bad
// pointer does not crash the match.

#define LUAAPI_FIELD_INT(CLS, MEM, OFF)                                             \
    static_assert(offsetof(CLS, MEM) == (OFF), "offset " #CLS "." #MEM " != JSON"); \
    static int CLS##__get_##MEM(lua_State* L) {                                     \
        CLS* p = ::LuaAPI::gen::Check<CLS>(L, 1);                                   \
        int v = 0;                                                                  \
        __try { v = static_cast<int>(p->MEM); }                                     \
        __except (EXCEPTION_EXECUTE_HANDLER) {                                      \
            return ::LuaAPI::gen::FieldError(L, #CLS "." #MEM);                     \
        }                                                                           \
        lua_pushinteger(L, v);                                                      \
        return 1;                                                                   \
    }

#define LUAAPI_FIELD_BOOL(CLS, MEM, OFF)                                            \
    static_assert(offsetof(CLS, MEM) == (OFF), "offset " #CLS "." #MEM " != JSON"); \
    static int CLS##__get_##MEM(lua_State* L) {                                     \
        CLS* p = ::LuaAPI::gen::Check<CLS>(L, 1);                                   \
        bool v = false;                                                             \
        __try { v = (p->MEM) != 0; }                                                \
        __except (EXCEPTION_EXECUTE_HANDLER) {                                      \
            return ::LuaAPI::gen::FieldError(L, #CLS "." #MEM);                     \
        }                                                                           \
        lua_pushboolean(L, v ? 1 : 0);                                              \
        return 1;                                                                   \
    }

#define LUAAPI_FIELD_FLOAT(CLS, MEM, OFF)                                           \
    static_assert(offsetof(CLS, MEM) == (OFF), "offset " #CLS "." #MEM " != JSON"); \
    static int CLS##__get_##MEM(lua_State* L) {                                     \
        CLS* p = ::LuaAPI::gen::Check<CLS>(L, 1);                                   \
        double v = 0.0;                                                             \
        __try { v = static_cast<double>(p->MEM); }                                  \
        __except (EXCEPTION_EXECUTE_HANDLER) {                                      \
            return ::LuaAPI::gen::FieldError(L, #CLS "." #MEM);                     \
        }                                                                           \
        lua_pushnumber(L, v);                                                       \
        return 1;                                                                   \
    }

#define LUAAPI_FIELD_OBJ(CLS, MEM, OFF, TGT)                                        \
    static_assert(offsetof(CLS, MEM) == (OFF), "offset " #CLS "." #MEM " != JSON"); \
    static int CLS##__get_##MEM(lua_State* L) {                                     \
        CLS* p = ::LuaAPI::gen::Check<CLS>(L, 1);                                   \
        TGT* q = nullptr;                                                           \
        __try { q = p->MEM; }                                                       \
        __except (EXCEPTION_EXECUTE_HANDLER) {                                      \
            return ::LuaAPI::gen::FieldError(L, #CLS "." #MEM);                     \
        }                                                                           \
        ::LuaAPI::gen::Push<TGT>(L, q);                                             \
        return 1;                                                                   \
    }

#define LUAAPI_FIELD_PTR(CLS, MEM, OFF)                                             \
    static_assert(offsetof(CLS, MEM) == (OFF), "offset " #CLS "." #MEM " != JSON"); \
    static int CLS##__get_##MEM(lua_State* L) {                                     \
        CLS* p = ::LuaAPI::gen::Check<CLS>(L, 1);                                   \
        void* q = nullptr;                                                          \
        __try { q = reinterpret_cast<void*>(p->MEM); }                              \
        __except (EXCEPTION_EXECUTE_HANDLER) {                                      \
            return ::LuaAPI::gen::FieldError(L, #CLS "." #MEM);                     \
        }                                                                           \
        ::LuaAPI::gen::PushOpaquePointer(L, q);                                     \
        return 1;                                                                   \
    }
"""


if __name__ == "__main__":
    sys.exit(main())

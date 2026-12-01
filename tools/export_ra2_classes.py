#!/usr/bin/env python3
"""Export RA2/YR class layouts and function signatures for the LuaAPI project.

Reads the ra2-decomp data files and writes one JSON with, for every game class
LuaAPI touches (or every class with a layout, with --all): struct size, base
classes, fields (offset/type) and functions (address/calling convention/source
file of the matched implementation).

The YRpp cross-check runs by default when third_party/YRpp is present and
reports every disagreement it can verify:
  * class sizes against YRpp's static_assert(sizeof(Class) == ...);
  * member names that exist on one side only (padding_/unknown_/align_ names and
    vtable slots are ignored, since only the layouts carry those);
  * offsets, by comparing each member with its neighbour in YRpp order, so a
    single odd field does not shift every offset after it. Gaps covered by the
    layouts' own padding rows are accepted.
Types the tables cannot size are measured from repeated members in layouts.csv;
what still cannot be sized is listed in meta.yrpp_check.unresolved instead of
being guessed.

Usage:
    python export_ra2_classes.py               # classes LuaAPI uses
    python export_ra2_classes.py --all         # every class in layouts.csv
Options: --decomp PATH, --luaapi PATH, --out FILE, --yrpp PATH, --no-yrpp-check
"""
from __future__ import annotations

import argparse
import csv
import json
import os
import re
import sys
from collections import Counter, defaultdict

DEFAULT_DECOMP = r"D:\Games\RA2 Decomp test"
DEFAULT_LUAAPI = r"D:\Projects\LuaAPI"

# Sizes of the primitive types the game headers use (VC6, 32-bit).
TYPE_SIZES = {
    "int": 4, "unsigned int": 4, "unsigned": 4, "signed int": 4,
    "long": 4, "unsigned long": 4, "LONG": 4, "ULONG": 4, "DWORD": 4,
    "BOOL": 4, "float": 4, "HRESULT": 4, "UINT": 4, "INT": 4, "LPARAM": 4,
    "WPARAM": 4, "AbstractType": 4, "AbstractFlags": 4, "VisualType": 4,
    "Mission": 4, "Action": 4, "SpeedType": 4, "LandType": 4,
    "short": 2, "unsigned short": 2, "WORD": 2, "wchar_t": 2,
    "char": 1, "unsigned char": 1, "signed char": 1, "BYTE": 1, "byte": 1,
    "bool": 1, "_Bool": 1, "HWND": 4, "HANDLE": 4, "HDC": 4, "HICON": 4,
    "WPARAM_": 4, "_FILETIME": 8, "_GUID": 16, "Point2D": 8,
    "double": 8, "__int64": 8, "long long": 8, "unsigned __int64": 8,
}

# Sizes of the template containers YRpp uses, used only when layouts.csv has no byte view.
TEMPLATE_SIZES = {
    "DynamicVectorClass": 24,          # VectorClass<T> (16) + 8
    "DynamicVectorClassSpecial": 24,
    "VectorClass": 16,
    "PriorityQueueClass": 16,
    "TypeList": 28,                    # DynamicVectorClass<T> (24) + unknown_18
}

SKIP_KEYS = ("virtual ", "static ", "typedef ", "using ", "friend ", "template ",
             "enum ", "public:", "private:", "protected:", "return ")


def read_csv(path):
    with open(path, newline="", encoding="utf-8", errors="replace") as f:
        return list(csv.DictReader(f))


# --------------------------------------------------------------------------- decomp data


def read_layouts(path):
    """class -> {size, bases[], fields[], member_sizes{}} from data/layouts.csv."""
    out = {}
    for row in read_csv(path):
        cls = row["class"].strip()
        member = (row.get("member") or "").strip()
        offset = (row.get("offset") or "").strip()
        bits = (row.get("bits") or "").strip()
        ftype = (row.get("type") or "").strip()
        size = (row.get("size") or "").strip()
        entry = out.setdefault(
            cls, {"size": None, "bases": [], "fields": [], "member_sizes": {}}
        )
        if size.isdigit():
            entry["size"] = int(size)
        if member in ("<primary base>", "<base>") and ftype:
            entry["bases"].append(
                {
                    "name": re.sub(r"^(class|struct)\s+", "", ftype),
                    "offset": int(offset) if offset.isdigit() else 0,
                }
            )
            continue
        if not offset:
            continue
        # __Name is the raw byte view of the field above it: its length is sizeof(type).
        if member.startswith("__"):
            array = re.match(r"^char\s*\[\s*(0x[0-9A-Fa-f]+|\d+)\s*\]$", ftype)
            if array:
                entry["member_sizes"][member[2:]] = int(array.group(1), 0)
            continue
        entry["fields"].append(
            {
                "name": member,
                "offset": int(offset),
                "offset_hex": "0x%X" % int(offset),
                "bits": int(bits) if bits.isdigit() else None,
                "type": ftype,
            }
        )
    for entry in out.values():
        entry["fields"].sort(key=lambda f: (f["offset"], f["name"]))
    return out


def flatten_fields(layouts, cls, trail=None):
    """Own fields plus every base class's fields, sorted by offset."""
    trail = trail or []
    layout = layouts.get(cls)
    if layout is None or cls in trail:
        return []
    trail = trail + [cls]
    rows = []
    for base in layout["bases"]:
        rows.extend(flatten_fields(layouts, base["name"], trail))
    for field in layout["fields"]:
        row = dict(field)
        row["from"] = cls
        rows.append(row)
    rows.sort(key=lambda r: (r["offset"], r["from"], r["name"]))
    return rows


def read_symbols(path):
    """class -> functions[], and class -> statics[] from data/symbols.csv."""
    funcs = defaultdict(list)
    statics = defaultdict(list)
    for row in read_csv(path):
        addr = row["address"].strip()
        name = row["name"].strip()
        if not addr or addr == "0x00000000" or not name:
            continue
        value = int(addr, 16)
        kind = row["kind"].strip()
        if kind == "function" and "::" in name:
            funcs[name.split("::", 1)[0]].append(
                {
                    "name": name,
                    "address": addr,
                    "address_dec": value,
                    "address_arg": "0x%08X" % value,
                    "convention": row.get("convention", "").strip(),
                    "header": row.get("source", "").strip(),
                }
            )
        elif kind != "function" and "::" in name:
            statics[name.split("::", 1)[0]].append(
                {"name": name, "address": addr, "address_dec": value}
            )
    return funcs, statics


def read_sizes(path):
    """address -> size in bytes from data/functions.csv."""
    sizes = {}
    for row in read_csv(path):
        addr = row["address"].strip()
        size = row["size"].strip()
        if addr and size.isdigit():
            sizes[int(addr, 16)] = int(size)
    return sizes


def read_sources(path):
    """address -> source file of the matched implementation, data/manifest.csv."""
    src = {}
    for row in read_csv(path):
        addr = row["address"].strip()
        if addr:
            src[int(addr, 16)] = row.get("source", "").strip()
    return src


def luaapi_classes(luaapi_dir):
    """Class names the LuaAPI code mentions, scanned from its own sources."""
    roots = [os.path.join(luaapi_dir, "src"), os.path.join(luaapi_dir, "include")]
    pattern = re.compile(r"\b([A-Z][A-Za-z0-9_]*(?:Class|TypeClass))\b")
    found = set()
    for root in roots:
        for dirpath, _dirnames, filenames in os.walk(root):
            for fn in filenames:
                if not fn.endswith((".cpp", ".h", ".hpp", ".inl")):
                    continue
                try:
                    text = open(
                        os.path.join(dirpath, fn), encoding="utf-8", errors="ignore"
                    ).read()
                except OSError:
                    continue
                found.update(pattern.findall(text))
    return found


# --------------------------------------------------------------------------- YRpp


TYPE_MEMBER = re.compile(
    r"^(?:const\s+)?(?:unsigned\s+|signed\s+|const\s+)*"
    r"(?P<type>[A-Za-z_][\w:<>,\s\*&]*?)\s*"
    r"(?P<name>[A-Za-z_]\w*)\s*(?P<array>\[[^\]]*\])?\s*$"
)


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def parse_yrpp_header(text):
    """{class: {base, members[(name, type)], size_assert, conditional}} for one header."""
    text = strip_comments(text)
    out = {}
    for match in re.finditer(
        r"\bclass\s+(?:NOVTABLE\s+)?(?P<name>[A-Za-z_]\w*)\s*"
        r"(?::\s*(?P<bases>[^{]+?))?\s*(?:/\*.*?\*/)?\s*\{",
        text,
    ):
        start = match.end() - 1
        depth = 0
        end = None
        for i in range(start, len(text)):
            if text[i] == "{":
                depth += 1
            elif text[i] == "}":
                depth -= 1
                if depth == 0:
                    end = i
                    break
        if end is None:
            continue
        body = text[start + 1:end]
        bases = [
            re.sub(r"\b(public|protected|private|virtual)\b", "", b).strip()
            for b in (match.group("bases") or "").split(",")
            if b.strip()
        ]
        info = {
            "base": bases[0] if bases else None,
            "multi_base": len(bases) > 1,
            "members": [],
            "has_virtual": "virtual" in body,
            "conditional": "#if" in body or "#else" in body,
            "size_assert": None,
        }
        # static_assert(sizeof(Class) == 0xNNN) usually sits after the class body
        tail = text[end:end + 400]
        size_match = re.search(
            r"static_assert\s*\(\s*sizeof\s*\(\s*%s\s*\)\s*==\s*(0x[0-9A-Fa-f]+|\d+)"
            % re.escape(match.group("name")),
            tail,
        )
        if size_match:
            info["size_assert"] = int(size_match.group(1), 0)

        # Walk the body line by line but ignore everything nested in braces.
        depth = 0
        buffered = ""
        for line in body.split("\n"):
            if depth == 0:
                buffered = line
            else:
                buffered = ""
            depth += line.count("{") - line.count("}")
            if depth != 0 or not buffered:
                continue
            code = buffered.strip()
            if not code or code.startswith("#") or code.endswith(":"):
                continue
            if any(code.startswith(key) for key in SKIP_KEYS):
                continue
            code = code.split(";")[0].strip()
            if not code:
                continue
            prop = re.match(
                r"DECLARE_PROPERTY\s*\(\s*(?P<type>[^,]+?)\s*,\s*(?P<name>\w+)\s*\)$",
                code,
            )
            if prop:
                info["members"].append((prop.group("name"), prop.group("type").strip()))
                continue
            prop_array = re.match(
                r"DECLARE_PROPERTY_ARRAY\s*\(\s*(?P<type>[^,]+?)\s*,\s*(?P<name>\w+)"
                r"\s*,\s*(?P<count>[^)]+)\)$",
                code,
            )
            if prop_array:
                info["members"].append(
                    (
                        prop_array.group("name"),
                        "%s[%s]" % (prop_array.group("type").strip(),
                                    prop_array.group("count").strip()),
                    )
                )
                continue
            if "(" in code or "=" in code:
                continue
            if code in ("union", "struct", "class", "enum", "};"):
                continue
            plain = TYPE_MEMBER.match(code)
            if plain:
                type_name = plain.group("type").strip()
                array = plain.group("array") or ""
                if not re.match(
                    r"^(?:const\s+)?(?:unsigned\s+|signed\s+|const\s+)*"
                    r"[A-Za-z_][\w:<>,\s\*&]*$",
                    type_name,
                ):
                    continue
                info["members"].append((plain.group("name"), type_name + array))
        if info["members"] or info["size_assert"]:
            out[match.group("name")] = info
    return out


def parse_yrpp_dir(yrpp_dir):
    classes = {}
    if not os.path.isdir(yrpp_dir):
        return classes
    for fn in sorted(os.listdir(yrpp_dir)):
        if not fn.endswith(".h"):
            continue
        try:
            text = open(
                os.path.join(yrpp_dir, fn), encoding="utf-8", errors="ignore"
            ).read()
        except OSError:
            continue
        for name, info in parse_yrpp_header(text).items():
            info["header"] = fn
            classes.setdefault(name, info)
    return classes


def type_size(type_name, layouts, guess=True):
    """sizeof a member type in bytes, or None when it cannot be decided.

    guess=True treats an unknown identifier as a 4-byte enum; with guess=False
    such a type is reported as unknown so callers can tell a verified size from
    an assumption.
    """
    t = type_name.strip()
    if not t:
        return None
    t = re.sub(r"^(class|struct|union|enum)\s+", "", t)
    array = re.match(r"^(.*?)\[\s*(0x[0-9A-Fa-f]+|\d+)\s*\]$", t)
    if array:
        inner = type_size(array.group(1), layouts, guess)
        return None if inner is None else inner * int(array.group(2), 0)
    if t.endswith("*"):
        return 4
    template = re.match(r"^(\w+)\s*<", t)
    if template:
        name = template.group(1)
        if name in TEMPLATE_SIZES:
            return TEMPLATE_SIZES[name]
        inner = re.match(r"^\w+\s*<\s*(?:class\s+|struct\s+)?([^<>]+?)\s*>$", t)
        if name in ("Vector2D", "Vector3D") and inner:
            element = TYPE_SIZES.get(inner.group(1).strip().rstrip("* "), 4)
            return element * (2 if name == "Vector2D" else 3)
        return None
    t = re.sub(r"\s+", " ", t).strip()
    if t in TYPE_SIZES:
        return TYPE_SIZES[t]
    if t in layouts and layouts[t]["size"]:
        return layouts[t]["size"]
    if re.match(r"^[A-Za-z_]\w*$", t):
        # an enum or a typedef the table does not know: 4 bytes is VC6's default
        return 4 if guess else None
    return None


def type_align(type_name, layouts, depth=0):
    """Alignment of a member type: an array aligns like its element, a struct
    like its widest member, a pointer to 4."""
    t = type_name.strip()
    if not t:
        return 4
    t = re.sub(r"^(class|struct|union|enum)\s+", "", t)
    array = re.match(r"^(.*?)\[\s*(0x[0-9A-Fa-f]+|\d+)\s*\]$", t)
    if array:
        return type_align(array.group(1), layouts, depth)
    if t.endswith("*"):
        return 4
    template = re.match(r"^(\w+)\s*<", t)
    if template:
        name = template.group(1)
        if name in TEMPLATE_SIZES:
            return min(TEMPLATE_SIZES[name], 4)
        return min(type_size(t, layouts) or 4, 8)
    t = re.sub(r"\s+", " ", t).strip()
    if t in TYPE_SIZES:
        return min(TYPE_SIZES[t], 8)
    if t in layouts and layouts[t]["size"]:
        # a class or struct aligns like its widest member (a leading double gives 8)
        if depth < 4:
            inner = [
                type_align(f["type"], layouts, depth + 1)
                for f in layouts[t]["fields"][:4]
                if f["type"]
            ]
            if inner:
                return min(max(inner), 8)
        return min(layouts[t]["size"], 4) or 1
    return 4


# anonymous members that only the layouts carry (byte views, padding, vtable slots)
SYNTHETIC_MEMBER = re.compile(
    r"^(padding_|align_|unknown_|unused_|zero_|field_)|vftable pointer"
)


def is_synthetic(name):
    return bool(SYNTHETIC_MEMBER.search(name))


def normalize_type(type_name):
    t = re.sub(r"^(class|struct|union|enum)\s+", "", type_name.strip())
    return re.sub(r"\s+", " ", t).strip()


def learn_type_sizes(layouts):
    """Sizes of types the tables do not know, read from the distance between two
    neighbouring members of that type (a type repeated in several classes)."""
    candidates = defaultdict(Counter)
    for layout in layouts.values():
        for first, second in zip(layout["fields"], layout["fields"][1:]):
            t = normalize_type(first["type"] or "")
            if not t or type_size(t, layouts) is not None:
                continue
            distance = second["offset"] - first["offset"]
            if distance > 0:
                candidates[t][distance] += 1
    learned = {}
    for name, votes in candidates.items():
        size, count = votes.most_common(1)[0]
        if count >= 2:
            learned[name] = size
    return learned


def check_against_yrpp(layouts, yrpp):
    """Compare sizes, member lists and computed offsets of layouts.csv with YRpp."""
    size_mismatch = []
    size_checked = 0
    field_diffs = []          # member present in one side only
    offset_mismatch = []
    offset_checked = 0
    skipped = []
    unresolved = []
    learned = learn_type_sizes(layouts)

    for cls, layout in sorted(layouts.items()):
        info = yrpp.get(cls)
        if info is None:
            continue
        if info["size_assert"] is not None and layout["size"]:
            size_checked += 1
            if info["size_assert"] != layout["size"]:
                size_mismatch.append(
                    {
                        "class": cls,
                        "yrpp": "0x%X" % info["size_assert"],
                        "layouts": "0x%X" % layout["size"],
                        "header": info["header"],
                    }
                )

        if info["conditional"]:
            skipped.append({"class": cls, "reason": "preprocessor conditionals"})
            continue
        if info["multi_base"]:
            skipped.append({"class": cls, "reason": "multiple inheritance"})
            continue
        if not info["members"]:
            continue

        own = {f["name"]: f for f in layout["fields"]}
        yrpp_names = [name for name, _type in info["members"]]
        class_diffs = 0
        for name in yrpp_names:
            if name not in own and not is_synthetic(name):
                field_diffs.append({"class": cls, "member": name, "where": "yrpp only"})
                class_diffs += 1
        for name in own:
            if name not in yrpp_names and not is_synthetic(name):
                field_diffs.append({"class": cls, "member": name, "where": "layouts only"})
                class_diffs += 1
        if class_diffs:
            skipped.append(
                {"class": cls, "reason": "member lists differ (%d names)" % class_diffs}
            )
            continue

        # offsets: members present on both sides must follow each other with a gap
        # no larger than the next member's alignment. Comparing neighbours, not a
        # running cursor, keeps one odd field from poisoning every offset after it.
        previous = None
        for name, type_name in info["members"]:
            field = own.get(name)
            if field is None:
                continue
            # the member's byte view in layouts.csv is the authoritative size; the
            # layouts type string is next best because it uses resolved names
            # (class Vector3D<double>) where YRpp may use a typedef (BulletVelocity).
            size = layout["member_sizes"].get(name)
            typed = field.get("type") or type_name
            certain = size is not None      # byte view in layouts.csv
            if size is None:
                size = learned.get(normalize_type(typed)) or learned.get(
                    normalize_type(type_name)
                )
                certain = size is not None  # measured on repeated members
            if size is None:
                size = type_size(typed, layouts, guess=False)
                certain = size is not None
            if size is None:
                size = type_size(type_name, layouts, guess=False)
                certain = size is not None
            if field["bits"] is not None or size is None:
                previous = None      # bitfield or unknown size: restart the pairing
                if field["bits"] is None:
                    unresolved.append({"class": cls, "member": name, "type": typed})
                continue
            if previous is not None and not certain:
                unresolved.append({"class": cls, "member": name, "type": typed})
                previous = None
                continue
            if previous is not None:
                prev_name, prev_offset, prev_size = previous
                gap = field["offset"] - (prev_offset + prev_size)
                allowed = max(type_align(typed, layouts) - 1, 0)
                # the layouts list their own padding (padding_NN, align_NN) as fields,
                # so a gap covered by such a row is explained, not a discrepancy
                if gap > allowed and any(
                    is_synthetic(f["name"]) and prev_offset + prev_size <= f["offset"] < field["offset"]
                    for f in layout["fields"]
                ):
                    gap = 0
                offset_checked += 1
                if gap < 0 or gap > allowed:
                    offset_mismatch.append(
                        {
                            "class": cls,
                            "previous": prev_name,
                            "member": name,
                            "type": type_name,
                            "gap": gap,
                            "layouts": "0x%X" % field["offset"],
                            "header": info["header"],
                        }
                    )
            previous = (name, field["offset"], size)
    return {
        "size_checks": size_checked,
        "size_mismatches": size_mismatch,
        "offset_checks": offset_checked,
        "offset_mismatches": offset_mismatch,
        "member_diffs": field_diffs,
        "skipped": skipped,
        "unresolved": unresolved,
        "learned_type_sizes": {
            name: size for name, size in sorted(learned.items()) if size > 0
        },
        "classes_compared": len(
            {c for c in layouts if c in yrpp}
            - {s["class"] for s in skipped}
        ),
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--decomp", default=DEFAULT_DECOMP)
    ap.add_argument("--luaapi", default=DEFAULT_LUAAPI)
    ap.add_argument("--out", default=None)
    ap.add_argument("--all", action="store_true",
                    help="export every class that has a layout, not only the ones LuaAPI uses")
    ap.add_argument("--yrpp", default=None,
                    help="path to YRpp headers (default: <luaapi>/third_party/YRpp)")
    ap.add_argument("--no-yrpp-check", action="store_true",
                    help="skip the cross-check against YRpp")
    args = ap.parse_args()

    data = os.path.join(args.decomp, "data")
    layouts = read_layouts(os.path.join(data, "layouts.csv"))
    funcs, statics = read_symbols(os.path.join(data, "symbols.csv"))
    sizes = read_sizes(os.path.join(data, "functions.csv"))
    sources = read_sources(os.path.join(data, "manifest.csv"))

    if args.all:
        used = set(layouts)
    else:
        used = luaapi_classes(args.luaapi)

    out_classes = {}
    missing = []
    for cls in sorted(used):
        layout = layouts.get(cls)
        if layout is None and cls not in funcs:
            missing.append(cls)
            continue
        functions = []
        for fn in sorted(funcs.get(cls, []), key=lambda f: f["address_dec"]):
            fn = dict(fn)
            fn["size"] = sizes.get(fn["address_dec"])
            fn["source_file"] = sources.get(fn["address_dec"], "")
            functions.append(fn)
        out_classes[cls] = {
            "size": layout["size"] if layout else None,
            "size_hex": "0x%X" % layout["size"] if layout and layout["size"] else None,
            "bases": layout["bases"] if layout else [],
            "fields": layout["fields"] if layout else [],
            "all_fields": flatten_fields(layouts, cls),
            "functions": functions,
            "statics": sorted(statics.get(cls, []), key=lambda s: s["address_dec"]),
        }

    yrpp_check = None
    if not args.no_yrpp_check:
        yrpp_dir = args.yrpp or os.path.join(args.luaapi, "third_party", "YRpp")
        if os.path.isdir(yrpp_dir):
            yrpp_check = check_against_yrpp(layouts, parse_yrpp_dir(yrpp_dir))
            yrpp_check["headers"] = yrpp_dir
        else:
            print("YRpp headers not found at %s, cross-check skipped" % yrpp_dir)

    result = {
        "meta": {
            "game": "Command & Conquer: Red Alert 2 - Yuri's Revenge (gamemd.exe 1.001)",
            "generated_by": "tools/export_ra2_classes.py",
            "mode": "all classes" if args.all else "classes used by LuaAPI",
            "sources": {
                "layouts": "data/layouts.csv (class,size,offset,bits,type,member)",
                "symbols": "data/symbols.csv (address,kind,name,convention,source)",
                "sizes": "data/functions.csv (address,size)",
                "sources": "data/manifest.csv (address,size,symbol,source,sha256)",
                "class_list": (
                    "every class in data/layouts.csv" if args.all
                    else "class names mentioned in %s/src and %s/include"
                    % (args.luaapi, args.luaapi)
                ),
            },
            "notes": [
                "offsets are bytes from the start of the object",
                "fields whose member starts with '__' (raw byte views) are omitted",
                "fields are the class's own members; all_fields adds inherited ones with a 'from' key",
                "address_arg is the address in the '0x%08X' form used by YRpp/LuaAPI",
                "size is the function's length in bytes, null when unknown",
            ],
            "class_count": len(out_classes),
            "field_count": sum(len(c["fields"]) for c in out_classes.values()),
            "all_field_count": sum(len(c["all_fields"]) for c in out_classes.values()),
            "function_count": sum(len(c["functions"]) for c in out_classes.values()),
            "not_found": sorted(missing),
            "yrpp_check": yrpp_check,
        },
        "classes": out_classes,
    }

    default_name = "ra2-classes-all.json" if args.all else "ra2-classes.json"
    out_path = args.out or os.path.join(args.luaapi, "docs", default_name)
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(result, f, ensure_ascii=False, indent=2)
        f.write("\n")

    print("classes: %d, fields: %d, functions: %d" % (
        result["meta"]["class_count"],
        result["meta"]["field_count"],
        result["meta"]["function_count"],
    ))
    if missing:
        print("not in decomp data:", ", ".join(sorted(missing)))
    if yrpp_check:
        print(
            "YRpp: sizes checked %d (mismatches %d), offsets checked %d (mismatches %d), "
            "member diffs %d, skipped %d"
            % (
                yrpp_check["size_checks"],
                len(yrpp_check["size_mismatches"]),
                yrpp_check["offset_checks"],
                len(yrpp_check["offset_mismatches"]),
                len(yrpp_check["member_diffs"]),
                len(yrpp_check["skipped"]),
            )
        )
        print("  classes compared: %d, unresolved %d, skipped %d" % (
            yrpp_check["classes_compared"],
            len(yrpp_check["unresolved"]),
            len(yrpp_check["skipped"]),
        ))
        for row in yrpp_check["size_mismatches"]:
            print("  SIZE %s: YRpp %s, layouts %s (%s)"
                  % (row["class"], row["yrpp"], row["layouts"], row["header"]))
        for row in yrpp_check["offset_mismatches"][:10]:
            print("  OFFSET %s: %s -> %s, gap %d bytes (%s)"
                  % (row["class"], row["previous"], row["member"], row["gap"], row["header"]))
        for row in yrpp_check["member_diffs"][:10]:
            print("  MEMBER %s::%s (%s)" % (row["class"], row["member"], row["where"]))
    print("written:", out_path)
    return 0


if __name__ == "__main__":
    sys.exit(main())

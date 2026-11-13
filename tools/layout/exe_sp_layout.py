"""Layout build for the retail CoD single-player executable (CodSP.exe), cf. exe_layout.py.

The retail image, function list, manifest and storage table are the SP patch's (tools/layout/sp_version.py):
for 1.1 references/CodSP.exe, tools/layout/funcs_sp.json, tools/layout/exe_sp_layout.json,
exe_sp_storage.json, build/sp/sp_src_names*.json; for 1.3 references/CoDSP-1.3.exe and the
"_1.3" files (funcs_sp_1.3.json, exe_sp_layout_1.3.json, exe_sp_storage_1.3.json) with
build/sp/1.3/sp_src_names*.json. The paths below name the 1.1 files.

usage:
  python tools/layout/exe_sp_layout.py --align [--baseline TAG] [--jobs N]
        record where each definition of the tree goes: pairs the retail functions
        (tools/layout/funcs_sp.json) with the functions of a regular source-order build
        build/TAG/CodSP.exe (default tag vc7_sp), aligns every unit's definitions with that
        build's map, and writes tools/layout/exe_sp_layout.json "functions"
  python tools/layout/exe_sp_layout.py --build [--only a.c,b.c] [--jobs N]
  python tools/layout/exe_sp_layout.py --link
        build/$VC7_TAG (default vc7_sp_exe_layout)/CodSP.exe in retail layout
  python tools/layout/exe_sp_layout.py --report [--exe PATH]
        (also after --build/--link) the whole-file comparison with references/CodSP.exe, outside the
        SafeDisc artifacts of that decrypted dump (tools/layout/exe_sp_safedisc.py)

This is exe_layout.py's Executable for the CodSP project (src/CodSP.vcxproj, the SP flags and
link order of build.py / link_order.json "CodSP"), with an SP manifest tools/layout/exe_sp_layout.json:

  functions          {object: [{name, occ, raddr, ...}]}: each unit's function definitions are
                     emitted in retail address order (file-scope declarations stay in place;
                     definitions without a retail address stay after their source predecessor)
  exclude_sources    project units the retail-layout build leaves out (as build.py EXCLUDE_SOURCES)
  link_libs          import and runtime libraries, in retail's import directory order
  library_objects    non-/GL objects compiled from tools/layout/<source> and linked after the units
                     (RAD's mss32.lib static member, as build.py LIBRARY_OBJECTS), unless the
                     generated imports place them ("imports")
  crt_order, imports, crt_section_align, retain_source_order, keep_system_header_functions,
  definition_anchors, declaration_rewrites
                     as in exe_layout.py (MP's keys, same meaning; crt_order from exe_sp_crt.py,
                     imports = exe_sp_imports.json from exe_sp_imports.py)
  place_storage      zero-initialised objects at their retail addresses: tools/layout/exe_sp_storage.json
                     (exe_sp_storage.py), applied by dll_storage under the module name "exe"; a row
                     with role "external" (a C++ object whose constant-constructed definition a
                     declaration_rewrite removes: splines' vec_zero) is defined under its decorated
                     name by a generated COFF object (objects_for_link)
  storage_qualified_scopes / storage_hoist_locals
                     function names whose local statics are told apart by class (getPosition,
                     operator[]); C++ local statics hoisted to file statics instead of wrapped with
                     their function (idVec3::string's index and str, which retail keeps apart)
  storage_unplaced_units / unit_prelude
                     units whose storage stays where LINK puts it / text put ahead of a unit (unused now)
  historical_metadata  link timestamp, PDB identity and path, Rich record (exe_metadata.py)
  function_list_additions
                     [[start, name, end, 0]] retail functions tools/layout/funcs_sp.json does not
                     list (jpeg_default_colorspace / jpeg_set_colorspace: switch tables the function
                     scan stopped at); pair() and the report use the list with these rows (funcs_rows)

--stamp writes the historical metadata only when the stamped image equals references/CodSP.exe
outside the SafeDisc artifacts; the report always measures the stamped image (in memory).

The pairing --align uses (and that sp_cmp.py uses for its names): the source name of a retail
function (build/sp/sp_src_names*.json, else funcs_sp.json without a Mac "_m"), then masked code
equality unique on both sides, then equal runs of unpaired functions between two pairs that are
neighbours in one object. No retail bytes reach the build; the reference image is read for the
pairing and the report only.
"""
import argparse
import collections
import difflib
import glob
import hashlib
import json
import os
from pathlib import Path
import re
import sys

os.environ.setdefault("VC7_TAG", "vc7_sp_exe_layout")
HERE = Path(os.path.abspath(__file__)).parent
sys.path.insert(0, str(HERE))
import build as vc7  # noqa: E402
import dll_layout  # noqa: E402
import exe_layout  # noqa: E402  (MP executable layout; used unchanged)
import sp_version  # noqa: E402

dll_layout.MODULES.setdefault("sp_exe", ("CodSP", "CodSP.exe"))
_split_functions = exe_layout.split_functions


def split_functions(text):
    """exe_layout.split_functions without template definitions (splines' util_list.h idList<type>
    members): they stay where the header defines them, neither ordered nor counted, and get no
    namespace-scope prototype (C2761). Installed for exe_layout's Executable in this process only."""
    return [f for f in _split_functions(text)
            if not re.sub(r"^\s*#[^\n]*", "", text[f[0]:f[3]], flags=re.M).lstrip().startswith("template")]


exe_layout.split_functions = split_functions
ROOT = Path(vc7.ROOT)
OUT = Path(vc7.OUT)
MANIFEST = sp_version.versioned(HERE / "exe_sp_layout.json")
REFERENCE = sp_version.EXE
FUNCS = sp_version.versioned(ROOT / "tools" / "fidelity" / "funcs_sp.json")
MAP_FN = re.compile(r"^ 0001:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8}) (f)? ?(i)?\s+(\S+)\s*$")
CPP_SPECIAL = {"0": None, "1": None, "2": "operator new", "3": "operator delete", "4": "operator=",
               "5": "operator>>", "6": "operator<<", "7": "operator!", "8": "operator==", "9": "operator!=",
               "A": "operator[]", "D": "operator*", "E": "operator++", "F": "operator--", "G": "operator-",
               "H": "operator+", "K": "operator/", "L": "operator%", "M": "operator<", "N": "operator<=",
               "O": "operator>", "P": "operator>=", "R": "operator()", "X": "operator*=", "Y": "operator+=",
               "Z": "operator-=", "_0": "operator/=", "_4": "operator&="}


# ---------------------------------------------------------------- pairing retail <-> built

def funcs_rows():
    """funcs_sp.json's rows plus the manifest's "function_list_additions", sorted"""
    rows = json.loads(FUNCS.read_text())
    extra = json.loads(MANIFEST.read_text()).get("function_list_additions", []) if MANIFEST.exists() else []
    have = {r[0] for r in rows}
    rows += [[int(s, 16), n, int(e, 16), f] for s, n, e, f in extra if int(s, 16) not in have]
    return sorted(rows)


def source_names():
    names = {}
    for path in sorted(glob.glob(str(sp_version.EXE_DATA / "sp_src_names*.json"))):
        names.update({int(k, 16): v for k, v in json.loads(Path(path).read_text()).items()})
    return names


def pair(exe):
    """[{raddr, rend, rname, taddr, tend, key, obj, how, identical}] for an SP build's functions."""
    import func_discover as fd
    import sp_pair as P
    from sp_check import map_functions
    rows = funcs_rows()
    src = source_names()
    mf = map_functions(os.path.splitext(str(exe))[0] + ".map")
    rimg, timg = fd.Image(str(REFERENCE)), fd.Image(str(exe))
    lookup = {}
    for va, end, key, obj in mf:
        name = key.split("|", 1)[0]
        m = re.match(r"^[_@]?(.+?)(@\d+)?$", name)
        plain = m.group(1) if m else name
        for k in (plain, plain + "|" + obj, key):
            lookup.setdefault(k, va)
    tinfo = {va: (end, key, obj) for va, end, key, obj in mf}
    rend = {s: e for s, n, e, _ in rows}
    rname = {s: n for s, n, e, _ in rows}
    pairs, used = {}, set()
    for s, name0, e, _ in rows:
        t = lookup.get(src.get(s) or re.sub(r"_m$", "", name0))
        if t is not None and t not in used:
            pairs[s] = (t, "name")
            used.add(t)
    cache = {}

    def code(img, lo, hi):
        key = (id(img), lo)
        if key not in cache:
            ins = P.masked(img, lo, hi)[0]
            while ins and ins[-1] in P.PAD_INSNS:
                ins = ins[:-1]
            cache[key] = tuple(ins)
        return cache[key]
    by_r, by_t = collections.defaultdict(list), collections.defaultdict(list)
    for s, n, e, _ in rows:
        if s not in pairs:
            by_r[code(rimg, s, e)].append(s)
    for va, end, key, obj in mf:
        if va not in used:
            by_t[code(timg, va, end)].append(va)
    for c, rs in by_r.items():
        ts = by_t.get(c)
        if c and len(rs) == 1 and ts and len(ts) == 1:
            pairs[rs[0]] = (ts[0], "code")
            used.add(ts[0])
    by_obj = collections.defaultdict(list)
    for va, end, key, obj in mf:
        by_obj[obj].append(va)
    order = [s for s, n, e, _ in rows]
    index = {s: k for k, s in enumerate(order)}
    t2r = {t: s for s, (t, h) in pairs.items()}
    changed = True
    while changed:
        changed = False
        for obj, vas in by_obj.items():
            k = 0
            while k < len(vas):
                if vas[k] not in t2r:
                    k += 1
                    continue
                j = k + 1
                while j < len(vas) and vas[j] not in t2r:
                    j += 1
                gap = vas[k + 1:j]
                if gap and j < len(vas):
                    r0, r1 = index[t2r[vas[k]]], index[t2r[vas[j]]]
                    cand = order[r0 + 1:r1]
                    if r1 > r0 and len(cand) == len(gap) and not any(c in pairs for c in cand):
                        for tv, rs in zip(gap, cand):
                            pairs[rs] = (tv, "order")
                            t2r[tv] = rs
                            used.add(tv)
                        changed = True
                k = j
    # 4. a retail function left over between two pairs of one object: the object's unpaired functions
    #    with the same masked code, in order (Scr_GetNumScriptThreads' `xor eax,eax; ret` is not
    #    unique in the image, and the tree defines it far from its retail neighbours)
    obj_of = {va: obj for va, end, key, obj in mf}
    free = collections.defaultdict(list)
    for va, end, key, obj in mf:
        if va not in used:
            free[(obj, code(timg, va, end))].append(va)
    for k, (s, n, e, _) in enumerate(rows):
        if s in pairs:
            continue
        prev = next((rows[i][0] for i in range(k - 1, -1, -1) if rows[i][0] in pairs), None)
        nxt = next((rows[i][0] for i in range(k + 1, len(rows)) if rows[i][0] in pairs), None)
        objs = {obj_of[pairs[x][0]] for x in (prev, nxt) if x is not None}
        if len(objs) != 1:
            continue
        cand = free.get((objs.pop(), code(rimg, s, e)), [])
        if code(rimg, s, e) and cand:
            t = cand.pop(0)
            pairs[s] = (t, "object")
            used.add(t)
    out = []
    for s, (t, how) in sorted(pairs.items()):
        end, key, obj = tinfo[t]
        out.append(dict(raddr=hex(s), rend=hex(rend[s]), rname=rname[s], taddr=hex(t), tend=hex(end), key=key,
                        obj=obj, how=how, identical=code(rimg, s, rend[s]) == code(timg, t, end)))
    return out


# ---------------------------------------------------------------- the module

def plain(symbol):
    """map symbol -> the identifier split_functions names its definition by"""
    if symbol.startswith("??"):
        m = re.match(r"^\?\?(_?[0-9A-Z])(\w+)@", symbol)
        if m:
            special = CPP_SPECIAL.get(m[1], "?" + m[1])
            return m[2] if special is None else special
        return symbol
    if symbol.startswith("?"):
        return symbol[1:].split("@", 1)[0]
    s = symbol[1:] if symbol[:1] in "_@" else symbol
    return re.sub(r"@\d+$", "", s)


import dll_storage  # noqa: E402
_storage_manifest_path = dll_storage.manifest_path
STORAGE = sp_version.versioned(HERE / "exe_sp_storage.json")


def storage_manifest_path(module):
    """dll_storage's manifest for the "exe" storage of this process: the SP one (exe_sp_storage.py)"""
    return STORAGE if module == "exe" else _storage_manifest_path(module)


dll_storage.manifest_path = storage_manifest_path
_parse_listing = dll_storage.parse_listing
UNPLACED_STORAGE = set()
_LAYOUT = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
# manifest "storage_qualified_scopes": function names whose local statics are told apart by class
# (splines' getPosition of three position classes, idStr's operator[]): their storage scope is
# "Class::function", as the storage units name those definitions (unit_init)
QUALIFIED_SCOPES = set(_LAYOUT.get("storage_qualified_scopes", []))
# manifest "storage_hoist_locals": C++ function-local statics (COMDATs, which dll_storage would wrap with
# their function) hoisted to file statics instead, so that each gets its own subsection (splines
# idVec3::string's index and str, which retail keeps apart)
HOIST_LOCALS = set(_LAYOUT.get("storage_hoist_locals", []))
# manifest "storage_unplaced_symbols": zero-initialised objects left where LINK puts them (the unreferenced
# static stand-ins a declaration_rewrite gives the splines' role "external" objects, which LTCG discards)
UNPLACED_STORAGE.update(_LAYOUT.get("storage_unplaced_symbols", []))
_c_name = dll_storage.c_name
OPERATOR_LOCAL = re.compile(r"^\?(\$?\w+)@\?([0-9A-P]+)@?\?\?\?(_?[0-9A-Z])(\w+)@")
MEMBER_LOCAL = re.compile(r"^\?(\$?\w+)@\?([0-9A-P]+)@?\?\?(\w+)@(\w+)@@")


def c_name(row):
    """dll_storage.c_name, with the class-qualified scope of a local static of a QUALIFIED_SCOPES function
    (?interpolatedPos@?1??getPosition@idSplineList@@... -> idSplineList::getPosition), operators included
    (?dummy@?1???AidStr@@... -> idStr::operator[])"""
    m = OPERATOR_LOCAL.match(row["name"])
    if m and CPP_SPECIAL.get(m[3]) in QUALIFIED_SCOPES:
        return m[1], "%s::%s" % (m[4], CPP_SPECIAL[m[3]])
    name, scope = _c_name(row)
    m = MEMBER_LOCAL.match(row["name"])
    if scope in QUALIFIED_SCOPES and m and m[3] == scope:
        scope = "%s::%s" % (m[4], scope)
    return name, scope


dll_storage.c_name = c_name
_unit_init = dll_storage.Unit.__init__


def unit_init(self, obj, source, split_functions):
    """dll_storage.Unit with the out-of-class definitions of QUALIFIED_SCOPES functions named
    "Class::function" (c_name's scope for their local statics)"""
    _unit_init(self, obj, source, split_functions)
    if QUALIFIED_SCOPES:
        named = []
        for a, e, n, b, st in self.functions:
            if n in QUALIFIED_SCOPES:
                m = re.search(r"(\w+)\s*::\s*" + re.escape(n) + r"\s*\(", self.clean[a:b])
                if m:
                    n = "%s::%s" % (m[1], n)
            named.append((a, e, n, b, st))
        self.functions = named


dll_storage.Unit.__init__ = unit_init


def parse_listing(text):
    """dll_storage.parse_listing without the zero-initialised objects dll_storage cannot name (the local
    statics of other C++ operators); they stay where LINK puts them (UNPLACED_STORAGE lists them). A
    HOIST_LOCALS row loses its wrap mark."""
    rows = []
    for row in _parse_listing(text):
        if row["name"] in UNPLACED_STORAGE:
            continue
        try:
            dll_storage.c_name(row)
        except RuntimeError:
            UNPLACED_STORAGE.add(row["name"])
            continue
        if row["name"] in HOIST_LOCALS:
            row.pop("wrap", None)
        m = OPERATOR_LOCAL.match(row["name"])
        if m and CPP_SPECIAL.get(m[3]) in QUALIFIED_SCOPES:
            # a C++ operator's local static (a public COMDAT like CXXLOCAL's): wrapped with its function
            row.update(kind="local", wrap=True)
        rows.append(row)
    return rows


dll_storage.parse_listing = parse_listing
_storage_plan = dll_storage.Storage.plan


def storage_plan(self):
    """Storage.plan without the objects whose definition dll_storage's declaration parser cannot find
    (a C++ object constructed with arguments; the splines ones are role "external" rows instead) or
    cannot attribute to one function: they stay where LINK puts them, and the rewrite check skips
    them (UNPLACED_STORAGE)."""
    _storage_plan(self)
    units, keep = {}, []
    skip = set(getattr(self.m, "manifest", {}).get("storage_unplaced_units", []))
    # a C++ function with construction-guarded (wrapped) and plain local statics: dll_storage wraps the
    # function and also hoists the plain ones, which then stay in the shared .bss (splines idVec3::string)
    kinds = collections.defaultdict(set)
    for o in self.objects:
        if o["scope"] is not None:
            kinds[(o["obj"], o["scope"])].add(bool(o.get("wrap")))
    mixed = {k for k, v in kinds.items() if len(v) > 1}
    # a wrapped function whose local static has an explicit zero initializer: VC7 keeps that one in the
    # default _BSS whatever bss_seg says (splines idVec3::string's `static int index = 0;`)
    for o in self.objects:
        if o.get("wrap") and (o["obj"], o["scope"]) not in mixed:
            unit = units.get(o["obj"])
            if unit is None:
                unit = units[o["obj"]] = dll_storage.Unit(o["obj"], self.sources[o["obj"]], self.split)
            bodies = [self.sources[o["obj"]][b:e] for a, e, n, b, st in unit.functions if n == o["scope"]]
            if any(re.search(r"\bstatic\b[^;={}]*=\s*0\s*;", body) for body in bodies):
                mixed.add((o["obj"], o["scope"]))
    for o in self.objects:
        if o["obj"] in skip or (o["obj"], o["scope"]) in mixed:
            UNPLACED_STORAGE.add(o["symbol"])
            continue
        if o["kind"] == "common":
            keep.append(o)
            continue
        unit = units.get(o["obj"])
        if unit is None:
            unit = units[o["obj"]] = dll_storage.Unit(o["obj"], self.sources[o["obj"]], self.split)
        # a local static of one of several same-named functions that declare it cannot be told apart by
        # its function name (overloads without that static do not count: math_matrix's toMatrix)
        declaring = [f for f in unit.functions if f[2] == o["scope"] and
                     re.search(r"\bstatic\b[^;{}]*\b%s\b" % re.escape(o["name"].lstrip("$")), unit.clean[f[3]:f[1]])]
        ambiguous = o["scope"] is not None and not o["name"].startswith("$") and len(declaring) > 1
        if not ambiguous and (o.get("wrap") or unit.find(o["name"], o["scope"])):
            keep.append(o)
        else:
            UNPLACED_STORAGE.add(o["symbol"])
    # a COMDAT local static that several units emit (util_str.h idStr::operator[]'s dummy): every copy
    # goes to the subsection of the placed one, whichever copy LINK keeps
    placed = {o["symbol"]: o["section"] for o in keep if o["section"] and not o["section"].startswith(".bss$Z")}
    for o in keep:
        if o["section"] and o["section"].startswith(".bss$Z") and o["symbol"] in placed:
            o["section"] = placed[o["symbol"]]
            if o["key"] in getattr(self, "missing", []):
                self.missing.remove(o["key"])
    self.objects = keep
    self.by_key = {o["key"]: o for o in self.objects}


dll_storage.Storage.plan = storage_plan
_storage_source = dll_storage.Storage.storage_source


def storage_source(self, *args, **kwargs):
    """Storage.storage_source; a discovery build also defines the manifest's "raw_storage" objects
    ({C name: bytes}: storage whose definition a declaration_rewrite removed, theFxHelper) as communals,
    which the placement build then defines at their retail address (role "crt" rows)."""
    text = _storage_source(self, *args, **kwargs)
    if self.discover:
        raw = getattr(self.m, "manifest", {}).get("raw_storage", {})
        text += "".join("unsigned char %s[%d];\n" % (name, size) for name, size in sorted(raw.items()))
    return text


dll_storage.Storage.storage_source = storage_source
_objects_for_link = dll_storage.Storage.objects_for_link


def external_storage_object(rows, path):
    """A COFF object defining each row's "symbol" (any decorated name) alone in a zero-initialised
    subsection .bss$<retail address> of its size (coff_writer's layout, without raw data). A row with
    "comdat" makes it a select-any COMDAT, which the unit's own select-any definition loses to."""
    import struct
    strings = bytearray()

    def name_field(text):
        raw = text.encode("ascii")
        if len(raw) <= 8:
            return raw.ljust(8, b"\0")
        offset = 4 + len(strings)
        strings.extend(raw + b"\0")
        return struct.pack("<II", 0, offset)

    sections, symbols = [], []
    for k, r in enumerate(rows):
        name = ".bss$%08X" % int(r["address"], 16)
        f = name_field(name)
        sections.append((f if f[:4] != b"\0\0\0\0" else ("/%d" % struct.unpack("<II", f)[1]).encode("ascii").ljust(8, b"\0"),
                         r["size"], bool(r.get("comdat"))))
        if r.get("comdat"):
            # the section symbol with its section-definition aux record: IMAGE_COMDAT_SELECT_ANY
            symbols.append(name_field(name) + struct.pack("<IhHBB", 0, k + 1, 0, 3, 1))
            symbols.append(struct.pack("<IHHIHB3x", r["size"], 0, 0, 0, 0, 2))
        symbols.append(name_field(r["symbol"]) + struct.pack("<IhHBB", 0, k + 1, 0, 2, 0))
    symtab = 20 + 40 * len(sections)
    out = bytearray(struct.pack("<HHIIIHH", 0x14C, len(sections), 0, symtab, len(symbols), 0, 0))
    for name, size, comdat in sections:
        # IMAGE_SCN_CNT_UNINITIALIZED_DATA | IMAGE_SCN_ALIGN_1BYTES | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE
        # (| IMAGE_SCN_LNK_COMDAT)
        out += name + struct.pack("<IIIIIIHHI", 0, 0, size, 0, 0, 0, 0, 0, 0xC0100080 | (0x1000 if comdat else 0))
    for record in symbols:
        out += record
    out += struct.pack("<I", 4 + len(strings)) + strings
    Path(path).write_bytes(bytes(out))


def objects_for_link(self, *args, **kwargs):
    """Storage.objects_for_link, plus the role "external" rows (C++ objects whose constant-constructed
    definition a declaration_rewrite removed, splines' vec_zero: a bss_seg pragma would make VC7 emit a
    dynamic initializer) defined under their decorated names at their retail addresses (a discovery
    build, which loads no storage table, takes them from the existing one: the source has no
    definition of them to discover)"""
    out = _objects_for_link(self, *args, **kwargs)
    manifest = self.manifest
    if manifest is None and STORAGE.exists():
        manifest = json.loads(STORAGE.read_text())
    rows = [r for r in (manifest or {}).get("zero_storage", []) if r.get("role") == "external"]
    if rows:
        path = self.work / (self.name + "_external_storage.obj")
        external_storage_object(rows, path)
        out.append(str(path))
    return out


dll_storage.Storage.objects_for_link = objects_for_link


class SpExecutable(exe_layout.Executable):
    def __init__(self, manifest_path=MANIFEST):
        dll_layout.Module.__init__(self, "sp_exe")
        self.emitted_order = {}   # Executable.ordered_source records it (Executable.__init__ is not run)
        # dll_storage keys its executable rules (strong data symbols, communal listing sizes) on the
        # name "exe"; its manifest is exe_sp_storage.json in this process (storage_manifest_path)
        self.module = "exe"
        self.manifest_path = Path(manifest_path)
        self.manifest = json.loads(self.manifest_path.read_text()) if self.manifest_path.exists() else {}

    def ordered_source(self, obj, text, source):
        """Executable.ordered_source, then the manifest's "unit_prelude" {obj: text} ahead of the unit"""
        text, moved = super().ordered_source(obj, text, source)
        prelude = self.manifest.get("unit_prelude", {}).get(obj)
        return (prelude + "\n" + text if prelude else text), moved

    def definitions(self, obj, text):
        """[(name, occurrence)] of a unit's definitions, as Executable.ordered_source counts them"""
        functions = exe_layout.split_functions(text)
        if obj in self.manifest.get("keep_system_header_functions", []):
            functions = [f for f in functions if not exe_layout.system_header_at(text, f[0])]
        occ, out = collections.Counter(), []
        for a, e, name, b, st in functions:
            out.append((name, occ[name]))
            occ[name] += 1
        return out

    def align_from(self, baseline, jobs):
        """manifest "functions" from a regular (source-order) build of the current tree"""
        exe = ROOT / "build" / baseline / "CodSP.exe"
        pairs = {int(p["taddr"], 16): p for p in pair(exe)}
        symbols = collections.defaultdict(list)
        for line in open(exe.with_suffix(".map"), errors="replace"):
            m = MAP_FN.match(line)
            if m and m[4]:
                symbols[m[6]].append((int(m[3], 16), m[2]))
        texts = self.preprocess_all(jobs)
        layout, stats = {}, collections.Counter()
        for f, obj in self.objs:
            defs = self.definitions(obj, texts[obj])
            syms = sorted(symbols.get(obj, []))
            sm = difflib.SequenceMatcher(None, [re.sub(r"\s+", "", n) for n, o in defs], [plain(s) for va, s in syms],
                                         autojunk=False)
            at = {}
            for i, j, size in sm.get_matching_blocks():
                for k in range(size):
                    at[i + k] = syms[j + k][0]
            entries = []
            for k, (name, occ) in enumerate(defs):
                va = at.get(k)
                p = pairs.get(va) if va is not None else None
                entries.append(dict(name=name, occ=occ, taddr=hex(va) if va is not None else None,
                                    raddr=p["raddr"] if p else None, retail_name=p["rname"] if p else None,
                                    status=("identical" if p["identical"] else "differs") if p else
                                    ("unpaired" if va is not None else "tree_only")))
                stats[entries[-1]["status"]] += 1
            if entries:
                layout[obj] = entries
        self.manifest["functions"] = layout
        self.manifest.setdefault("layout_notes", {})["functions"] = (
            "exe_sp_layout.py --align --baseline %s (pairing: source names, unique masked code, runs in order)" % baseline)
        self.manifest_path.write_text(json.dumps(self.manifest, indent=1) + "\n")
        print("aligned %d units: %s -> %s" % (len(layout), dict(stats), self.manifest_path))

    def compile_library_objects(self):
        """manifest "library_objects" (tools/layout/<source>) as non-/GL objects in the unit directory"""
        if self.manifest.get("imports"):
            return []
        names = []
        for source in self.manifest.get("library_objects", []):
            out = self.work / (Path(source).stem + ".obj")
            self.run([vc7.tool("cl"), "/nologo", "/c", "/TC", "/MT", "/O2", "/W1", "/Zl", "/Fo" + str(out),
                      str(HERE / source)], self.work / (Path(source).stem + ".compile.log"))
            names.append(out.name)
        return names

    def link_order(self):
        return super().link_order() + getattr(self, "library_names", [])

    def link(self):
        self.library_names = self.compile_library_objects()
        return super().link()


# ---------------------------------------------------------------- report

def stamped_bytes(exe, meta):
    """the linked image with the historical metadata applied (exe_metadata.stamp_bytes), in memory"""
    import exe_metadata
    return exe_metadata.stamp_bytes(Path(exe).read_bytes(), meta)[0]


def stamp(exe, meta):
    """Write the historical metadata into exe (keeping CodSP.unstamped.exe / .pdb) only if the stamped
    image equals the decrypted retail image outside the SafeDisc artifacts."""
    import shutil
    import exe_sp_safedisc as sd
    exe = Path(exe)
    data, ref = stamped_bytes(exe, meta), REFERENCE.read_bytes()
    masked = {a["offset"] + k for a in sd.artifacts() for k in range(a["size"])}
    differ = [k for k in range(min(len(data), len(ref))) if data[k] != ref[k] and k not in masked]
    if differ or len(data) != len(ref):
        print("stamp refused: %d bytes differ outside the SafeDisc artifacts (first at file offset 0x%x)" % (
            len(differ) + abs(len(data) - len(ref)), differ[0] if differ else min(len(data), len(ref))))
        return False
    exe.with_suffix(".unstamped.exe").write_bytes(exe.read_bytes())
    pdb = exe.with_suffix(".pdb")
    if pdb.exists():
        from ui_metadata import stamp_pdb
        shutil.copy2(pdb, pdb.with_suffix(".unstamped.pdb"))
        stamp_pdb(pdb, meta)
    exe.write_bytes(data)
    print("stamped: image identical to the decrypted retail image outside the SafeDisc artifacts")
    return True


def report(exe, out_json=None, meta=None):
    """functions at their retail address, sections and bytes equal, outside the SafeDisc artifacts
    (with meta: of the image as the historical metadata would stamp it)"""
    import pefile
    import exe_sp_safedisc as sd
    ref_bytes = REFERENCE.read_bytes()
    tree_bytes = Path(exe).read_bytes()
    if meta:
        try:
            tree_bytes = stamped_bytes(exe, meta)
        except Exception as error:   # e.g. a build linked without /PDBALTPATH
            print("report: not stamped (%s)" % error)
    ref, tree = pefile.PE(data=ref_bytes, fast_load=True), pefile.PE(data=tree_bytes, fast_load=True)
    masks = sd.artifacts()
    masked = bytearray(len(ref_bytes))
    for a in masks:
        for k in range(a["offset"], a["offset"] + a["size"]):
            masked[k] = 1

    def rva_off(pe, rva):
        for s in pe.sections:
            if s.VirtualAddress <= rva < s.VirtualAddress + max(s.SizeOfRawData, s.Misc_VirtualSize):
                return s.PointerToRawData + rva - s.VirtualAddress if rva - s.VirtualAddress < s.SizeOfRawData else None
        return rva if rva < pe.OPTIONAL_HEADER.SizeOfHeaders else None

    base = ref.OPTIONAL_HEADER.ImageBase
    funcs = funcs_rows()
    same = same_masked = 0
    first = None
    for s, name, e, _ in funcs:
        ro, to = rva_off(ref, s - base), rva_off(tree, s - base)
        if ro is None or to is None:
            continue
        a, b = ref_bytes[ro:ro + e - s], tree_bytes[to:to + e - s]
        if a == b:
            same += 1
        if len(a) == len(b) and all(x == y or masked[ro + k] for k, (x, y) in enumerate(zip(a, b))):
            same_masked += 1
        elif first is None:
            first = (hex(s), name)
    sections = []
    total = total_same = total_masked = 0
    for rs in ref.sections:
        ts = next((t for t in tree.sections if t.Name == rs.Name), None)
        name = rs.Name.rstrip(b"\0").decode()
        if ts is None:
            sections.append(dict(name=name, missing=True))
            continue
        ra, ta = rs.PointerToRawData, ts.PointerToRawData
        n = rs.SizeOfRawData
        diff = sum(1 for k in range(n) if (ta + k >= len(tree_bytes) or ref_bytes[ra + k] != tree_bytes[ta + k])
                   and not masked[ra + k])
        art = sum(masked[ra:ra + n])
        sections.append(dict(name=name, retail_vsize=hex(rs.Misc_VirtualSize), tree_vsize=hex(ts.Misc_VirtualSize),
                             retail_va=hex(rs.VirtualAddress), tree_va=hex(ts.VirtualAddress), raw=n,
                             differing_bytes=diff, artifact_bytes=art))
    n = min(len(ref_bytes), len(tree_bytes))
    whole_diff = sum(1 for k in range(n) if ref_bytes[k] != tree_bytes[k] and not masked[k]) + abs(len(ref_bytes) - len(tree_bytes))
    header_diff = sum(1 for k in range(0x1000) if ref_bytes[k] != tree_bytes[k] and not masked[k])
    placed = None
    if Path(exe).with_suffix(".map").exists():
        pairs = pair(exe)
        placed = sum(p["raddr"] == p["taddr"] for p in pairs)
        print("Functions at their retail address (paired by name/code/order): %d/%d, %d of them identical by masked code "
              "(%d paired, %d identical)" % (placed, len(funcs), sum(p["raddr"] == p["taddr"] and p["identical"] for p in pairs),
                                             len(pairs), sum(p["identical"] for p in pairs)))
    summary = dict(exe=str(exe), functions=len(funcs), at_retail_address=placed, at_retail_address_identical=same,
                   at_retail_address_identical_outside_artifacts=same_masked, first_displaced=first,
                   sections=sections, header_differing_bytes=header_diff, file_size=[len(ref_bytes), len(tree_bytes)],
                   differing_bytes_outside_artifacts=whole_diff, artifact_bytes=sum(masked),
                   tree_sha256=hashlib.sha256(tree_bytes).hexdigest())
    print("Functions byte-identical at their retail address: %d/%d (%d counting the SafeDisc artifacts as equal)"
          % (same, len(funcs), same_masked))
    if first:
        print("  first one that is not:", first[1], first[0])
    for s in sections:
        if s.get("missing"):
            print("  %-7s missing" % s["name"])
        else:
            print("  %-7s va %s/%s vsize %s/%s: %d of %d bytes differ (%d artifact bytes masked)" % (
                s["name"], s["retail_va"], s["tree_va"], s["retail_vsize"], s["tree_vsize"], s["differing_bytes"],
                s["raw"], s["artifact_bytes"]))
    print("  headers: %d bytes differ; whole file %d/%d bytes, %d differ outside %d artifact bytes" % (
        header_diff, len(tree_bytes), len(ref_bytes), whole_diff, sum(masked)))
    if out_json:
        Path(out_json).write_text(json.dumps(summary, indent=1) + "\n")
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--align", action="store_true")
    parser.add_argument("--baseline", default="vc7_sp")
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--link", action="store_true")
    parser.add_argument("--only")
    parser.add_argument("--jobs", type=int, default=6)
    parser.add_argument("--manifest", type=Path, default=MANIFEST)
    parser.add_argument("--report", action="store_true")
    parser.add_argument("--no-report", action="store_true",
                        help="build only: no comparison with the decrypted retail image (tools/build.py stamps)")
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--stamp", action="store_true",
                        help="write the historical metadata (only when the stamped image equals retail outside the SafeDisc artifacts)")
    args = parser.parse_args()
    module = SpExecutable(args.manifest)
    module.exclude_sources()
    os.environ["VC7_STORAGE"] = "1" if module.manifest.get("place_storage") else "0"
    if module.manifest.get("place_storage") and (args.only or args.link):
        # incremental build: the module-wide plan the last full build of build/$VC7_TAG saved
        module.storage = dll_storage.CachedStorage(module)
    if args.align:
        module.align_from(args.baseline, args.jobs)
    target = None
    if args.build:
        if args.only:
            only = {name.lower() for name in args.only.split(",")}
            selected = [(f, o) for f, o in module.objs if Path(f.replace("\\", "/")).name.lower() in only]
            if len(selected) != len(only):
                raise ValueError("Source selection is missing or ambiguous")
            for f, o in selected:
                module.compile(f, o, module.preprocess(f, o))
            target = module.link()
        else:
            target = module.build(args.jobs)
    elif args.link:
        target = module.link()
    if target is not None:
        print("linked", target)
    meta = module.manifest.get("historical_metadata")
    if args.report or (target is not None and not args.no_report):
        exe = args.exe or target or OUT / "CodSP.exe"
        report(exe, Path(exe).with_suffix(".report.json"), meta)
    if args.stamp:
        if not stamp(args.exe or target or OUT / "CodSP.exe", meta):
            sys.exit(1)


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

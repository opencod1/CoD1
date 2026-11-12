"""Layout build for the retail CoD 1.1 single-player game DLL (gamex86.dll), cf. cgame_sp_layout.py.

usage: python tools/layout/game_sp_layout.py [--jobs N] [--no-stamp] [--natural-storage] [--no-pads] [--repad [--no-tail]]
       python tools/layout/game_sp_layout.py --write-functions [--map M] | --write-metadata | --write-pads [--map M]

Builds build/$VC7_TAG (default vc7_sp_game_layout)/main/gamex86.dll from src/game.vcxproj with the
regular SP game flags (build.py "game": every unit /TP); the manifest is tools/layout/game_sp_layout.json
(GAME_SP_LAYOUT_MANIFEST=<file> for a private copy; VC7_LAYOUT_OVERLAY=<dir> preprocesses
<dir>/<src-relative path> where it exists, and "probe_sources" adds units: probing only):

  functions          per unit, the retail address of each of its functions by decorated (C++) name;
                     within each unit the definitions are emitted in retail address order (file-scope
                     declarations keep their source positions, `#pragma optimize` / `auto_inline` states
                     travel with their functions: dll_layout.py's splitter). A definition is matched by
                     its qualified source name (Class::Method, Class::~Class); overloads of one name in
                     one unit by occurrence, in address order ("overloads" gives another order). Inline
                     member functions, template instantiations and header inlines are emitted where
                     the compiler puts them; a definition the manifest does not know stays after its
                     predecessor
  link_order         the object order of the retail link (tools/layout/link_order.json "game" otherwise)
  text_pads          {decorated name: bytes}: while a function is not identical yet its size can differ
                     from retail; a naked function of that many nop bytes after it keeps the functions
                     after it at their retail addresses. VC7's LTCG numbers every defined function (two
                     units, tools/layout/tie_probe.py) and breaks scheduling ties by those numbers mod 64:
                     31 empty naked functions (no bytes) before each pad make it 64 units, so the pads
                     move no tie (without them G_RunFrame lost its retail schedule)
  text_tail          {decorated name: bytes}: functions longer than their retail slot built in
                     .text$x, after all of .text (the page's slack after retail's last byte), their slot
                     padded; --repad chooses them and the pads from the last build's map (a longer
                     function left in place displaces the ones after it until a shorter one absorbs
                     the difference, or one just after it built at the end leaves its slot as the
                     padding that does); --repad builds up to four times until they no longer change
                     (a definition that moved to another unit regenerates "functions" from the map
                     first; a decorated name the game_src_names overrides changed is renamed)
  zero_storage       every zero-initialized object from storage_start on at its recovered retail
                     address: each keeps its definition in its unit, inside `#pragma bss_seg(".bss$<ADDRESS>")`
                     (a function-local static stays in its function, with
                     `__declspec(allocate(".bss$<ADDRESS>"))`), and LINK orders the subsections by name; a
                     generated game_zero_storage.cpp defines the gaps and the C runtime's communals
                     (tools/layout/game_sp_storage.py recovers the table). LTCG numbers a section name like a
                     symbol where it is first seen (dll_storage.py's section_predeclaration): a generated
                     /GL game_storage_sections.cpp linked ahead of every unit names every subsection
                     first, its units rounded up to a multiple of 64, so the placement moves no tie (a
                     subsection first named in its unit flipped G_RunFrame, ActorCmd_Teleport and
                     Path_BuildNodeVis; a local static hoisted to file scope is one more unit and
                     flipped them too). While the initialized data before them differs in size from
                     retail all objects sit at one offset from their retail address; a negative offset
                     becomes "storage_lead"
  crt_input_order    the LIBCMT members linked as objects in the order the retail link pulled them,
                     with the generated data objects of "crt_data_objects" (tools/layout/game_sp_crt.py);
                     "crt_library_members" are left to the library
  historical_metadata  timestamps, PDB identity and path, Rich header (ui_metadata.normalize;
                     --write-metadata records them from the retail image's headers)

--write-functions regenerates "functions" from tools/layout/funcs_game_sp.json, the source-name
overrides build/sp/game_src_names*.json (the names dll_sp_cmp.py compares by) and a built map (the
object of each function). Code, initialized data and relocations are generated by VC7; the retail
image is read only for comparison. The metadata step refuses unless every section payload already
equals retail. --natural-storage is a comparison build (function order only, storage and CRT order
left to LINK), the input game_sp_storage.py recovers the storage table from.
"""
import argparse
import collections
import concurrent.futures
import glob
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

os.environ.setdefault("VC7_TAG", "vc7_sp_game_layout")
import build as vc7  # noqa: E402
from dll_layout import split_functions, effective, transition  # noqa: E402  (pragma-aware, unchanged)
from cgame_sp_storage import brace_depths, DECLARATION  # noqa: E402  (unchanged)

# function pointers with any return type, arrays of them too:
# const char *( *Scr_GetString )( unsigned int num );  void ( *scr_gameExports[5] )( void );
POINTER = (r"(?m)^[ \t]*(?P<storage>static\s+|extern\s+)?(?P<ret>(?!extern\b|static\b)[A-Za-z_][\w \t]*?(?:\s*\*)*)\s*\(\s*\*\s*%s\s*(?P<dims>(?:\[[^\]\n]*\]\s*)*)\)"
           r"\s*\((?P<params>[^;]*?)\)\s*(?:=[^;]*)?;")


# an object of an unnamed struct type: static struct { ... } nodesInCylinder;
ANONYMOUS = r"(?m)^[ \t]*(?P<storage>static\s+)?(?P<type>struct\s*\{[^{}]*\})\s*%s\s*(?P<dims>(?:\[[^\]\n]*\]\s*)*);"


def declare(m, is_pointer, symbol):
    """cgame_sp_storage.declare with the pointer form's return type and array dimensions kept."""
    if is_pointer:
        params = ",".join(re.sub(r"\s*\b\w+\s*$", "", p.strip()) if re.search(r"[\w*]\s+\w+\s*$", p.strip()) else p.strip()
                          for p in m["params"].split(","))
        return "%s (*%s%s)(%s);" % (m["ret"].strip(), symbol, re.sub(r"\s+", "", m["dims"]), re.sub(r"\s*\*\s*", " *", params).strip())
    return m["type"].strip() + " " + symbol + m["dims"].strip() + ";"


def line_matches(pattern, name, text):
    """pattern % name matched at the start of each line that holds the name (a full scan of a unit's
    preprocessed text per object is too slow for the ~300 placed objects); an unnamed struct's
    definition spans lines, so that pattern scans the text."""
    rx = re.compile(pattern % re.escape(name))
    if pattern is ANONYMOUS:
        yield from rx.finditer(text)
        return
    starts = set()
    for m in re.finditer(r"\b%s\b" % re.escape(name), text):
        start = text.rfind("\n", 0, m.start()) + 1
        if start not in starts:
            starts.add(start)
            hit = rx.match(text, start)
            if hit:
                yield hit


def file_scope_matches(text, name, kind, depth=None):
    """cgame_sp_storage.file_scope_matches with pointer-returning function pointers: the object's
    file-scope definitions in a unit's preprocessed text, (match, is_pointer)."""
    depth = depth or brace_depths(text)
    out = []
    for is_pointer, pattern in ((False, DECLARATION), (True, POINTER), (False, ANONYMOUS)):
        if pattern is ANONYMOUS and kind != "static":
            continue
        for m in line_matches(pattern, name, text):
            storage = (m["storage"] or "").strip()
            if depth(m.start()) != 0 or storage == "extern":
                continue
            if not is_pointer and m["type"].strip() in ("return", "typedef", "struct", "union", "enum", ""):
                continue
            if (kind == "static") != (storage == "static"):
                continue
            out.append((m, is_pointer))
    return sorted(out, key=lambda x: x[0].start())

ROOT = Path(vc7.ROOT)
OUT = Path(vc7.OUT)
HERE = Path(os.path.abspath(__file__)).parent
PROJECT = "game"
WORK = OUT / PROJECT
TARGET = OUT / "main/gamex86.dll"
REFERENCE = ROOT / "references/cod1-windows/1.1/gamex86.dll"   # the SP modules are matched against 1.1
# probing only: GAME_SP_LAYOUT_MANIFEST=<file> builds from a private copy of the manifest
MANIFEST = Path(os.environ.get("GAME_SP_LAYOUT_MANIFEST") or Path(__file__).with_suffix(".json"))
FUNCS = HERE / "funcs_game_sp.json"
PAD = "glPad_"


def run(command, log):
    result = subprocess.run(command, env=vc7.env(), cwd=ROOT / "src", capture_output=True, text=True, errors="replace")
    log.write_text(" ".join(command) + "\n" + result.stdout + result.stderr)
    if result.returncode:
        raise RuntimeError(str(log) + "\n" + (result.stdout + result.stderr)[-4000:])
    return result.stdout



def object_names(project):
    seen = set()
    return [(f, vc7.objname(f, seen)) for f in project["files"]]


def plain(key):
    """A map key without the C / __stdcall / __fastcall decoration (C++ names stay decorated)."""
    return re.sub(r"^[_@]?(.+?)(@\d+)?$", r"\1", key.split("|")[0])


def source_key(decorated):
    """The qualified source name of a decorated function name: Name, Class::Method, Class::Class,
    Class::~Class; a C name as it is."""
    m = re.match(r"^\?\?([01])(\w+)@@", decorated)
    if m:
        return m[2] + "::" + ("~" if m[1] == "1" else "") + m[2]
    m = re.match(r"^\?(\w+)@((?:\w+@)+)@", decorated)
    if m:
        return "::".join(m[2].split("@")[-2::-1] + [m[1]])
    m = re.match(r"^\?(\w+)@@", decorated)
    if m:
        return m[1]
    return decorated


def definition_key(source, a, b, name):
    """The qualified name of a definition whose head is source[a:b] (split_functions' name)."""
    best = None
    for m in re.finditer(r"((?:\b\w+\s*::\s*)*)(~?)\s*\b" + re.escape(name) + r"\s*\(", source[a:b]):
        best = m
    if not best:
        return name
    return re.sub(r"\s+", "", best[1]) + best[2] + name


def retail_functions():
    """[(start, end, source name)] of the retail list, source names as dll_sp_cmp.py compares them."""
    names = {}
    for p in sorted(glob.glob(str(ROOT / "build/sp/game_src_names*.json"))):
        names.update({int(k, 16): v for k, v in json.load(open(p)).items()})
    return [(s, e, names.get(s) or re.sub(r"_m$", "", n)) for s, n, e, _ in sorted(json.loads(FUNCS.read_text()))]


def preprocess(file, flags):
    stem = Path(file.replace("\\", "/")).stem
    extra = vc7.file_flags(PROJECT, file, [])
    path = ROOT / "src" / file.replace("\\", "/")
    # probing only: VC7_LAYOUT_OVERLAY=<dir> preprocesses <dir>/<src-relative path> instead when it exists
    overlay = os.environ.get("VC7_LAYOUT_OVERLAY")
    if overlay and (Path(overlay) / file.replace("\\", "/")).exists():
        extra = extra + ["/I" + str(path.parent), "/I" + str(ROOT / "src")]
        path = Path(overlay) / file.replace("\\", "/")
    text = run([vc7.tool("cl")] + [f for f in flags + extra if f != "/c"] + ["/E", str(path)], WORK / (stem + ".preprocess.log"))
    return split_declarators(text[text.index("#line"):])


DECLARATORS = re.compile(r"(?m)^([ \t]*(?:static[ \t]+)?)([A-Za-z_][\w \t]*?\w)([ \t]+)((?:\*[ \t]*)*\w+(?:[ \t]*\[[^\]\n]*\])*"
                         r"(?:[ \t]*,[ \t]*(?:\*[ \t]*)*\w+(?:[ \t]*\[[^\]\n]*\])*)+)[ \t]*;")


def split_declarators(text):
    """File-scope declarations of several objects without initializers (`pushed_t pushed[N], *pushed_p;`)
    as one declaration each, so the storage rewrite can replace a single object's definition."""
    depth = brace_depths(text)

    def one(m):
        if depth(m.start()) or re.match(r"(?:return|typedef|extern|struct|union|enum)\b", m[2]):
            return m[0]
        return "\n".join(m[1] + m[2] + " " + d.strip() + ";" for d in m[4].split(","))
    return DECLARATORS.sub(one, text)


EXTERN_POINTER = POINTER


def extern_matches(text, name, depth):
    """The file-scope extern declarations of a global (a header's included): (match, is_pointer)."""
    out = []
    for is_pointer, pattern in ((False, DECLARATION), (True, EXTERN_POINTER)):
        for m in line_matches(pattern, name, text):
            if depth(m.start()) == 0 and (m["storage"] or "").strip() == "extern":
                out.append((m, is_pointer))
    return out


def section_name(row):
    return '".bss$%08X"' % int(row["address"], 16)


def bss_section(row):
    return "#pragma bss_seg(%s)" % section_name(row)


# a function-local static's declaration: `static` and the rest (an explicit `= 0` kept: still .bss)
LOCAL_DECLARATION = r"(?m)^([ \t]*static)(\s+[\w \t]+?\s*(?:\*\s*)*\b%s\s*(?:\[[^\]\n]*\]\s*)*(?:=\s*0\s*)?;)"


def rewrite_locals(text, rows, found):
    """A placed function-local static stays where it is, `__declspec(allocate(".bss$<address>"))`; the
    subsection is named (an empty bss_seg) before its function. Hoisted to file scope it would be one more
    LTCG unit, and a bss_seg pragma inside a function body changes the unit's code."""
    introduced, named = [], []
    for r in rows:
        name = r["source_name"]
        text, count = re.subn(LOCAL_DECLARATION % re.escape(name),
                              lambda m: m[1] + " __declspec(allocate(%s)) __declspec(align(1))" % section_name(r) + m[2], text, count=1)
        if count:
            found.add(r["symbol"])
            named.append("\n%s\n#pragma bss_seg()\n" % bss_section(r))
    return text, introduced, named


def unit_table(manifest, stem, keys):
    """{(qualified name, occurrence): (decorated name, address)} for the unit's definitions."""
    own = manifest.get("functions", {}).get(stem, {})
    grouped = collections.defaultdict(list)
    for decorated, address in own.items():
        grouped[source_key(decorated)].append((int(address, 16), decorated))
    count = collections.Counter(keys)
    overrides = manifest.get("overloads", {}).get(stem, {})
    table, unmatched = {}, []
    for key, rows in grouped.items():
        if key in overrides:
            order = [(int(own[d], 16), d) for d in overrides[key]]
        else:
            order = sorted(rows)
        if count[key] == len(order):
            for k, (address, decorated) in enumerate(order):
                table[(key, k)] = (decorated, address)
        elif count[key] and len(order) > 1:
            # one definition, several retail functions: a template's instantiations (placed by the
            # compiler), or overloads the tree does not all define
            unmatched.append(key)
        elif count[key]:
            table[(key, 0)] = order[0][1], order[0][0]
    return table, unmatched


TIE_PERIOD = 64             # LTCG's tie-breaking symbol numbers count modulo 64 (tools/layout/tie_probe.py)
PHASE = PAD + "0phase"      # the empty functions that round a pad up to TIE_PERIOD units


def pad_function(decorated, size):
    """A naked function of `size` nop bytes (the alignment fill VC7 uses between functions), after
    31 empty naked functions: a defined function is two LTCG units, so the 32 make 64 and the pad shifts
    no later symbol's number mod 64. The empty functions have no bytes; before the pad they share its
    address (not the next function's), and their names sort before the pad's, so a map gives the pad
    its size (sp_check.map_functions ends a symbol at the next one)."""
    name = re.sub(r"\W", "_", decorated).strip("_")[:96]
    lines = ["\n__asm _emit 0x90" * min(16, size - k) for k in range(0, size, 16)]
    phase = "".join('\nextern "C" __declspec(naked) void %s%02d_%s( void ) {\n}\n' % (PHASE, k, name) for k in range(TIE_PERIOD // 2 - 1))
    return phase + '\nextern "C" __declspec(naked) void %s%s( void ) {%s\n}\n' % (PAD, name, "".join(lines))


def ordered_source(source, stem, manifest, extra):
    """The unit's preprocessed text with its function definitions in retail address order."""
    # preprocessor lines (pragmas, #line) just before a definition stay where they are
    functions = [(a + re.match(r"(?:[ \t]*(?:#[^\n]*)?\n)*", source[a:b]).end(), e, n, b, st)
                 for a, e, n, b, st in split_functions(source)]
    keys = [definition_key(source, a, b, n) for a, e, n, b, st in functions]
    table, unmatched = unit_table(manifest, stem, keys)
    defaults = {"opt_p": "on" if "/Op" in extra else "off", "auto_inline": "on"}
    occurrence, sort_keys, prev, decorated = collections.Counter(), [], (-1, 1, -1), []
    for idx, key in enumerate(keys):
        hit = table.get((key, occurrence[key]))
        occurrence[key] += 1
        decorated.append(hit[0] if hit else None)
        sort_key = (hit[1], 0, idx) if hit else (prev[0], 1, idx)  # unknown: after its predecessor
        sort_keys.append(sort_key)
        prev = sort_key
    order = [i for _, i in sorted(zip(sort_keys, range(len(functions))))]
    ordered = [functions[i] for i in order]
    # every placed object keeps its definition (type, alignment, linkage) in its unit, in the
    # .bss$<retail address> subsection LINK orders by name; a function-local static stays in its
    # function (rewrite_locals). The storage unit fills the gaps.
    storage = [r for r in manifest.get("zero_storage", []) if r.get("role") != "crt" and r.get("unit", stem) == stem]
    found = set()

    def rewrite(text, scope):
        rows = [r for r in storage if r["scope"] == scope and r["source_name"] in text]
        if scope is not None:
            return rewrite_locals(text, rows, found)
        depth = brace_depths(text)
        edits = []
        for r in rows:
            for m, is_pointer in file_scope_matches(text, r["source_name"], r.get("kind") or "global", depth):
                # __declspec(align(1)): the object's natural alignment only (a large object in its own
                # section would otherwise be 8-aligned: retail's saveHeader2 is at 0x200b48f4)
                text_of = m[0].strip()
                # an explicit zero initializer (`int c_pmove = 0;`) puts a C++ object in the plain .bss
                # whatever the bss_seg: dropped, the object is zero-initialized all the same
                text_of = re.sub(r"\s*=\s*(?:0|NULL|0\.0f?|\{\s*0?\s*\})\s*;$", ";", text_of)
                keyword = (m["storage"] or "").strip()
                definition = (keyword + " __declspec(align(1)) " + text_of[len(keyword):].lstrip()) if keyword else "__declspec(align(1)) " + text_of
                edits.append((m.start(), m.end(), "\n%s\n%s\n#pragma bss_seg()\n" % (bss_section(r), definition)))
                found.add(r["symbol"])
        last = len(text) + 1
        for a, e, new in sorted(set(edits), reverse=True):
            if e > last:  # the same definition found twice (both patterns): replaced once
                continue
            text = text[:a] + new + text[e:]
            last = a
        return text, [], []
    no_prototype = set(manifest.get("no_prototype", []))
    pads = manifest.get("text_pads", {})
    tail = set(manifest.get("text_tail", []))
    # prototypes for the definitions now emitted after a reference to them, before the first one
    prototypes = collections.defaultdict(list)
    for k, i in enumerate(order):
        a, e, n, b, st = functions[i]
        if "::" in keys[i] or keys[i] in no_prototype or i <= min(order[:k] or [i]):
            continue
        pattern = re.compile(r"\b" + re.escape(n) + r"\b")
        users = [j for j, g in enumerate(ordered[:k]) if pattern.search(source[g[3]:g[1]])]
        if users:
            prototype = re.sub(r"^\s*#[^\n]*", "", source[a:b], flags=re.M).strip()
            prototype = re.sub(r"__declspec\s*\(\s*naked\s*\)", "", prototype)
            prototypes[users[0]].append(prototype + ";\n")
    pieces, pos, moved, padded = [], 0, 0, 0
    for slot, (oa, oe, on, ob, ost) in enumerate(functions):
        pieces.append(rewrite(source[pos:oa], None)[0])
        if slot == 0:
            pieces.append(manifest.get("prelude", {}).get(stem, ""))
        pieces += prototypes.get(slot, [])
        i = order[slot]
        a, e, n, b, st = functions[i]
        if i != slot:
            moved += 1
        est, eost = effective(st, defaults), effective(ost, defaults)
        if est != eost:
            pieces.append("\n" + transition(eost, est) + "\n")
        body, introduced, named = rewrite(source[b + 1:e - 1], n)
        to_tail = decorated[i] in tail
        pieces.append("".join(named) + ('\n#pragma code_seg("%s")\n' % TAIL_SECTION if to_tail else "") + source[a:b + 1] + body + "}" +
                      ("\n#pragma code_seg()\n" if to_tail else "") + "".join("\n#undef " + v + "\n" for v in introduced))
        if decorated[i] in pads:
            pieces.append(pad_function(decorated[i], pads[decorated[i]]))
            padded += 1
        if est != eost:
            pieces.append("\n" + transition(est, eost) + "\n")
        pos = oe
    pieces.append(rewrite(source[pos:], None)[0])
    if tail & set(d for d in decorated if d):
        # an empty function after the end-of-.text functions: a map symbol that ends the last of them
        pieces.append('\n#pragma code_seg(".text$y")\nextern "C" __declspec(naked) void glTailEnd_%s( void ) {\n}\n#pragma code_seg()\n' % stem)
    placed = {d for d in decorated if d}
    missing = [d for d in manifest.get("functions", {}).get(stem, {}) if d not in placed and source_key(d) not in unmatched]
    return "".join(pieces), found, moved, padded, missing


def compile_unit(file, obj, manifest, flags):
    stem = obj[:-4]
    extra = vc7.file_flags(PROJECT, file, [])
    text, found, moved, padded, missing = ordered_source(preprocess(file, flags), stem, manifest, extra)
    generated = WORK / (stem + ".cpp")
    generated.write_text(text)
    run([vc7.tool("cl")] + flags + extra + ["/Fo" + str(WORK / obj), "/Fd" + str(WORK / (stem + ".pdb")), str(generated)],
        WORK / (stem + ".compile.log"))
    return found, moved, padded, missing


def zero_storage(manifest, flags):
    """Every placed object in its own .bss$<ADDRESS> subsection; LINK orders them by name after the
    plain .bss. The units define their own objects in .bss$<address> subsections (ordered_source); this
    unit defines the gaps (storage the retail sources declared but nothing references) and the C
    runtime's communal variables, as bytes."""
    rows = manifest.get("zero_storage", [])
    if not rows:
        return None
    source = "// zero-initialized storage at its recovered retail addresses (tools/layout/game_sp_layout.py)\n"
    cursor, end = int(manifest["storage_start"], 16), int(manifest["storage_end"], 16)

    def define(address, name, size):
        return '\n#pragma bss_seg(".bss$%08X")\nextern "C" { __declspec(align(1)) unsigned char %s[0x%x]; }\n' % (address, name, size)
    if manifest.get("storage_lead"):
        # the plain .bss ends short of storage_start while the initialized data is smaller than retail's
        source += define(0, "glStorageLead", manifest["storage_lead"])
    for row in rows:
        address = int(row["address"], 16)
        if address < cursor:
            raise RuntimeError("Overlapping storage: " + row["symbol"])
        if address > cursor:
            source += define(cursor, "glPadding_%08X" % cursor, address - cursor)
        if row.get("role") == "crt":  # the units' objects are defined in their units
            source += define(address, row["symbol"], row["size"])
        cursor = address + row["size"]
    if cursor < end:
        source += define(cursor, "glPadding_%08X" % cursor, end - cursor)
        cursor = end
    if cursor != end:
        raise RuntimeError("Unexpected game storage end: " + hex(cursor))
    generated = WORK / "game_zero_storage.cpp"
    generated.write_text(source)
    output = WORK / "game_zero_storage.obj"
    run([vc7.tool("cl")] + flags + ["/Fo" + str(output), "/Fd" + str(WORK / "game_zero_storage.pdb"), str(generated)],
        WORK / "game_zero_storage.compile.log")
    return str(output)


def section_predeclaration(manifest, flags):
    """Every .bss$<ADDRESS> subsection the units name, named first by a /GL module linked ahead of every
    unit (dll_storage.py's section_predeclaration_source): VC7's LTCG numbers a section name like a
    symbol (one unit) where it is first seen, and breaks scheduling ties by those numbers mod 64. Named
    here, the subsections cost the units nothing; this module's units (3 for the module, one per
    section, unused phase sections) are a multiple of 64. An unreferenced extern emits nothing."""
    sections = sorted({section_name(r) for r in manifest.get("zero_storage", []) if r.get("role") != "crt"})
    if not sections:
        return []
    phase = (-(3 + len(sections))) % TIE_PERIOD
    source = "// the storage subsections, numbered ahead of every unit (tools/layout/game_sp_layout.py)\n"
    source += "".join('\n#pragma bss_seg(%s)\nextern char glStorageSection%05d[];\n' % (s, k) for k, s in enumerate(sections))
    source += "".join('\n#pragma bss_seg(".bss$~phase%02d")\nextern char glStoragePhase%02d[];\n' % (k, k) for k in range(phase))
    source += "\n#pragma bss_seg()\n"
    generated = WORK / "game_storage_sections.cpp"
    generated.write_text(source)
    output = WORK / "game_storage_sections.obj"
    run([vc7.tool("cl")] + flags + ["/Fo" + str(output), "/Fd" + str(WORK / "game_storage_sections.pdb"), str(generated)],
        WORK / "game_storage_sections.compile.log")
    return [str(output)]


def extract_crt(manifest):
    """LIBCMT members (and generated data objects) linked as objects in their retail order."""
    # "crt_library_members" stay library inputs (game_sp_crt.py)
    library = set(manifest.get("crt_library_members", []))
    order = [m for m in manifest.get("crt_input_order", []) if m not in library]
    if not order:
        return []
    destination = WORK / "crt"
    destination.mkdir(exist_ok=True)
    archive = Path(vc7.TOOLCHAIN) / "lib/LIBCMT.LIB"
    listing = run([vc7.tool("lib"), "/nologo", "/list", str(archive)], WORK / "crt.list.log")
    members = {}
    for line in listing.splitlines():
        members.setdefault(Path(line.strip().replace("\\", "/")).name.lower(), line.strip())
    shutil.copy2(archive.with_suffix(".PDB"), destination / "libcmt.pdb")

    def extract(name):
        output = destination / name
        run([vc7.tool("lib"), "/nologo", "/extract:" + members[name.lower()], "/out:" + str(output), str(archive)], destination / (name + ".log"))
        return str(output)

    def generate(name):
        # zero dwords of initialized data where the retail link left a gap: C without /GL, /Od for the
        # four-byte alignment of a plain data section
        path = WORK / (name + ".c")
        path.write_text(manifest["crt_data_objects"][name])
        output = WORK / (name + ".obj")
        run([vc7.tool("cl"), "/nologo", "/c", "/TC", "/MT", "/Zi", "/Zl", "/Od", "/Fo" + str(output), "/Fd" + str(WORK / (name + ".pdb")), str(path)],
            WORK / (name + ".compile.log"))
        return str(output)

    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        return list(pool.map(lambda n: generate(n) if n in manifest.get("crt_data_objects", {}) else extract(n), order))


def link(manifest, project, objects, crt):
    map_path = TARGET.with_suffix(".map")
    options = ["/nologo", "/LTCG", "/DEBUG", "/PDB:" + str(TARGET.with_suffix(".pdb")), "/MAP:" + str(map_path), "/OUT:" + str(TARGET),
               "/MACHINE:IX86", "/DLL", "/IMPLIB:" + str(TARGET.with_suffix(".lib")), "/SUBSYSTEM:WINDOWS"]
    options += project["lopts"] + manifest.get("link_options", [])
    meta = manifest.get("historical_metadata")
    if meta:
        options += ['/PDBALTPATH:"' + meta["pdb_path"] + '"']
    options += objects + crt + manifest.get("link_libs", project["libs"])
    rsp = WORK / "link.rsp"
    rsp.write_text("\n".join('"' + x + '"' if " " in x and not x.startswith("/DEF:") else x for x in options) + "\n")
    run([vc7.tool("link"), "@" + str(rsp)], WORK / "link.log")
    # extracted LIBCMT members appear under their bare object names: give them the library form the
    # comparison tools expect
    names = {Path(c).name for c in crt if Path(c).parent.name == "crt"}
    if names:
        pattern = re.compile(r"(?<=\s)(" + "|".join(re.escape(c) for c in sorted(names, key=len, reverse=True)) + r")(?=\s*$)")
        lines = map_path.read_text(errors="replace").splitlines(True)
        map_path.write_text("".join(pattern.sub(lambda m: "LIBCMT:" + m[1], line) for line in lines))
    return map_path


def verify_storage(manifest, map_path):
    """The placed objects' built addresses: (objects at their retail address, uniform offset or None).
    While the initialized data before the storage differs in size from retail, every placed object
    lands at the same offset from its retail address (retail order kept); a negative offset is
    closed by the manifest's "storage_lead" pad (main() recomputes it)."""
    from ui_sp_storage import pdb_data
    import pefile
    pe = pefile.PE(str(TARGET), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase + pe.sections[2].VirtualAddress
    pe.close()
    where = {}
    for seg, off, name, scope, mod in pdb_data(map_path.with_suffix(".pdb")):
        if seg == 3:
            # a function-local static under its function's name (two functions' `index`)
            where.setdefault(((scope + "::" if scope else "") + name, mod.replace(".obj", "").lower()), base + off)
    import dll_storage
    for line in map_path.read_text(errors="replace").splitlines():
        m = re.search(r"^ 0003:[0-9a-f]+\s+(\S+)\s+([0-9a-f]{8})\s+(?:\S+\s+)?(\S+)\.obj\s*$", line)
        if m:
            try:
                name = dll_storage.c_name(dict(name=m[1]))[0]
            except RuntimeError:
                continue
            where.setdefault((name, m[3].lower()), int(m[2], 16))

    def built(r):
        unit = "game_zero_storage" if r.get("role") == "crt" else (r.get("unit") or "").lower()
        name = r["symbol"] if r.get("role") == "crt" else (r["scope"] + "::" if r.get("scope") else "") + r["source_name"]
        return where.get((name, unit), 0)
    rows = manifest.get("zero_storage", [])
    offset = built(rows[0]) - int(rows[0]["address"], 16)  # the first object: where the plain .bss ends
    count = sum(built(r) - int(r["address"], 16) == offset for r in rows)
    differences = [(r["symbol"], r["address"], hex(built(r))) for r in rows if built(r) != int(r["address"], 16)]
    # the objects off the common offset (out of retail order, or not found in the built image) first
    stray = [(r["symbol"], r.get("unit"), r["address"], hex(built(r)), built(r) - int(r["address"], 16) if built(r) else None)
             for r in rows if built(r) - int(r["address"], 16) != offset]
    (OUT / "game_sp_layout_audit.json").write_text(json.dumps(dict(objects=len(rows), offset=offset, off_offset=stray,
                                                                   differences=differences[:50]), indent=2) + "\n")
    print("game SP storage: %d/%d recovered addresses match%s" % (
        len(rows) - len(differences), len(rows),
        "; %d at offset %+d from retail (the initialized data before them differs in size)" % (count, offset) if offset else ""))
    return len(rows) - len(differences), offset, count == len(rows)


def built_functions(map_path):
    """{map key and plain name: (va, end, obj)} of a built map (pad functions left out)."""
    import sp_check
    out = {}
    for va, end, key, obj in sp_check.map_functions(str(map_path)):
        if PAD in key:
            continue
        out.setdefault(plain(key), (va, end, obj))
        out.setdefault(key, (va, end, obj))
    return out


def flat_functions(manifest):
    return {d: int(a, 16) for unit in manifest.get("functions", {}).values() for d, a in unit.items()}


def verify_binary(manifest):
    """Retail functions compared unmasked at their retail addresses, then section by section."""
    import pefile
    functions = retail_functions()
    reference, tree = pefile.PE(str(REFERENCE)), pefile.PE(str(TARGET))
    base = reference.OPTIONAL_HEADER.ImageBase
    placed_at = flat_functions(manifest)
    last = max(placed_at.values())

    def equal(s, e):
        return reference.get_data(s - base, e - s) == tree.get_data(s - base, e - s)
    same = sum(equal(s, e) for s, e, n in functions)
    core = [f for f in functions if f[0] <= last]
    core_same = [f for f in core if equal(f[0], f[1])]
    first = next((f for f in core if not equal(f[0], f[1])), None)
    built = built_functions(TARGET.with_suffix(".map"))
    placed = [n for n, a in placed_at.items() if built.get(n, (0,))[0] == a]
    displaced = sorted((a, n) for n, a in placed_at.items() if built.get(n, (0,))[0] != a)
    pads = sum(1 for line in open(TARGET.with_suffix(".map"), errors="replace") if PAD in line and PHASE not in line and " f " in line)
    print("game functions at their retail address: %d/%d%s; %d pad functions" % (
        len(placed), len(placed_at), ", first displaced %s (%s, built %s)" % (displaced[0][1], hex(displaced[0][0]), hex(built.get(displaced[0][1], (0,))[0])) if displaced else "", pads))
    sections = []
    for a, b in zip(reference.sections, tree.sections):
        da, db = a.get_data(), b.get_data()
        sections.append(dict(name=a.Name.rstrip(b"\0").decode(), retail_vsize=a.Misc_VirtualSize, tree_vsize=b.Misc_VirtualSize,
                             retail_va=a.VirtualAddress, tree_va=b.VirtualAddress,
                             differing_bytes=sum(x != y for x, y in zip(da, db)) + abs(len(da) - len(db))))
    summary = dict(functions=len(functions), identical_at_retail_address=same, game_functions=len(core),
                   game_at_retail_address=len(placed), game_listed=len(placed_at), first_displaced=displaced[0][1] if displaced else None,
                   displaced=[(hex(a), n) for a, n in displaced], pad_functions=pads,
                   game_identical=len(core_same), first_differing=(first[2] if first else None),
                   sections=sections, native_sha256=hashlib.sha256(TARGET.read_bytes()).hexdigest(),
                   retail_sha256=hashlib.sha256(REFERENCE.read_bytes()).hexdigest())
    reference.close()
    tree.close()
    print("Functions byte-identical at their retail address: %d/%d (game %d/%d%s)" %
          (same, len(functions), len(core_same), len(core), ", first differing " + summary["first_differing"] if first else ""))
    for s in sections:
        print("  %-7s va %x/%x vsize %x/%x, %d bytes differ" % (s["name"], s["retail_va"], s["tree_va"], s["retail_vsize"], s["tree_vsize"], s["differing_bytes"]))
    return summary


# ---------------------------------------------------------------- manifest generators

def functions_from_map(map_path):
    """({unit: {decorated name: retail address}}, unbuilt names) from the retail function list and the
    unit of each function in a built map."""
    built = built_functions(map_path)
    library = {k for k, v in built.items() if ":" in v[2]}
    out, unbuilt = collections.defaultdict(dict), []
    for s, e, name in retail_functions():
        if name in library:
            break
        t = built.get(name)
        if not t:
            unbuilt.append(name)
            continue
        unit = t[2][:-4] if t[2].lower().endswith(".obj") else t[2]
        if name in out[unit]:
            raise RuntimeError("duplicate source name " + name)
        out[unit][name] = "0x%08x" % s
    return dict(out), unbuilt


def write_functions(map_path):
    """"functions" from the retail function list, by the unit of each function in a built map."""
    out, unbuilt = functions_from_map(map_path)
    manifest = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    manifest["functions"] = out
    manifest["unbuilt_functions"] = unbuilt
    MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n")
    print("wrote %d function addresses (%d units) to %s; not in the map: %s" % (
        sum(map(len, out.values())), len(out), MANIFEST, " ".join(unbuilt)))


def rename_keys(manifest, renames):
    """Decorated names renamed in "text_pads", "text_tail" and "overloads" as well."""
    for key in ("text_pads", "text_tail"):
        if key in manifest:
            manifest[key] = {renames.get(d, d): v for d, v in manifest[key].items()}
    for unit, groups in manifest.get("overloads", {}).items():
        for k, names in groups.items():
            groups[k] = [renames.get(d, d) for d in names]


def refresh_names(manifest):
    """The decorated names of "functions" brought up to the current source names (the retail function
    list with the build/sp/game_src_names*.json overrides, keyed by retail address): a signature the
    game sources changed renames the entry instead of losing its placement. Returns the renames."""
    current = {s: n for s, e, n in retail_functions()}
    renames = {}
    for unit, table in manifest.get("functions", {}).items():
        for decorated, address in list(table.items()):
            name = current.get(int(address, 16))
            if name and name != decorated and name not in table:
                renames[decorated] = name
                table[name] = table.pop(decorated)
    if renames:
        rename_keys(manifest, renames)
    return renames


TAIL_SECTION = ".text$x"   # sorts after every plain .text contribution: the end of .text
TAIL_REACH = 8             # tail candidates: each longer function and the functions just after it


def pad_steps(manifest, map_path):
    """Per retail function in address order: (decorated name, retail slot, built size), sizes in bytes.
    Retail slot i = start(i+1) - start(i) (a retail function the tree does not build belongs to its
    predecessor's slot); built size = the built bytes from function i to the next retail function, pads
    left out (tree-only functions included); a function in "text_tail" counts 0 (it is built at the end)."""
    import bisect
    import sp_check
    placed_at = flat_functions(manifest)
    tail = set(manifest.get("text_tail", {}))
    end = int(manifest["text_end"], 16)
    entries = sorted((va, endva, key) for va, endva, key, obj in sp_check.map_functions(str(map_path))
                     if ":" not in obj and not obj.startswith("<"))
    start_of = {}
    for va, endva, key in entries:
        start_of.setdefault(plain(key), va)
        start_of.setdefault(key, va)
    tail_at = {start_of[d] for d in tail if d in start_of}
    tail_size = {key: endva - va for va, endva, key in entries if va in tail_at}
    tail_size.update({plain(k): s for k, s in list(tail_size.items())})
    entries = [x for x in entries if x[0] < min(tail_at or [1 << 32])]  # the game's code before the tail
    pads_at = sorted(va for va, endva, key in entries if PAD in key and PHASE not in key)
    size_of = {va: endva - va for va, endva, key in entries if PHASE not in key}
    seq = sorted((a, d) for d, a in placed_at.items() if d in start_of)
    body = [(a, d) for a, d in seq if d not in tail]
    tree = {d: start_of[d] for a, d in body}
    bad = [(x[1], y[1]) for x, y in zip(body, body[1:]) if tree[y[1]] <= tree[x[1]]]
    if bad:
        print("built order differs from retail order (pads follow the built order):", bad[:10])
    code_end = max(endva for va, endva, key in entries)
    following = {x[1]: (tree[y[1]] if y else code_end) for x, y in zip(body, body[1:] + [None])}
    out = []
    for i, (a, d) in enumerate(seq):
        slot = (seq[i + 1][0] if i + 1 < len(seq) else end) - a
        if d in tail:
            out.append((d, slot, -tail_size.get(d, 0)))  # built at the end: its size as built there, negated
            continue
        t0, t1 = tree[d], following[d]
        padded = sum(size_of[p] for p in pads_at[bisect.bisect_left(pads_at, t0):bisect.bisect_left(pads_at, t1)])
        out.append((d, slot, t1 - t0 - padded))
    return out


def best_pads(steps, absent=()):
    """The dynamic programme over the shift (tree start - retail start, 16-byte units): x(i+1) = x(i) +
    built(i) + pad(i), pad >= 0; maximizes the number of i with x(i) = start(i), the end of the game's
    code (the C runtime's start) in place when reachable. A function in `absent` (built at the end of
    .text: its slot is only padding) never counts as placed. Returns ({name: pad bytes}, placed, end
    shift)."""
    units = [-(-(size - slot) // 16) for d, slot, size in steps]  # functions start 16-aligned
    NONE = -1
    lo = sum(s for s in units if s < 0) - 1
    hi = sum(s for s in units if s > 0) + 1
    width = hi - lo + 1
    dp = [NONE] * width
    dp[-lo] = 0
    choice = []
    for i, step in enumerate(units):
        counts = steps[i][0] not in absent
        here = [v + (counts and k == -lo) if v != NONE else NONE for k, v in enumerate(dp)]
        nxt, arg, best, best_k = [NONE] * width, [None] * width, NONE, None
        for k in range(width):
            s = k - step  # next shift k = s + step + pad, pad >= 0: the best s <= k - step
            if 0 <= s < width and here[s] > best:
                best, best_k = here[s], s
            nxt[k], arg[k] = best, best_k
        choice.append(arg)
        dp = nxt
    final = -lo if dp[-lo] != NONE else next(k for k in range(-lo, width) if dp[k] != NONE)
    pads, k = {}, final
    for i in range(len(units) - 1, -1, -1):
        s = choice[i][k]
        if k - s - units[i]:
            pads[steps[i][0]] = (k - s - units[i]) * 16
        k = s
    return pads, dp[final], (final + lo) * 16


def compute_pads(manifest, map_path, choose_tail=False):
    """The text pads (best_pads); with choose_tail also the functions to build at the end of .text: a
    function longer than its retail slot shifts the ones after it until a shorter one makes up the
    difference, while moved to the end its slot is padding. The end of .text has the page's slack
    after retail's last byte (text_tail_budget, default up to the next 4 KB); the candidates are the
    longer functions and the few after each (one of those moved to the end absorbs the excess before
    it), taken greedily by functions placed per byte, then single swaps improve the choice. Returns
    (pads, placed, end shift, tail)."""
    steps = pad_steps(manifest, map_path)
    tail = dict(manifest.get("text_tail", {}))
    # a function at the end that fits its slot again goes back (its size there is the negated entry)
    back = {d for d, slot, size in steps if d in tail and 0 < -size <= -(-slot // 16) * 16}
    tail = {d: s for d, s in tail.items() if d not in back}
    steps = [(d, slot, -size if d in back else (0 if size < 0 else size)) for d, slot, size in steps]
    if choose_tail:
        import pefile
        retail = pefile.PE(str(REFERENCE), fast_load=True)
        text = retail.sections[0]
        budget = manifest.get("text_tail_budget", ((text.VirtualAddress + text.Misc_VirtualSize + 0xfff) & ~0xfff)
                              - ((text.VirtualAddress + text.Misc_VirtualSize + 15) & ~15))
        retail.close()
        # chosen again from nothing each time (functions change size between builds: an entry kept
        # from an earlier choice can hold budget a better candidate needs). A function now at the end
        # is sized as built there (the negated entry)
        real = [(d, slot, -size if size < 0 else size) for d, slot, size in pad_steps(manifest, map_path)]
        steps = [(d, slot, size) for d, slot, size in real]
        cost = {d: -(-size // 16) * 16 for d, slot, size in steps}
        # a longer function's excess is also absorbed when a function after it goes to the end (its
        # slot becomes padding): the functions just after each longer one are candidates too
        near = set()
        for i, (d, slot, size) in enumerate(steps):
            if size > slot:
                near.update(x for x, s, z in steps[i:i + TAIL_REACH])
        candidates = [d for d, slot, size in steps if d in near and cost[d] <= budget]

        def placed_with(chosen):
            return best_pads([(x, slot, 0 if x in chosen else size) for x, slot, size in steps], absent=set(chosen))[1]
        tail, used = {}, 0
        base = placed_with(tail)
        while True:  # greedy by functions placed per byte
            best = None
            for d in candidates:
                if used + cost[d] > budget or d in tail:
                    continue
                trial = placed_with(set(tail) | {d})
                gain = (trial - base) / max(cost[d], 16)
                if trial > base and (best is None or gain > best[0]):
                    best = (gain, d, trial)
            if not best:
                break
            tail[best[1]] = cost[best[1]]
            used += cost[best[1]]
            base = best[2]
        improved = True
        while improved:  # then single swaps of a chosen function for one left in place
            improved = False
            for t in list(tail):
                for d in candidates:
                    if d in tail or used - cost[t] + cost[d] > budget:
                        continue
                    trial = placed_with((set(tail) - {t}) | {d})
                    if trial > base:
                        del tail[t]
                        tail[d] = cost[d]
                        used, base, improved = used - cost[t] + cost[d], trial, True
                        break
                if improved:
                    break
        for t in sorted(tail, key=lambda t: -tail[t]):  # a chosen function the others no longer need goes back
            trial = placed_with(set(tail) - {t})
            if trial >= base:
                del tail[t]
                used, base = used - cost[t], trial
    pads, placed, shift = best_pads([(d, slot, 0 if d in tail else size) for d, slot, size in steps], absent=set(tail))
    return pads, placed, shift, tail


def write_pads(map_path):
    manifest = json.loads(MANIFEST.read_text())
    pads, placed, shift, tail = compute_pads(manifest, map_path)
    manifest["text_pads"] = pads
    MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n")
    print("wrote %d pads (%d bytes) to %s: %d functions at their retail address, end shift %d" % (
        len(pads), sum(pads.values()), MANIFEST, placed, shift))
    return manifest


def write_metadata():
    """historical_metadata from the retail image's headers (stamps only; no code or data)."""
    import pefile
    data = REFERENCE.read_bytes()
    pe = pefile.PE(data=data)
    lfanew = pe.DOS_HEADER.e_lfanew
    rich = data.index(b"Rich", 0x80, lfanew)
    key = struct.unpack_from("<I", data, rich + 4)[0]
    words = [struct.unpack_from("<I", data, o)[0] ^ key for o in range(0x80, rich, 4)]
    if words[:4] != [0x536E6144, 0, 0, 0]:
        raise RuntimeError("unexpected Rich header")
    debug = pe.DIRECTORY_ENTRY_DEBUG[0].struct
    cv = debug.PointerToRawData
    if data[cv:cv + 4] != b"RSDS":
        raise RuntimeError("unexpected CodeView record")
    import uuid
    meta = dict(pe_offset=lfanew, rich_key=key, rich_values=words[4:], timestamp=pe.FILE_HEADER.TimeDateStamp,
                export_timestamp=pe.DIRECTORY_ENTRY_EXPORT.struct.TimeDateStamp,
                pdb_guid=str(uuid.UUID(bytes_le=data[cv + 4:cv + 20])), pdb_age=struct.unpack_from("<I", data, cv + 20)[0],
                pdb_path=data[cv + 24:data.index(b"\0", cv + 24)].decode("ascii"), sha256=hashlib.sha256(data).hexdigest())
    manifest = json.loads(MANIFEST.read_text()) if MANIFEST.exists() else {}
    manifest["historical_metadata"] = meta
    MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n")
    print(json.dumps(meta, indent=1))


def build(manifest, args):
    project = vc7.parse_proj(PROJECT)
    WORK.mkdir(parents=True, exist_ok=True)
    TARGET.parent.mkdir(parents=True, exist_ok=True)
    flags = vc7.CFLAGS + vc7.PROJECT_FLAGS.get(PROJECT, []) + ["/D" + d for d in project["defs"]] + ["/I" + i for i in project["incs"]]
    # probing only: "probe_sources" adds units (src-relative paths, looked up in VC7_LAYOUT_OVERLAY
    # first) to the project, e.g. a retail file split tried on private copies
    project = dict(project, files=project["files"] + [f for f in manifest.get("probe_sources", []) if f not in project["files"]])
    objs = object_names(project)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(lambda fo: compile_unit(fo[0], fo[1], manifest, flags), objs))
    found = set().union(*(r[0] for r in results))
    missing = [m for r in results for m in r[3] if "@@QAE" not in m]  # in-class members: placed by the compiler
    print("game SP: %d units compiled, %d definitions moved, %d pads%s" % (
        len(objs), sum(r[1] for r in results), sum(r[2] for r in results),
        "; listed but not defined in their unit: " + " ".join(missing) if missing else ""))
    manifest["_missing_functions"] = missing
    expected = {r["symbol"] for r in manifest.get("zero_storage", []) if r.get("role") != "crt"}
    if expected - found:
        # an object the sources no longer define: its slot becomes padding of the storage unit (the
        # others keep their addresses); rerun game_sp_storage.py --write to recover the table
        print("WARNING: placed objects no longer defined (left as padding; rerun game_sp_storage.py --write): " +
              " ".join(sorted(expected - found)))
        manifest["zero_storage"] = [r for r in manifest["zero_storage"] if r.get("role") == "crt" or r["symbol"] in found]
    order = manifest.get("link_order") or json.loads((HERE / "link_order.json").read_text())[PROJECT]
    rank = {name.lower(): i for i, name in enumerate(order)}
    objects = [str(WORK / o) for f, o in objs]
    original = {name: i for i, name in enumerate(objects)}
    objects = sorted(objects, key=lambda p: (rank.get(Path(p).name.lower(), len(rank)), original[p]))
    storage = zero_storage(manifest, flags)
    first = section_predeclaration(manifest, flags) if storage else []
    map_path = link(manifest, project, first + objects + ([storage] if storage else []), extract_crt(manifest))
    manifest["_storage_result"] = verify_storage(manifest, map_path) if storage else None
    return map_path


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--jobs", type=int, default=6)
    parser.add_argument("--no-stamp", action="store_true", help="skip the historical metadata step (native image only)")
    parser.add_argument("--no-verify", action="store_true",
                        help="build only: no comparison with the retail image and no metadata step "
                             "(tools/build.py stamps from the manifest and checks the recorded sha256)")
    parser.add_argument("--natural-storage", action="store_true",
                        help="comparison build: leave zero-initialized storage and the C runtime order to LINK")
    parser.add_argument("--no-pads", action="store_true", help="build without the text pads")
    parser.add_argument("--repad", action="store_true", help="recompute the text pads from this build and build again if they change")
    parser.add_argument("--no-tail", action="store_true", help="with --repad: build no function at the end of .text")
    parser.add_argument("--write-functions", action="store_true")
    parser.add_argument("--write-metadata", action="store_true")
    parser.add_argument("--write-pads", action="store_true")
    parser.add_argument("--map", default=str(TARGET.with_suffix(".map")))
    args = parser.parse_args()
    if args.write_functions:
        return write_functions(Path(args.map))
    if args.write_metadata:
        return write_metadata()
    if args.write_pads:
        return write_pads(Path(args.map))
    manifest = json.loads(MANIFEST.read_text())
    if args.natural_storage:
        for key in ("zero_storage", "crt_input_order"):
            manifest.pop(key, None)
        args.no_stamp = True
    if args.no_pads:
        manifest.pop("text_pads", None)
        manifest.pop("text_tail", None)
    if args.no_tail:
        manifest["text_tail"] = {}
    renames = refresh_names(manifest)
    if renames:
        print("functions renamed to their current source names: " + " ".join("%s -> %s" % kv for kv in renames.items()))
        if args.repad:
            stored = json.loads(MANIFEST.read_text())
            stored.update({k: manifest[k] for k in ("functions", "text_pads", "text_tail", "overloads") if k in manifest})
            MANIFEST.write_text(json.dumps(stored, indent=1) + "\n")
    for attempt in range(4):
        map_path = build(manifest, args)
        changes = {}
        if args.repad and manifest.get("_missing_functions"):
            # definitions that moved to another unit: "functions" again from this build's map, then
            # the pads from the next build
            changes["functions"], changes["unbuilt_functions"] = functions_from_map(map_path)
            print("functions regenerated from the map (moved between units: %s)" % " ".join(manifest["_missing_functions"]))
        elif args.repad and not args.no_pads:
            pads, placed, shift, tail = compute_pads(manifest, map_path, choose_tail=not args.no_tail)
            if pads != manifest.get("text_pads", {}) or tail != manifest.get("text_tail", {}):
                changes["text_pads"] = pads
                changes["text_tail"] = tail
                print("text pads changed (%d pads, %d bytes; %d functions at the end of .text; %d functions placeable)" % (
                    len(pads), sum(pads.values()), len(tail), placed))
        result = manifest.get("_storage_result")
        if result:
            # the lead pad that puts the storage at its retail addresses, or (initialized data too
            # long) at the smallest offset that keeps every object's alignment (32 bytes)
            lead = manifest.get("storage_lead", 0)
            base = result[1] - lead
            wanted = -base if base <= 0 else -base % 32
            if wanted != lead:
                changes["storage_lead"] = wanted
                print("storage lead pad: %d bytes" % wanted)
        if not changes or attempt == 3:
            break
        stored = json.loads(MANIFEST.read_text())
        stored.update(changes)
        MANIFEST.write_text(json.dumps(stored, indent=1) + "\n")
        manifest.update(changes)
        print("building again")
    if args.no_verify:
        print("game SP layout build (not compared):", TARGET)
        return
    summary = verify_binary(manifest)
    result = manifest.pop("_storage_result", None)
    if result:
        summary["storage_at_retail_address"], summary["storage_offset"], summary["storage_in_retail_order"] = result
        if not result[2]:
            print("WARNING: the placed storage is not at one offset from retail (see game_sp_layout_audit.json)")
    summary["native_whole_image_identical"] = TARGET.read_bytes() == REFERENCE.read_bytes()
    audit = OUT / "game_sp_layout_binary_audit.json"
    audit.write_text(json.dumps(summary, indent=2) + "\n")
    print("game SP layout build:", TARGET)
    if not args.no_stamp and manifest.get("historical_metadata"):
        from ui_metadata import normalize
        # refuses unless every section payload already equals retail (debug and export stamps aside)
        try:
            summary.update(normalize(TARGET, REFERENCE, manifest["historical_metadata"]))
        except RuntimeError as error:
            print("metadata step not applied:", str(error)[:200])
            return
        summary["tree_sha256"] = summary["final_sha256"]
        audit.write_text(json.dumps(summary, indent=2) + "\n")
        print("Whole DLL after historical metadata normalization:", summary["final_sha256"])


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

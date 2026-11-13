"""Recover the zero-initialized storage layout of the retail single-player cgame DLL (cgamex86.dll).

usage: python tools/layout/cgame_sp_storage.py [--dll build/<tag>/main/cgamex86.dll] [--write]

  VC7_TAG=<tag> python tools/layout/cgame_sp_layout.py --no-stamp   (or --natural-storage)
  VC7_TAG=<tag> python tools/layout/cgame_sp_storage.py [--write]

The cgame counterpart of ui_sp_storage.py (whose helpers it imports unchanged). Input: a
cgamex86.dll built by cgame_sp_layout.py whose functions sit in retail order (a function that is not
identical yet may still move the ones after it) and whose initialized data is at its retail
addresses. Relocation sites are paired: in a function the built map and the retail list both name,
with the same size, at the same offset from its start; in initialized data, at the same address. Each
pair whose built dword points into the built image's .bss pairs a built address with a retail one; a
built object (from the built PDB: file statics and function-local statics; the map: globals,
communals, and in a layout build the placed definitions) takes the retail address most of its
references agree on. Sizes come from /FA listings of each unit compiled without /GL, declarations
from the preprocessed source. The C runtime's communal variables are sized by their largest COMMON
definition in LIBCMT.LIB; one no reference reaches keeps its built offset from its neighbour.
Retail objects nothing references stay padding between the placed objects. The objects ahead of the
first one that moves stay in the plain .bss.

--write stores the result as tools/layout/cgame_sp_layout.json "zero_storage" (+ "storage_start",
"storage_end"); without it the table is only printed. File statics whose names collide between units
get a unit prefix ("<unit>__<name>"). The retail image is read for comparison only.
"""
import argparse
import collections
import json
import os
from pathlib import Path
import re
import sys

os.environ.setdefault("VC7_TAG", "vc7_sp_cgame_layout")
import build as vc7  # noqa: E402
import dll_storage  # noqa: E402
import sp_check  # noqa: E402
from ui_sp_storage import pdb_data, relocations, declaration, crt_common_sizes  # noqa: E402  (unchanged)

ROOT = Path(vc7.ROOT)
HERE = Path(__file__).resolve().parent
MANIFEST = HERE / "cgame_sp_layout.json"
import sp_version  # noqa: E402
REFERENCE = sp_version.dll("cgamex86.dll")   # the retail DLL of the SP patch (sp_version.py)
PROJECT = "cgame"
PREFIX = "cglocal_"


def run(command, log):
    r = __import__("subprocess").run(command, env=vc7.env(), cwd=ROOT / "src", capture_output=True, text=True, errors="replace")
    log.write_text(" ".join(command) + "\n" + r.stdout + r.stderr)
    if r.returncode:
        raise RuntimeError(str(log) + "\n" + (r.stdout + r.stderr)[-3000:])
    return r.stdout


def unit_sources(project):
    seen = set()
    return [(f, vc7.objname(f, seen)[:-4]) for f in project["files"]]


def unit_objects(project, flags, work):
    """Zero-initialized objects per unit from /FA listings: [dict(obj, name, scope, size, kind)]."""
    import concurrent.futures

    def one(fs):
        f, stem = fs
        extra = vc7.file_flags(PROJECT, f, [])
        run([vc7.tool("cl")] + [x for x in flags + extra if x != "/GL"] +
            ["/FA", "/Fa" + str(work / (stem + ".asm")), "/Fo" + str(work / (stem + ".obj")), "/Fd" + str(work / (stem + ".pdb")), f],
            work / (stem + ".listing.log"))
        rows = []
        for o in dll_storage.parse_listing((work / (stem + ".asm")).read_text(errors="replace")):
            name, scope = dll_storage.c_name(o)
            rows.append(dict(obj=stem, name=name, scope=scope, size=o["size"], kind=o["kind"]))
        return rows
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        return [r for rows in pool.map(one, unit_sources(project)) for r in rows]


def preprocessed(project, flags, work):
    out = {}
    for f, stem in unit_sources(project):
        extra = vc7.file_flags(PROJECT, f, [])
        text = run([vc7.tool("cl")] + [x for x in flags + extra if x != "/c"] + ["/E", str(ROOT / "src" / f.replace("\\", "/"))],
                   work / (stem + ".pp.log"))
        out[stem] = text[text.index("#line"):]
    return out


# ---------------------------------------------------------------- file-scope definitions

DECLARATION = (r"(?m)^[ \t]*(?P<storage>static\s+|extern\s+)?(?P<type>[\w \t]+?\s*(?:\*\s*)*)\b%s"
               r"\s*(?P<dims>(?:\[[^\]\n]*\]\s*)*)(?:\s*=\s*[^;\n]*)?\s*;")
POINTER = r"(?m)^[ \t]*(?P<storage>static\s+)?(?P<ret>\w+)\s*\(\s*\*\s*%s\s*\)\s*\((?P<params>[^;]*?)\)\s*(?:=[^;]*)?;"


def brace_depths(text):
    """depth(pos): the brace nesting at pos (string and character literals skipped)."""
    import bisect
    marks, depth, i, n = [0], 0, 0, len(text)
    positions = [0]
    while i < n:
        c = text[i]
        if c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            i = j + 1
            continue
        if c == "{" or c == "}":
            depth += 1 if c == "{" else -1
            positions.append(i + 1)
            marks.append(depth)
        i += 1
    return lambda pos: marks[bisect.bisect_right(positions, pos) - 1]


def file_scope_matches(text, name, kind, depth=None):
    """The object's file-scope definitions in a unit's preprocessed text: (match, is_pointer), at brace
    depth 0 (not a struct member or a function's local), a static with `static`, others without `extern`."""
    depth = depth or brace_depths(text)
    out = []
    for is_pointer, pattern in ((False, DECLARATION), (True, POINTER)):
        for m in re.finditer(pattern % re.escape(name), text):
            storage = (m["storage"] or "").strip()
            if depth(m.start()) != 0 or storage == "extern":
                continue
            if not is_pointer and m["type"].strip() in ("return", "typedef", "struct", "union", "enum", ""):
                continue
            if (kind == "static") != (storage == "static"):
                continue
            out.append((m, is_pointer))
    return sorted(out, key=lambda x: x[0].start())


def declare(m, is_pointer, symbol):
    if is_pointer:
        params = ",".join(re.sub(r"\s*\b\w+\s*$", "", p.strip()) if re.search(r"[\w*]\s+\w+\s*$", p.strip()) else p.strip()
                          for p in m["params"].split(","))
        return "%s (*%s)(%s);" % (m["ret"], symbol, re.sub(r"\s*\*\s*", " *", params).strip())
    return m["type"].strip() + " " + symbol + m["dims"].strip() + ";"


def site_pairs(reference, tree, dll):
    """{built relocation site: retail site}: same offset in same-size functions, same address in data."""
    rsites, tsites = relocations(reference), relocations(tree)
    names = {}
    for p in sorted((ROOT / "build/sp").glob("cgame_src_names*.json")):
        names.update({int(k, 16): v for k, v in json.loads(p.read_text()).items()})
    retail = {}
    for s, n, e, _ in json.loads((ROOT / "tools/layout/funcs_cgame_sp.json").read_text()):
        retail.setdefault(names.get(s) or re.sub(r"_m$", "", n), (s, e))
    import func_discover
    from dll_sp_cmp import masked, strip_pad
    rimg, timg = func_discover.Image(str(REFERENCE)), func_discover.Image(str(dll))
    base = tree.OPTIONAL_HEADER.ImageBase
    text = tree.sections[0]
    tlo, thi = base + text.VirtualAddress, base + text.VirtualAddress + text.Misc_VirtualSize
    pairs = {}
    for va, end, key, obj in sp_check.map_functions(str(Path(dll).with_suffix(".map"))):
        name = re.sub(r"^[_@]?(.+?)(@\d+)?$", r"\1", key.split("|")[0])
        if name not in retail:
            continue
        rs, re_ = retail[name]
        if (re_ - rs) != (end - va) and not (0 < end - va - (re_ - rs) < 16):
            continue
        # only functions identical apart from relocated operands and branch targets (dll_sp_cmp's
        # masked comparison): one that is not identical yet can reference other objects at the
        # same offsets
        n = re_ - rs
        if strip_pad(masked(rimg, rs, re_)) != strip_pad(masked(timg, va, va + n)):
            continue
        for k in range(0, n):
            t = va - base + k
            if t in tsites and (rs - base + k) in rsites:
                pairs[t] = rs - base + k
    for t in tsites:
        if not (tlo <= base + t < thi) and t in rsites:
            pairs[t] = t
    return pairs


def recover(dll):
    import pefile
    work = Path(vc7.OUT) / PROJECT / "storage"
    work.mkdir(parents=True, exist_ok=True)
    project = vc7.parse_proj(PROJECT)
    flags = vc7.CFLAGS + vc7.PROJECT_FLAGS.get(PROJECT, []) + ["/D" + d for d in project["defs"]] + ["/I" + i for i in project["incs"]]
    objects = unit_objects(project, flags, work)
    texts = preprocessed(project, flags, work)

    reference, tree = pefile.PE(str(REFERENCE)), pefile.PE(str(dll))
    pairs = site_pairs(reference, tree, dll)
    votes = collections.defaultdict(collections.Counter)
    for t, r in pairs.items():
        votes[tree.get_dword_at_rva(t)][reference.get_dword_at_rva(r)] += 1
    data = tree.sections[2]
    base = tree.OPTIONAL_HEADER.ImageBase + data.VirtualAddress
    retail_end = reference.OPTIONAL_HEADER.ImageBase + reference.sections[2].VirtualAddress + reference.sections[2].Misc_VirtualSize

    where = {}
    for seg, off, name, scope, mod in pdb_data(Path(dll).with_suffix(".pdb")):
        if seg == 3:
            where.setdefault((name, scope, mod.replace(".obj", "")), base + off)
    publics = {}
    for line in open(Path(dll).with_suffix(".map"), errors="replace"):
        m = re.match(r"^ 0003:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(\S+)\s*$", line)
        if m:
            publics.setdefault(m[2], (int(m[3], 16), m[4]))

    import bisect
    keys = sorted(votes)

    def retail_address(address, size):
        tally = collections.Counter()
        for tv in keys[bisect.bisect_left(keys, address):bisect.bisect_left(keys, address + max(size, 1))]:
            for rv, n in votes[tv].items():
                tally[rv - (tv - address)] += n
        return tally.most_common(1)[0][0] if tally else None

    # file statics whose names collide (between units, or with a global) get a unit prefix
    file_names = collections.Counter(o["name"] for o in objects if not o["scope"])
    rows = []
    for o in objects:
        key = (o["name"], o["scope"], o["obj"])
        if o["scope"]:
            symbol = PREFIX + o["scope"] + "_" + o["name"]
        elif o["kind"] not in ("global", "common") and file_names[o["name"]] > 1:
            symbol = o["obj"] + "__" + o["name"]
        else:
            symbol = o["name"]
        if o["kind"] in ("global", "common"):
            address = publics.get("_" + o["name"], (None,))[0]
        else:
            address = where.get(key)
        if address is None:  # a layout build defines the placed objects as globals of the storage unit
            address = publics.get("_" + symbol, (None,))[0]
        if address is None:
            raise RuntimeError("built object not found: %s" % (key,))
        if any(r["symbol"] == symbol for r in rows):
            if o["kind"] == "common":
                continue  # a tentative definition in several units: one object
            raise RuntimeError("duplicate storage symbol " + symbol)
        if o["scope"]:
            decl = declaration(texts[o["obj"]], o["name"], o["scope"], symbol)
        else:
            matches = file_scope_matches(texts[o["obj"]], o["name"], "static" if o["kind"] == "static" else "global")
            if not matches:
                raise RuntimeError("no file-scope definition of %s in %s" % (o["name"], o["obj"]))
            decl = declare(matches[0][0], matches[0][1], symbol)
        rows.append(dict(symbol=symbol, source_name=o["name"], scope=o["scope"], unit=o["obj"], kind=o["kind"],
                         declaration=decl,
                         size=o["size"], tree=address, retail=retail_address(address, o["size"]), obj=o["obj"]))

    sizes = crt_common_sizes()
    crt = []
    for sym, (address, obj) in publics.items():
        if obj in ("<common>", "cgame_zero_storage.obj") and sym in sizes and not any(r["symbol"] == sym[1:] for r in rows):
            crt.append(dict(symbol=sym[1:], source_name=sym[1:], scope=None, declaration="unsigned char %s[%d];" % (sym[1:], sizes[sym]),
                            size=sizes[sym], tree=address, retail=retail_address(address, sizes[sym]), role="crt"))
    crt.sort(key=lambda r: r["tree"])
    for i, r in enumerate(crt):
        if r["retail"] is None:
            near = [x for x in crt[i + 1:] + crt[:i][::-1] if x["retail"] is not None]
            if near:
                r["retail"] = r["tree"] + near[0]["retail"] - near[0]["tree"]
    rows += crt

    missing = [r["symbol"] for r in rows if r["retail"] is None]
    rows = [r for r in rows if r["retail"] is not None]
    rows.sort(key=lambda r: r["retail"])
    manifest = json.loads(MANIFEST.read_text())
    if manifest.get("storage_start"):
        first = next(i for i, r in enumerate(rows) if r["retail"] >= int(manifest["storage_start"], 16))
    else:
        first = next(i for i, r in enumerate(rows) if r["retail"] != r["tree"])
    keep, placed = rows[:first], rows[first:]
    # a listing gives the last object of a unit's _BSS the segment's tail padding as well
    # (cg_triggerEntities DD 0808H for [2048]): an overlap of at most that much is trimmed
    for a, b in zip(placed, placed[1:]):
        if 0 < a["retail"] + a["size"] - b["retail"] <= 0x20:
            a["size"] = b["retail"] - a["retail"]
    overlaps = [(a["symbol"], b["symbol"]) for a, b in zip(placed, placed[1:]) if a["retail"] + a["size"] > b["retail"]]
    tree.close()
    reference.close()
    return keep, placed, retail_end, missing, overlaps


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--dll", default=str(Path(vc7.OUT) / "main" / "cgamex86.dll"))
    ap.add_argument("--write", action="store_true")
    a = ap.parse_args()
    keep, placed, retail_end, missing, overlaps = recover(a.dll)
    for r in keep:
        print("in place  %08x %7x %s" % (r["retail"], r["size"], r["symbol"]))
    prev = None
    for r in placed:
        gap = "" if prev is None or prev == r["retail"] else "  (gap %x)" % (r["retail"] - prev)
        print("placed    %08x %7x %-48s %s%s" % (r["retail"], r["size"], r["symbol"], r["declaration"], gap))
        prev = r["retail"] + r["size"]
    print("%d objects placed from %08x to %08x (retail .data end %08x), %d left in place" %
          (len(placed), placed[0]["retail"], prev, retail_end, len(keep)))
    if missing:
        print("no retail reference reaches (unplaced): %s" % " ".join(missing))
    if overlaps:
        print("OVERLAPS: %s" % overlaps)
    if a.write:
        if missing or overlaps:
            sys.exit("not written: unplaced objects or overlaps")
        manifest = json.loads(MANIFEST.read_text())
        manifest["storage_start"] = "0x%08x" % placed[0]["retail"]
        manifest["storage_end"] = "0x%08x" % retail_end
        manifest["zero_storage"] = [dict(symbol=r["symbol"], source_name=r["source_name"], scope=r["scope"], unit=r.get("unit"), kind=r.get("kind"),
                                         declaration=r["declaration"], address="0x%08x" % r["retail"], size=r["size"],
                                         **({"role": "crt"} if r.get("role") else {}))
                                    for r in placed]
        MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n")
        print("wrote", MANIFEST)


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

"""Recover the zero-initialized storage layout of the retail single-player UI DLL (uix86.dll).

usage: python tools/layout/ui_sp_storage.py [--dll build/<tag>/main/uix86.dll] [--write]

  VC7_TAG=<tag> python tools/layout/ui_sp_layout.py --natural-storage   (or a full layout build)
  VC7_TAG=<tag> python tools/layout/ui_sp_storage.py [--write]

Input: a uix86.dll built by ui_sp_layout.py, whose code and initialized data already sit at their
retail addresses (every relocation site at the same place in both images). Each relocated dword of
the two images that points into the built image's .bss pairs a built address with a retail one; a
built object (from the built PDB: file statics and function-local statics; the map: globals,
communals, and in a layout build the placed definitions) takes the retail address most of its
references agree on. Sizes, kinds and declarations come from the units themselves: a /FA listing of
each unit compiled without /GL names every zero-initialized object with its size, and the
preprocessed source gives its declaration. The C runtime's communal variables are sized by their
largest COMMON definition in LIBCMT.LIB; one no reference reaches (__sbh_initialized) keeps its
built offset from the next one. Retail objects nothing references (unused storage the retail
sources declared: four vmCvar_t, a few buffers) stay padding between the placed objects. The objects
ahead of the first one that moves (BoxOnPlaneSide's statics) stay in the LTCG unit's plain .bss.

--write stores the result as tools/layout/ui_sp_layout.json "zero_storage" (+ "storage_start",
"storage_end", "storage_types"); without it the table is only printed. The retail image is read
for comparison only.
"""
import argparse
import collections
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

os.environ.setdefault("VC7_TAG", "vc7_sp_ui_layout")
import build as vc7  # noqa: E402
import dll_storage  # noqa: E402
from crt_locate import archive_members  # noqa: E402
from pdb_contribs import read_msf  # noqa: E402
from ui_layout import split_functions  # noqa: E402

ROOT = Path(vc7.ROOT)
HERE = Path(__file__).resolve().parent
MANIFEST = HERE / "ui_sp_layout.json"
PROJECT = "ui"
PREFIX = "uilocal_"
# types the placed declarations need that ui_shared.c defines for itself
STORAGE_TYPES = ("typedef struct stringDef_s { struct stringDef_s *next; const char *str; } stringDef_t;\n"
                 "typedef struct { int nextScrollTime, nextAdjustTime, adjustValue, scrollKey; float xStart, yStart; "
                 "itemDef_t *item; qboolean scrollDir; } scrollInfo_t;\n")


def run(command, log):
    r = subprocess.run(command, env=vc7.env(), cwd=ROOT / "src", capture_output=True, text=True, errors="replace")
    log.write_text(" ".join(command) + "\n" + r.stdout + r.stderr)
    if r.returncode:
        raise RuntimeError(str(log) + "\n" + (r.stdout + r.stderr)[-3000:])
    return r.stdout


# ---------------------------------------------------------------- built image

def pdb_data(path):
    """(segment, offset, name, scope, module) of every data symbol in the module streams."""
    streams = read_msf(str(path))
    dbi = streams[3]
    modsz = struct.unpack_from("<i", dbi, 24)[0]
    pos, mods = 64, []
    while pos < 64 + modsz:
        stream, symsz = struct.unpack_from("<HI", dbi, pos + 34)
        e = dbi.index(b"\0", pos + 64)
        e2 = dbi.index(b"\0", e + 1)
        mods.append((dbi[pos + 64:e].decode("latin-1"), stream, symsz))
        pos = (e2 + 1 + 3) & ~3
    out = []
    for mod, stream, symsz in mods:
        if stream == 0xFFFF:
            continue
        s, p, scope = streams[stream], 4, []
        while p < symsz:
            ln, typ = struct.unpack_from("<HH", s, p)
            body = p + 4
            short = typ < 0x1100

            def name_at(o):
                if short:
                    return s[o + 1:o + 1 + s[o]].decode("latin-1")
                return s[o:s.index(b"\0", o)].decode("latin-1")
            if typ in (0x1007, 0x1008, 0x110c, 0x110d):        # S_LDATA32 / S_GDATA32 (_ST)
                _, off, seg = struct.unpack_from("<IIH", s, body)
                out.append((seg, off, name_at(body + 10), scope[-1] if scope else None, os.path.basename(mod)))
            elif typ in (0x100a, 0x100b, 0x110f, 0x1110):      # S_LPROC32 / S_GPROC32 (_ST)
                scope.append(name_at(body + 35))
            elif typ in (0x1103, 0x0207, 0x1004):              # blocks keep the procedure scope
                scope.append(scope[-1] if scope else None)
            elif typ == 0x0006 and scope:                      # S_END
                scope.pop()
            p += ln + 2
    return out


def relocations(pe):
    return {e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3}


# ---------------------------------------------------------------- source side

def unit_objects(project, flags, work):
    """Zero-initialized objects per unit from /FA listings: [dict(obj, name, scope, size, kind)]."""
    rows = []
    for f in project["files"]:
        stem = Path(f.replace("\\", "/")).stem
        extra = vc7.file_flags(PROJECT, f, [])
        run([vc7.tool("cl")] + [x for x in flags + extra if x != "/GL"] +
            ["/FA", "/Fa" + str(work / (stem + ".asm")), "/Fo" + str(work / (stem + ".obj")), "/Fd" + str(work / (stem + ".pdb")), f],
            work / (stem + ".listing.log"))
        for o in dll_storage.parse_listing((work / (stem + ".asm")).read_text(errors="replace")):
            name, scope = dll_storage.c_name(o)
            rows.append(dict(obj=stem, name=name, scope=scope, size=o["size"], kind=o["kind"]))
    return rows


def preprocessed(project, flags, work):
    out = {}
    for f in project["files"]:
        stem = Path(f.replace("\\", "/")).stem
        extra = vc7.file_flags(PROJECT, f, [])
        text = run([vc7.tool("cl")] + [x for x in flags + extra if x != "/c"] + ["/E", str(ROOT / "src" / f.replace("\\", "/"))],
                   work / (stem + ".pp.log"))
        out[stem] = text[text.index("#line"):]
    return out


def declaration(text, name, scope, symbol):
    """The object's declaration with its name replaced by symbol (cf. ui_layout.rewrite_storage)."""
    region = text
    if scope:
        bodies = [text[b + 1:e - 1] for a, e, n, b, st in split_functions(text) if n == scope]
        if len(bodies) != 1:
            raise RuntimeError("no single definition of %s for %s" % (scope, name))
        region = bodies[0]
    pointer = re.search(r"(?m)^[ \t]*static\s+(\w+)\s*\(\s*\*\s*" + re.escape(name) + r"\s*\)\s*\(([^;]*?)\)\s*(?:=[^;]*)?;", region)
    if pointer:
        params = ",".join(re.sub(r"\s*\b\w+\s*$", "", p.strip()) if re.search(r"[\w*]\s+\w+\s*$", p.strip()) else p.strip()
                          for p in pointer[2].split(","))
        params = re.sub(r"\s*\*\s*", " *", params).strip()
        return "%s (*%s)(%s);" % (pointer[1], symbol, params)
    pattern = re.compile(r"(?m)^[ \t]*(?P<storage>static\s+|extern\s+)?(?P<type>[\w \t]+?\s*\*?\s*)\b" + re.escape(name) +
                         r"\s*(?P<dims>(?:\[[^\]\n]*\]\s*)*)(?:\s*=\s*[^;\n]*)?\s*;")
    for m in pattern.finditer(region):
        if (m["storage"] or "").strip() == "extern" or m["type"].strip() in ("return", "typedef"):
            continue
        if scope and (m["storage"] or "").strip() != "static":
            continue
        return m["type"].strip() + " " + symbol + m["dims"].strip() + ";"
    raise RuntimeError("no declaration of %s (%s)" % (name, scope))


def crt_common_sizes():
    sizes = {}
    for _, body in archive_members(str(Path(vc7.TOOLCHAIN) / "lib" / "LIBCMT.LIB")):
        if len(body) < 20 or struct.unpack_from("<H", body, 0)[0] != 0x14C:
            continue
        symptr, nsym = struct.unpack_from("<II", body, 8)
        strtab = symptr + nsym * 18
        k = 0
        while k < nsym:
            o = symptr + 18 * k
            raw, value, section, _, storage, aux = struct.unpack_from("<8sIhHBB", body, o)
            if storage == 2 and section == 0 and value:
                if raw[:4] == b"\0\0\0\0":
                    off = struct.unpack_from("<I", raw, 4)[0]
                    name = body[strtab + off:body.index(b"\0", strtab + off)].decode("latin-1")
                else:
                    name = raw.rstrip(b"\0").decode("latin-1")
                sizes[name] = max(sizes.get(name, 0), value)
            k += 1 + aux
    return sizes


# ---------------------------------------------------------------- recovery

def recover(dll):
    import pefile
    work = Path(vc7.OUT) / PROJECT / "storage"
    work.mkdir(parents=True, exist_ok=True)
    project = vc7.parse_proj(PROJECT)
    flags = vc7.CFLAGS + vc7.PROJECT_FLAGS.get(PROJECT, []) + ["/D" + d for d in project["defs"]] + ["/I" + i for i in project["incs"]]
    objects = unit_objects(project, flags, work)
    texts = preprocessed(project, flags, work)

    import sp_version
    reference, tree = pefile.PE(str(sp_version.dll("uix86.dll"))), pefile.PE(str(dll))
    sites = relocations(reference)
    if sites != relocations(tree):
        raise RuntimeError("relocation sites differ: place code and initialized data first")
    votes = collections.defaultdict(collections.Counter)
    for rva in sites:
        votes[tree.get_dword_at_rva(rva)][reference.get_dword_at_rva(rva)] += 1
    data = tree.sections[2]
    base = tree.OPTIONAL_HEADER.ImageBase + data.VirtualAddress
    end = base + data.Misc_VirtualSize
    retail_end = reference.OPTIONAL_HEADER.ImageBase + reference.sections[2].VirtualAddress + reference.sections[2].Misc_VirtualSize

    # built addresses: statics from the PDB, publics and communals from the map
    where = {}
    for seg, off, name, scope, mod in pdb_data(Path(dll).with_suffix(".pdb")):
        if seg == 3:
            where.setdefault((name, scope, mod.replace(".obj", "")), base + off)
    publics = {}
    for line in open(Path(dll).with_suffix(".map"), errors="replace"):
        m = re.match(r"^ 0003:([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(\S+)\s*$", line)
        if m:
            publics.setdefault(m[2], (int(m[3], 16), m[4]))
    starts = sorted(set(where.values()) | {a for a, o in publics.values()})

    def retail_address(address, size):
        tally = collections.Counter()
        for tv, c in votes.items():
            if address <= tv < address + max(size, 1):
                for rv, n in c.items():
                    tally[rv - (tv - address)] += n
        return tally.most_common(1)[0][0] if tally else None

    rows = []
    for o in objects:
        key = (o["name"], o["scope"], o["obj"])
        symbol = PREFIX + o["scope"] + "_" + o["name"] if o["scope"] else o["name"]
        if o["kind"] in ("global", "common"):
            address = publics.get("_" + o["name"], (None,))[0]
        else:
            address = where.get(key)
        if address is None:  # a layout build defines the placed objects as globals of the storage unit
            address = publics.get("_" + symbol, (None,))[0]
        if address is None:
            raise RuntimeError("built object not found: %s" % (key,))
        rows.append(dict(symbol=symbol, source_name=o["name"], scope=o["scope"],
                         declaration=declaration(texts[o["obj"]], o["name"], o["scope"], symbol),
                         size=o["size"], tree=address, retail=retail_address(address, o["size"]), obj=o["obj"]))

    # The C runtime's communals: an unreferenced one keeps its offset from the next referenced one
    # in the built layout (LINK allocates them in the same order; only their alignment gaps vary).
    sizes = crt_common_sizes()
    crt = []
    for sym, (address, obj) in publics.items():
        if obj in ("<common>", "ui_zero_storage.obj") and sym in sizes and not any(r["symbol"] == sym[1:] for r in rows):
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
    if missing:
        raise RuntimeError("no retail reference reaches: %s" % missing)
    # Objects the LTCG unit keeps in its own plain .bss (ahead of every placed subsection) stay
    # there: the placed block starts at the first object that moves.
    rows.sort(key=lambda r: r["retail"])
    manifest = json.loads(MANIFEST.read_text())
    if manifest.get("storage_start"):   # a build that already places the block
        first = next(i for i, r in enumerate(rows) if r["retail"] >= int(manifest["storage_start"], 16))
    else:
        first = next(i for i, r in enumerate(rows) if r["retail"] != r["tree"])
    keep = [r for r in rows[:first]]
    placed = rows[first:]
    for a, b in zip(placed, placed[1:]):
        if a["retail"] + a["size"] > b["retail"]:
            raise RuntimeError("overlap: %s %s" % (a["symbol"], b["symbol"]))
    tree.close()
    reference.close()
    return keep, placed, retail_end


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--dll", default=str(Path(vc7.OUT) / "main" / "uix86.dll"))
    ap.add_argument("--write", action="store_true")
    a = ap.parse_args()
    keep, placed, retail_end = recover(a.dll)
    for r in keep:
        print("in place  %08x %7x %s" % (r["retail"], r["size"], r["symbol"]))
    prev = None
    for r in placed:
        gap = "" if prev is None or prev == r["retail"] else "  (gap %x)" % (r["retail"] - prev)
        print("placed    %08x %7x %-48s %s%s" % (r["retail"], r["size"], r["symbol"], r["declaration"], gap))
        prev = r["retail"] + r["size"]
    print("%d objects placed from %08x to %08x (retail .data end %08x), %d left in place" %
          (len(placed), placed[0]["retail"], prev, retail_end, len(keep)))
    if a.write:
        manifest = json.loads(MANIFEST.read_text())
        manifest["storage_start"] = "0x%08x" % placed[0]["retail"]
        manifest["storage_end"] = "0x%08x" % retail_end
        manifest["storage_types"] = STORAGE_TYPES
        manifest["zero_storage"] = [dict(symbol=r["symbol"], source_name=r["source_name"], scope=r["scope"], declaration=r["declaration"],
                                         address="0x%08x" % r["retail"], size=r["size"], **({"role": "crt"} if r.get("role") else {}))
                                    for r in placed]
        MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n")
        print("wrote", MANIFEST)


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

"""Import tables and import thunks in retail order, as generated link inputs (exe layout builds).

usage: python tools/layout/exe_imports.py --derive [--out tools/layout/exe_imports.json]
       python tools/layout/exe_imports.py --check TAG        compare build/TAG/CodMP.exe with retail

LINK builds the import directory, lookup/address tables, hint/name table and the `jmp [IAT]`
thunks from the import libraries in the order its library passes resolve symbols. Retail's link
searched LIBCMT and the import libraries as libraries, in several passes, so the thunks came in
three waves between the CRT members (thunks for the program, LIBCMT members, thunks they needed,
the OLDNAMES-reached members, three more thunks, then the members LTCG's code generation asked
for), and the tables' entry order is the resolution order of that whole link. The layout build
links the CRT members as explicit objects (manifest "crt_order"), so every thunk came after them,
and the entry order is that of a different symbol history.

--derive records, from the retail image's import directory and .text (names, hints and order
only; no bytes are taken), the import descriptor order, each DLL's lookup/address table order,
the hint/name and DLL name order (.idata$6), and the thunk waves with the CRT member each wave
follows. exe_layout.py (manifest "imports": this file) then writes:
  imports_idata.obj         .idata$2 descriptors, .idata$3 terminator, .idata$4 lookup tables,
                            .idata$5 address tables (defining __imp_<symbol>), .idata$6 hint/name
                            entries and DLL names, each in retail order;
  imports_thunks_<n>.obj    one .text (2-byte aligned, like LINK's thunks) per wave: `jmp [IAT]`
                            for every thunk of that wave, defining <symbol>;
and puts each thunk object on the command line after its anchor CRT member. LINK lays these out as
it lays out any object's sections (verified on a test link: .idata$5 still starts .rdata and the
directory entries point at the generated tables). The C symbols and hints of a (DLL, name) come
from the import libraries LINK would have used (dumpbin /headers), except mss32.dll's hints: the
tree's mss32.lib is made from src/miles/mss32.def, while retail's came from RAD's library, so its
hints are the ones the retail table records.

Imports the tree needs that retail lacks (manifest "extra_imports", e.g. the crash reporter's
GetThreadContext) are appended to their DLL's tables; their thunks go at the end of the last
wave, or with "extra_thunks_after": MEMBER into their own object after that CRT member (the end
of .text, after the last "crt_late" member, where they displace no retail code). After linking, exe_layout.py checks that nothing was resolved from an import library.
"""
import retail
import argparse
import collections
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import coff_writer as cw  # noqa: E402

RETAIL = HERE.parent.parent / (retail.DIR + "/CoDMP.exe")
IDATA_FLAGS = cw.SCN_IDATA | cw.SCN_READ | cw.SCN_WRITE
TEXT_FLAGS = cw.SCN_CODE | cw.SCN_EXECUTE | cw.SCN_READ


# ---------------------------------------------------------------- import libraries

def lib_table(paths, dumpbin, env=None):
    """{(DLL upper, import name): dict(dll, symbol, hint, type)} from short-format import members"""
    table = {}
    for path in paths:
        out = subprocess.run([dumpbin, "/nologo", "/headers", str(path)], capture_output=True, text=True,
                             errors="replace", env=env).stdout
        for block in out.split("\n\n"):
            fields = dict(re.findall(r"^\s+(DLL name|Symbol name|Type|Name type|Hint|Name|Ordinal)\s*:\s*(.*?)\s*$",
                                     block, re.M))
            if "Symbol name" not in fields or "DLL name" not in fields or fields.get("Type") != "code":
                continue
            if fields.get("Name type") == "ordinal":
                key, hint = "#%d" % int(fields["Ordinal"]), None
            elif "Name" in fields:
                key, hint = fields["Name"], int(fields["Hint"])
            else:
                continue
            entry = dict(dll=fields["DLL name"], symbol=fields["Symbol name"], hint=hint, type=fields["Name type"])
            table.setdefault((fields["DLL name"].upper(), key), entry)
            if fields["Name type"] == "no prefix" and "@" in key:
                # LIB 7 makes "no prefix" entries from a .def's stdcall names (tools/layout/ddraw.def:
                # DirectDrawCreateEx@16), so that library would import the decorated name; the generated
                # table uses the undecorated name the real DLL exports, as retail does.
                table.setdefault((fields["DLL name"].upper(), key.split("@")[0]), entry)
    return table


# ---------------------------------------------------------------- retail description

def derive(path=RETAIL):
    import pefile
    pe = pefile.PE(str(path))
    base = pe.OPTIONAL_HEADER.ImageBase
    descriptors, blocks, entries, iat = [], [], [], {}
    for e in pe.DIRECTORY_ENTRY_IMPORT:
        dll = e.dll.decode()
        descriptors.append(dll)
        names = []
        for k, i in enumerate(e.imports):
            if i.import_by_ordinal:   # (pefile's i.name for these is its own ordinal lookup, not in the image)
                names.append(["#%d" % i.ordinal, None])
                iat[i.address] = (dll, "#%d" % i.ordinal)
                continue
            name = i.name.decode()
            names.append([name, i.hint])
            hn = pe.get_dword_at_rva(e.struct.OriginalFirstThunk + 4 * k)
            entries.append((hn, "name", dll, name))
            iat[i.address] = (dll, name)
        blocks.append((e.struct.FirstThunk, e.struct.OriginalFirstThunk, dll, names))
        entries.append((e.struct.Name, "dll", dll, None))
    ilt_order = [b[2] for b in sorted(blocks, key=lambda b: b[1])]
    iat_order = [b[2] for b in sorted(blocks, key=lambda b: b[0])]
    if ilt_order != iat_order:
        raise ValueError("lookup and address tables list the DLLs in different orders")
    # thunks: 6-byte `jmp dword ptr [IAT]` runs after the program's code
    text = pe.sections[0]
    data, tva = text.get_data(), base + text.VirtualAddress
    thunks = []
    for k in range(0, len(data) - 6, 2):
        if data[k] == 0xFF and data[k + 1] == 0x25:
            target = struct.unpack_from("<I", data, k + 2)[0]
            if target in iat:
                thunks.append((tva + k, iat[target]))
    runs = []
    for va, item in thunks:
        if runs and va == runs[-1][-1][0] + 6:
            runs[-1].append((va, item))
        else:
            runs.append([(va, item)])
    return dict(
        source="retail CoDMP.exe import directory and .text (names, hints, order; no bytes)",
        descriptors=descriptors,
        tables=[[dll, next(b[3] for b in blocks if b[2] == dll)] for dll in iat_order],
        hint_names=[[kind, dll, name] for rva, kind, dll, name in sorted(entries)],
        thunk_runs=[dict(start=hex(run[0][0]), thunks=[list(item) for va, item in run]) for run in runs])


# ---------------------------------------------------------------- object generation

class Imports:
    def __init__(self, manifest, table, extra=()):
        self.m = manifest
        self.table = table
        self.extra = [tuple(x) for x in extra]
        known = {(dll.upper(), n) for dll, names in manifest["tables"] for n, h in names}
        self.extra = [(dll, n) for dll, n in self.extra if (dll.upper(), n) not in known]

    def info(self, dll, name):
        i = self.table.get((dll.upper(), name))
        if i is None:
            raise KeyError("no import library defines %s!%s" % (dll, name))
        return i

    def hint(self, dll, name, retail_hint):
        """the import library's hint; retail's where the tree's library is not the original one"""
        i = self.info(dll, name)
        return retail_hint if dll.upper() in self.m.get("retail_hint_dlls", []) else i["hint"]

    def idata(self, path):
        o = cw.Object()
        d2 = o.section(".idata$2", IDATA_FLAGS, 4)
        d3 = o.section(".idata$3", IDATA_FLAGS, 4)
        d4 = o.section(".idata$4", IDATA_FLAGS, 4)
        d5 = o.section(".idata$5", IDATA_FLAGS, 4)
        d6 = o.section(".idata$6", IDATA_FLAGS, 2)
        extra = collections.defaultdict(list)
        for dll, name in self.extra:
            extra[dll.upper()].append(name)
        tables = [(dll, [(n, h) for n, h in names] + [(n, None) for n in extra.pop(dll.upper(), [])])
                  for dll, names in self.m["tables"]]
        if extra:
            raise ValueError("extra imports from DLLs retail does not import: %s" % sorted(extra))
        hints = {}
        for dll, names in tables:
            o.define("$ilt_" + dll, d4, len(d4.data), external=False)
            o.define("$iat_" + dll, d5, len(d5.data), external=False)
            for name, h in names:
                info = self.info(dll, name)
                if name.startswith("#"):   # by ordinal: the entry is the ordinal with bit 31 set
                    d4.emit(struct.pack("<I", 0x80000000 | int(name[1:])))
                    o.define("__imp_" + info["symbol"], d5, d5.emit(struct.pack("<I", 0x80000000 | int(name[1:]))))
                    continue
                hints[(dll, name)] = h if h is not None and dll.upper() in self.m.get("retail_hint_dlls", []) else info["hint"]
                a = d4.emit(b"\0" * 4)
                d4.reloc(a, "$hn_%s_%s" % (dll, name), cw.IMAGE_REL_I386_DIR32NB)
                b = d5.emit(b"\0" * 4)
                d5.reloc(b, "$hn_%s_%s" % (dll, name), cw.IMAGE_REL_I386_DIR32NB)
                o.define("__imp_" + info["symbol"], d5, b)
            d4.emit(b"\0" * 4)
            d5.emit(b"\0" * 4)
        sequence = [tuple(x) for x in self.m["hint_names"]] + [("name", dll, n) for dll, n in self.extra]
        for kind, dll, name in sequence:
            if kind == "dll":
                raw = dll.encode("ascii") + b"\0"
                o.define("$dll_" + dll, d6, d6.emit(raw + b"\0" * (len(raw) % 2)), external=False)
            else:
                raw = struct.pack("<H", hints[(dll, name)]) + name.encode("ascii") + b"\0"
                o.define("$hn_%s_%s" % (dll, name), d6, d6.emit(raw + b"\0" * (len(raw) % 2)), external=False)
        for dll in self.m["descriptors"]:
            d = d2.emit(b"\0" * 20)
            d2.reloc(d, "$ilt_" + dll, cw.IMAGE_REL_I386_DIR32NB)
            d2.reloc(d + 12, "$dll_" + dll, cw.IMAGE_REL_I386_DIR32NB)
            d2.reloc(d + 16, "$iat_" + dll, cw.IMAGE_REL_I386_DIR32NB)
        d3.emit(b"\0" * 20)
        o.write(path)

    def thunks(self, path, items):
        o = cw.Object()
        text = o.section(".text", TEXT_FLAGS, 2)
        for dll, name in items:
            symbol = self.info(dll, name)["symbol"]
            t = text.emit(b"\xff\x25\0\0\0\0")
            text.reloc(t + 2, "__imp_" + symbol, cw.IMAGE_REL_I386_DIR32)
            o.define(symbol, text, t, function=True)
        o.write(path)

    def extra_for(self, symbols):
        """(DLL, import name) of map symbols LINK resolved from an import library: thunk symbols and
        __imp_ symbols, plus the libraries' own descriptor/terminator symbols (ignored)"""
        by_symbol = {i["symbol"]: (i["dll"], name) for (dll, name), i in self.table.items()}
        out = []
        for s in symbols:
            key = by_symbol.get(s[len("__imp_"):] if s.startswith("__imp_") else s)
            if key and key not in out:
                out.append(key)
        return out

    def symbols(self):
        """{C symbol: map object name LINK would have shown} for every generated symbol"""
        out = {}
        names = self.m.get("map_objects", {})
        for dll, entries in self.m["tables"]:
            for name, h in entries:
                s = self.info(dll, name)["symbol"]
                out[s] = out["__imp_" + s] = names.get(dll.upper(), dll)
        for dll, name in self.extra:
            s = self.info(dll, name)["symbol"]
            out[s] = out["__imp_" + s] = names.get(dll.upper(), dll)
        return out

    def write(self, directory, library_object=None):
        """generated objects -> ([(anchor CRT member or None, thunk object)], idata object); objects
        that share an anchor are listed in link order.

        "library_objects" ([{source, before_run}]): code retail's link took from an import library's
        static member (RAD's mss32.lib: MSS_auto_cleanup), which LINK laid out between two thunk runs
        of one wave. That wave is split at the run; library_object(source) returns the compiled
        (non-/GL) object, placed between the two halves."""
        directory.mkdir(parents=True, exist_ok=True)
        waves = self.m["thunk_waves"]
        runs = {r["start"]: [tuple(x) for x in r["thunks"]] for r in self.m.get("thunk_runs", [])}
        inserts = {x["before_run"]: x["source"] for x in self.m.get("library_objects", [])}
        placed = []
        extra = [x for x in self.extra if x in {tuple(e) for e in self.m.get("extra_thunks", [])}]
        # "extra_thunks_after": a CRT member (normally the last "crt_late" one) after which the
        # tree-only thunks get their own object, so they displace none of retail's code; without
        # it they end the last wave.
        after = self.m.get("extra_thunks_after")
        for k, wave in enumerate(waves):
            items = [tuple(x) for x in wave["thunks"]]
            if k == len(waves) - 1 and not after:
                items += extra
            cut = [s for s in wave.get("runs", [])[1:] if s in inserts]
            if cut and library_object is None:
                raise ValueError("exe_imports library_objects need a compiler (exe_layout.py)")
            done = 0
            for j, start in enumerate(cut):
                n = sum(len(runs[s]) for s in wave["runs"][:wave["runs"].index(start)])
                path = directory / ("imports_thunks_%d%s.obj" % (k + 1, "abcdefgh"[j]))
                self.thunks(path, items[done:n])
                placed.append((wave.get("after"), path))
                placed.append((wave.get("after"), Path(library_object(inserts[start]))))
                done = n
            path = directory / ("imports_thunks_%d%s.obj" % (k + 1, "abcdefgh"[len(cut)] if cut else ""))
            self.thunks(path, items[done:])
            placed.append((wave.get("after"), path))
        if after and extra:
            path = directory / "imports_thunks_extra.obj"
            self.thunks(path, extra)
            placed.append((after, path))
        idata = directory / "imports_idata.obj"
        self.idata(idata)
        return placed, idata


# ---------------------------------------------------------------- comparison

def describe(path):
    """import order facts of an image (no RVAs): descriptors, tables, hint/name order, thunk runs"""
    d = derive(path)
    hints = {(dll, n): h for dll, names in d["tables"] for n, h in names}
    return dict(descriptors=d["descriptors"], tables=d["tables"],
                hint_names=d["hint_names"], thunk_runs=[[tuple(x) for x in r["thunks"]] for r in d["thunk_runs"]],
                hints=hints)


def check(tag, manifest=HERE / "exe_imports.json"):
    """retail vs build/TAG import order, leaving out the manifest's extra_imports (tree-only)"""
    root = HERE.parent.parent
    r, t = describe(RETAIL), describe(root / "build" / tag / "CodMP.exe")
    extra = {(d.upper(), n) for d, n in json.loads(Path(manifest).read_text()).get("extra_imports", [])}
    if extra:
        print("leaving out %d extra imports of the tree" % len(extra))
        t["tables"] = [[dll, [x for x in names if (dll.upper(), x[0]) not in extra]] for dll, names in t["tables"]]
        t["hint_names"] = [x for x in t["hint_names"] if (x[1].upper(), x[2]) not in extra]
        t["thunk_runs"] = [[x for x in run if (x[0].upper(), x[1]) not in extra] for run in t["thunk_runs"]]
        t["thunk_runs"] = [run for run in t["thunk_runs"] if run]
    print("descriptors identical:", r["descriptors"] == t["descriptors"])
    print("lookup/address tables identical:", r["tables"] == t["tables"])
    print("hint/name order identical:", r["hint_names"] == t["hint_names"])
    # single `jmp [IAT]`s are tail calls inside functions (and retail's mss32.lib code at 0x524f30)
    rt = [x for run in r["thunk_runs"] if len(run) > 1 for x in run]
    tt = [x for run in t["thunk_runs"] if len(run) > 1 for x in run]
    print("thunk sequence identical:", rt == tt, "(%d thunks; runs of two or more: retail %d, tree %d)" % (
        len(rt), sum(len(x) > 1 for x in r["thunk_runs"]), sum(len(x) > 1 for x in t["thunk_runs"])))
    for name, a, b in (("tables", r["tables"], t["tables"]), ("hint_names", r["hint_names"], t["hint_names"])):
        if a != b:
            print("  %s first difference:" % name, next(((x, y) for x, y in zip(a, b) if x != y), (len(a), len(b))))
    return r, t


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--derive", action="store_true")
    ap.add_argument("--out", type=Path, default=HERE / "exe_imports.json")
    ap.add_argument("--check")
    a = ap.parse_args()
    if a.derive:
        d = derive()
        old = json.loads(a.out.read_text()) if a.out.exists() else {}
        for key in ("thunk_waves", "retail_hint_dlls", "map_objects", "extra_imports", "extra_thunks", "extra_thunks_after",
                    "library_objects", "notes"):
            if key in old:
                d[key] = old[key]
        a.out.write_text(json.dumps(d, indent=1) + "\n")
        print("wrote", a.out, "(%d descriptors, %d thunk runs)" % (len(d["descriptors"]), len(d["thunk_runs"])))
    if a.check:
        check(a.check)


if __name__ == "__main__":
    main()

"""Layout build for the retail CoD 1.1 game and cgame DLLs (cf. ui_layout.py).

usage: python tools/layout/dll_layout.py <game|cgame> [--align | --metadata] [--stamp] [--jobs N]

  --align     record the retail placement of the current tree's definitions
              (tools/layout/<module>_layout.json "functions") from a regular build
              (build/$VC7_ALIGN_TAG, default vc7) and its bytediff pairing.
  --metadata  record the retail image's timestamps, PDB identity, Rich records and
              PE header offset (manifest "historical_metadata", used by --stamp).

Manifest "crt_mode": "library" (1.5) links LIBCMT as a library after the project's
import libraries instead of the explicit 1.1 member list ("crt_order", "link_libs").

Without --align it builds build/$VC7_TAG (default vc7_<module>_layout): each
translation unit is preprocessed, its function definitions are emitted in
retail address order (global declarations keep their source positions), and
the module is linked with the regular project settings. The retail image is
only read for comparison. Existing source is not modified.
"""
import retail
import argparse
import concurrent.futures
import difflib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

MODULES = {"game": ("game_mp", "main/game_mp_x86.dll"), "cgame": ("cgame_mp", "main/cgame_mp_x86.dll")}

if __name__ == "__main__" and len(sys.argv) > 1 and sys.argv[1] in MODULES:
    os.environ.setdefault("VC7_TAG", "vc7_%s_layout" % sys.argv[1])
import build as vc7  # noqa: E402
import dll_storage  # noqa: E402  zero-initialized storage placement (separate module)

HERE = Path(__file__).resolve().parent
ROOT = Path(vc7.ROOT)
OUT = Path(vc7.OUT)
PRAGMA = re.compile(r'^\s*#pragma\s+(optimize\s*\(\s*"([a-z]*)"\s*,\s*(on|off)\s*\)|auto_inline\s*\(\s*(on|off)\s*\))', re.M)


def split_functions(source):
    """Top-level function definitions in preprocessed C: (start, end, name, brace, pragma state)."""
    hide = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|^\s*#[^\n]*', re.S | re.M)
    clean = hide.sub(lambda m: "".join("\n" if c == "\n" else " " for c in m[0]), source)
    clean = re.sub(r"__declspec\s*\([^()]*\)", lambda m: " " * len(m[0]), clean)
    marks, state = [], {}
    for m in PRAGMA.finditer(source):
        if m[2] is not None:
            state = dict(state, **{"opt_" + (m[2] or "all"): m[3]})
        else:
            state = dict(state, auto_inline=m[4])
        marks.append((m.start(), state))
    depth, start, opened = 0, 0, None
    functions = []
    for i, c in enumerate(clean):
        if c == "{" and depth == 0:
            # a C++ operator member (operator=, operator==, operator[] ...) is named by its spelling
            match = re.search(r"\b(operator\s*[-+*/%<>=!&|^~\[\]]{1,3}|[A-Za-z_]\w*)\s*\([^{};]*\)\s*(?:const\s*)?(?:throw\s*\([^{};]*\)\s*)?$", clean[start:i], re.S)
            opened = (start, i, match[1]) if match else None
        if c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0 and opened:
                a, b, name = opened
                st = {}
                for k, value in marks:
                    if k < b:
                        st = value
                functions.append((a, i + 1, name, b, st))
                opened, start = None, i + 1
            elif depth == 0:
                opened = None
        elif c == ";" and depth == 0:
            start = i + 1
    return functions


def pragma_text(state):
    out = []
    for k, v in sorted(state.items()):
        if k.startswith("opt_"):
            out.append('#pragma optimize("%s",%s)' % ("" if k == "opt_all" else k[4:], v))
        elif k == "auto_inline":
            out.append("#pragma auto_inline(%s)" % v)
    return "\n".join(out)


def effective(state, defaults):
    return dict(defaults, **state)


def transition(src, dst):
    """Pragmas switching effective state src to dst."""
    return pragma_text({k: v for k, v in dst.items() if src.get(k) != v})


class Module:
    def __init__(self, module):
        self.module = module
        self.project, self.target = MODULES[module]
        self.proj = vc7.parse_proj(self.project)
        self.work = OUT / self.project
        self.work.mkdir(parents=True, exist_ok=True)
        self.flags = vc7.CFLAGS + vc7.PROJECT_FLAGS.get(self.project, []) + \
            ["/D" + d for d in self.proj["defs"]] + ["/I" + i for i in self.proj["incs"]]
        seen = set()
        self.objs = [(f, vc7.objname(f, seen)) for f in self.proj["files"]]
        self.manifest_path = HERE / (module + "_layout.json")
        self.manifest = json.loads(self.manifest_path.read_text()) if self.manifest_path.exists() else {}

    def run(self, command, log):
        r = subprocess.run(command, env=vc7.env(), cwd=ROOT / "src", capture_output=True, text=True, errors="replace")
        log.write_text(" ".join(command) + "\n" + r.stdout + r.stderr)
        if r.returncode:
            raise RuntimeError(str(log) + "\n" + (r.stdout + r.stderr)[-3000:])
        return r.stdout

    def file_flags(self, f):
        return vc7.file_flags(self.project, f, [])

    def preprocess(self, f, obj):
        src = ROOT / "src" / f.replace("\\", "/")
        flags = [x for x in self.flags + self.file_flags(f) if x != "/c"]
        text = self.run([vc7.tool("cl")] + flags + ["/E", str(src)], self.work / (obj + ".pp.log"))
        return text[text.index("#line"):]

    def preprocess_all(self, jobs):
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            texts = list(pool.map(lambda fo: self.preprocess(*fo), self.objs))
        return {obj: t for (f, obj), t in zip(self.objs, texts)}

    def link_order(self):
        rank = {o: k for k, o in enumerate(json.loads((HERE / "link_order.json").read_text()).get(self.project, []))}
        order = self.manifest.get("link_order")
        if order:
            rank = {o: k for k, o in enumerate(order)}
        objs = [o for f, o in self.objs]
        return sorted(objs, key=lambda o: (rank.get(o.lower(), len(rank)), objs.index(o)))

    # ---- alignment: tree definitions <-> tree map <-> retail ----
    def align(self, jobs, tag):
        os.environ["VC7_TAG"] = tag
        import bytediff as bd
        bd.TAG = tag
        _, rows = bd.run(self.module)
        paired = {int(r["taddr"], 16): r for r in rows}
        mp = ROOT / "build" / tag / (os.path.splitext(self.target)[0] + ".map")
        syms = []
        for line in open(mp, errors="replace"):
            m = re.match(r"^ 0001:([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8}) (f)? ?(i)?\s+(\S+)\s*$", line)
            if m and m[4]:
                syms.append((int(m[3], 16), m[2], m[6]))
        syms.sort()
        texts = self.preprocess_all(jobs)
        defs = []  # (obj, name, occurrence)
        for obj in self.link_order():
            occ = {}
            for a, e, n, b, st in split_functions(texts[obj]):
                occ[n] = occ.get(n, 0) + 1
                defs.append((obj, n, occ[n] - 1))
        names = []
        for addr, sym, o in syms:
            s = sym[1:] if sym.startswith("_") else sym
            s = re.sub(r"^@?(\w+)@\d+$", r"\1", s)
            names.append(s)
        sm = difflib.SequenceMatcher(None, [d[1] for d in defs], names, autojunk=False)
        layout = {}
        matched = 0
        for i, j, size in sm.get_matching_blocks():
            for k in range(size):
                obj, n, occ = defs[i + k]
                addr = syms[j + k][0]
                r = paired.get(addr)
                layout.setdefault(obj, []).append(dict(name=n, occ=occ, taddr=hex(addr),
                                                       raddr=r["raddr"] if r else None,
                                                       retail_name=r["name"] if r else None,
                                                       status=r["status"] if r else "tree_only"))
                matched += 1
        emitted = {int(x["taddr"], 16) for v in layout.values() for x in v}
        unaligned = [(hex(a), s, o) for a, s, o in syms if a not in emitted and not re.search(r"LIBCMT|\.lib:", o, re.I)]
        self.manifest["functions"] = layout
        self.manifest["unaligned_tree_symbols"] = unaligned
        self.manifest_path.write_text(json.dumps(self.manifest, indent=1) + "\n")
        print("aligned %d definitions; %d tree code symbols unaligned (non-CRT %d)" %
              (matched, len(syms) - matched, len(unaligned)))
        for u in unaligned[:40]:
            print("   ", u)

    # ---- layout build ----
    def ordered_source(self, obj, text, f):
        # Preprocessor lines (pragmas, #line) before a definition stay in place.
        functions = [(a + re.match(r"(?:[ \t]*(?:#[^\n]*)?\n)*", text[a:b]).end(), e, n, b, st)
                     for a, e, n, b, st in split_functions(text)]
        defaults ={"opt_p": "on" if "/Op" in self.file_flags(f) else "off", "auto_inline": "on"}
        entries = {(x["name"], x["occ"]): x for x in self.manifest.get("functions", {}).get(obj, [])}
        occ, keys, prev = {}, [], (-1, -1)
        for idx, (a, e, n, b, st) in enumerate(functions):
            occ[n] = occ.get(n, 0) + 1
            x = entries.get((n, occ[n] - 1))
            if x and x.get("raddr"):
                key = (int(x["raddr"], 16), 0, idx)
            else:
                key = (prev[0], 1, idx)  # unplaced definitions stay after their predecessor
            keys.append(key)
            prev = key
        ordered = [f for k, f in sorted(zip(keys, functions), key=lambda kf: kf[0])]
        if [f[2] for f in ordered] == [f[2] for f in functions]:
            return text + self.unit_pads(obj), 0
        pieces, pos = [], 0
        moved = 0
        for i, (oa, oe, on, ob, ost) in enumerate(functions):
            pieces.append(text[pos:oa])
            if i == 0:
                pieces.append(self.manifest.get("prelude", {}).get(obj, ""))
                # Prototypes for every definition emitted later than a reference to it.
                for k, (a, e, n, b, st) in enumerate(ordered):
                    if n in self.manifest.get("no_prototype", []):
                        continue
                    pattern = re.compile(r"\b" + re.escape(n) + r"\b")
                    if any(pattern.search(text[g[3]:g[1]]) for g in ordered[:k]):
                        proto = re.sub(r"^\s*#[^\n]*", "", text[a:b], flags=re.M).strip()
                        proto = re.sub(r"__declspec\s*\(\s*naked\s*\)", "", proto)
                        pieces.append(proto + ";\n")
            a, e, n, b, st = ordered[i]
            if (a, e) != (oa, oe):
                moved += 1
            est, eost = effective(st, defaults), effective(ost, defaults)
            if est != eost:
                pieces.append("\n" + transition(eost, est) + "\n")
            pieces.append(text[a:e])
            if est != eost:
                pieces.append("\n" + transition(est, eost) + "\n")
            pos = oe
        pieces.append(text[pos:])
        return "".join(pieces) + self.unit_pads(obj), moved

    def compile(self, f, obj, text):
        stem = obj[:-4]
        source, moved = self.ordered_source(obj, text, f)
        if getattr(self, "storage", None):
            source = self.storage.rewrite(obj, source)
        gen = self.work / (stem + ".c")
        gen.write_text(source)
        flags = self.flags + self.file_flags(f)
        self.run([vc7.tool("cl")] + flags + ["/Fo" + str(self.work / obj), "/Fd" + str(self.work / (stem + ".pdb")), str(gen)],
                 self.work / (obj + ".compile.log"))
        return moved

    def unit_pads(self, obj):
        """manifest "pad_units" {"<obj>": n}: n empty naked functions at the end of the unit (no code
        bytes, two LTCG symbol units each; cf. exe_layout.py).  VC7 breaks some scheduling ties by the
        program-wide symbol numbers (tools/layout/tie_probe.py), and retail numbered more units before
        some boundaries than the tree defines (code the linker dropped, symbols that leave no trace in
        the image), so the counts are fitted to retail's tie states after the unit."""
        n = self.manifest.get("pad_units", {}).get(obj, 0)
        return "".join("\n__declspec(naked) void __cdecl RetailSymbolUnits_%s_%d(void)\n{\n}\n" % (obj[:-4], k)
                       for k in range(n))

    def link(self):
        target = OUT / self.target
        target.parent.mkdir(parents=True, exist_ok=True)
        stem = target.with_suffix("")
        options = ["/nologo", "/LTCG", "/DEBUG", "/PDB:%s.pdb" % stem, "/MAP:%s.map" % stem, "/OUT:%s" % target,
                   "/MACHINE:IX86", "/DLL", "/IMPLIB:%s.lib" % stem, "/SUBSYSTEM:WINDOWS"]
        options += self.proj["lopts"] + self.manifest.get("link_options", [])
        meta = self.manifest.get("historical_metadata")
        if meta:
            options += ['/PDBALTPATH:"' + meta["pdb_path"] + '"']
        options += [str(self.work / o) for o in self.link_order()]
        if self.manifest.get("crt_mode") == "library":
            # 1.5 (manifest "crt_mode": "library", as ui_layout.py): LIBCMT stays a library,
            # searched after the project's import libraries as in a regular link, so its
            # members and the kernel32 imports they pull load in retail order. The storage
            # module is a library member searched after LIBCMT (Storage.libraries_for_link):
            # its CRT communal definitions then do not change which LIBCMT member a
            # reference loads.
            options += self.proj["libs"] + ["LIBCMT.lib"]
            if getattr(self, "storage", None):
                options += self.storage.libraries_for_link()
        else:
            if getattr(self, "storage", None):
                options += self.storage.objects_for_link()
            # Retail game/cgame searched KERNEL32 only as LIBCMT's /defaultlib,
            # i.e. after OLDNAMES: the empty 16-aligned .text of the OLDNAMES alias
            # member then precedes the import thunks (manifest "link_libs").
            options += self.manifest.get("link_libs", self.proj["libs"])
            options += self.extract_crt()
        rsp = self.work / "link.rsp"
        rsp.write_text("\n".join('"' + x + '"' if " " in x and not x.startswith("/DEF:") else x for x in options) + "\n")
        self.run([vc7.tool("link"), "@" + str(rsp)], self.work / "link.log")
        # Extracted LIBCMT members appear under their bare object names; give
        # them the library form the comparison manifests use.
        crt = {Path(c).name for c in self.extract_crt()}
        if crt:
            mp = target.with_suffix(".map")
            lines = mp.read_text(errors="replace").splitlines(True)
            pat = re.compile(r"(?<=\s)(" + "|".join(re.escape(c) for c in sorted(crt, key=len, reverse=True)) + r")(?=\s*$)")
            mp.write_text("".join(pat.sub(lambda m: "LIBCMT:" + m[1], l) for l in lines))
        return target

    def extract_crt(self):
        """LIBCMT members in retail order (manifest "crt_order"), linked as objects."""
        order = self.manifest.get("crt_order", [])
        if not order or self.manifest.get("crt_mode") == "library":
            return []
        dest = self.work / "crt"
        dest.mkdir(exist_ok=True)
        archive = Path(vc7.TOOLCHAIN) / "lib" / "LIBCMT.LIB"
        if not (dest / "libcmt.pdb").exists():  # debug info for the extracted members
            shutil.copy2(archive.with_suffix(".PDB"), dest / "libcmt.pdb")
        listing = self.run([vc7.tool("lib"), "/nologo", "/list", str(archive)], dest / "list.log")
        members = {}
        for line in listing.splitlines():
            members.setdefault(Path(line.strip().replace("\\", "/")).name.lower(), line.strip())
        out = []

        def one(name):
            path = dest / name
            if not path.exists():
                self.run([vc7.tool("lib"), "/nologo", "/extract:" + members[name.lower()], "/out:" + str(path), str(archive)],
                         dest / (name + ".log"))
            return str(path)
        with concurrent.futures.ThreadPoolExecutor(6) as pool:
            out = list(pool.map(one, order))
        return out

    def build(self, jobs):
        texts = self.preprocess_all(jobs)
        self.storage = dll_storage.prepare(self, texts, jobs)
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            moved = list(pool.map(lambda fo: self.compile(fo[0], fo[1], texts[fo[1]]), self.objs))
        print("%s: %d units compiled, %d definitions moved" % (self.project, len(self.objs), sum(moved)))
        target = self.link()
        if self.storage:
            self.storage.verify(target)
        return target


def report(module, target):
    import bytediff as bd
    import pefile
    bd.TAG = os.environ["VC7_TAG"]
    bd.CACHE = str(OUT / "cache")
    ref = ROOT / bd.CFG[module][0]
    bd.CFG[module] = (bd.CFG[module][0], str(target), str(target.with_suffix(".map")))
    _, rows = bd.run(module)
    for line in bd.summary(module, rows):
        print(line)
    core = [r for r in rows if not r["crt"]]
    at = sum(r["raddr"] == r["taddr"] for r in core)
    retail, tree = pefile.PE(str(ref), fast_load=True), pefile.PE(str(target), fast_load=True)
    unm = sum(retail.get_data(int(r["raddr"], 16) - retail.OPTIONAL_HEADER.ImageBase, r["rlen"]) ==
              tree.get_data(int(r["taddr"], 16) - tree.OPTIONAL_HEADER.ImageBase, r["rlen"]) for r in core)
    first = None
    for r in sorted(core, key=lambda r: int(r["raddr"], 16)):
        if r["raddr"] != r["taddr"]:
            first = r
            break
    print("core functions at retail address: %d/%d; unmasked identical: %d" % (at, len(core), unm))
    if first:
        print("first displaced:", first["name"], first["raddr"], "->", first["taddr"], first["obj"])
    secs = []
    for a, b in zip(retail.sections, tree.sections):
        da, db = a.get_data(), b.get_data()
        n = min(len(da), len(db))
        same = sum(1 for i in range(n) if da[i] == db[i])
        secs.append("%s %d/%d (vsize %x vs %x)" % (a.Name.rstrip(b"\0").decode(), same, len(da), a.Misc_VirtualSize, b.Misc_VirtualSize))
    print("section bytes equal at same offset:", "; ".join(secs))
    json.dump(dict(target=module, results=rows), open(OUT / ("bytediff_%s.json" % module), "w"), indent=1)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("module", choices=sorted(MODULES))
    ap.add_argument("--align", action="store_true")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--no-report", action="store_true")
    ap.add_argument("--stamp", action="store_true", help="apply historical metadata (only succeeds on a native payload match)")
    ap.add_argument("--metadata", action="store_true",
                    help="record the retail image's historical metadata in the manifest (ui_manifest.read_metadata)")
    a = ap.parse_args()
    m = Module(a.module)
    if a.align:
        m.align(a.jobs, os.environ.get("VC7_ALIGN_TAG", "vc7"))
        return
    if a.metadata:
        from ui_manifest import read_metadata
        m.manifest["historical_metadata"] = read_metadata(ROOT / retail.DIR / Path(m.target).name)
        m.manifest_path.write_text(json.dumps(m.manifest, indent=1) + "\n")
        print(json.dumps(m.manifest["historical_metadata"], indent=1))
        return
    target = m.build(a.jobs)
    print("linked", target)
    if not a.no_report:
        report(a.module, target)
    if a.stamp:
        # Historical timestamps, PDB identity, Rich record and header placement;
        # refuses unless every section payload already equals retail.
        from ui_metadata import normalize
        result = normalize(target, ROOT / retail.DIR / Path(m.target).name, m.manifest["historical_metadata"])
        print("whole DLL after historical metadata normalization:", result["final_sha256"])


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

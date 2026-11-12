"""Compile generated executable source in recovered retail definition order.

No executable bytes are patched or copied. The normal source and build remain
unchanged. Use --align --baseline TAG to recover placement, then --build
(or tools/layout/exe_realign.py --tag LAYOUT_TAG, which reads a layout build).

Manifest keys used here besides dll_layout's ("functions", "crt_order", "link_order"):
  crt_order          LIBCMT.LIB members in retail order; "libcpmt:<member>" / "oldnames:<member>"
                     entries are LIBCPMT.LIB / OLDNAMES.LIB members (tools/layout/exe_crt_order.py)
  link_libs          import/system libraries in retail's search order (import directory order)
  imports            tools/layout/exe_imports.json: import tables and thunk waves generated in
                     retail order (exe_imports.py); tree-only imports are appended automatically
  crt_late           LIBCMT members LTCG code generation asked for, linked after the last wave
  crt_late_include   without "crt_late"/"imports": /INCLUDE symbols that make the library search
                     pull those members in retail's order (after every import thunk LINK makes)
  crt_oldnames       OLDNAMES.LIB members whose empty 16-aligned .text pads the CRT like retail's
                     ({member, after}; an "oldnames:" crt_order entry does the same)
  exclude_sources    project units left out of this build (tree-only scaffolding)
  place_storage      zero-initialised objects at their retail addresses (dll_storage.py with
                     tools/layout/exe_storage.json; discovery/resolution: tools/layout/wf_storage.py).
                     A full --build plans every unit; --only/--link reuse that plan (CachedStorage)
A few C++ units keep top-level extern "C" blocks (stringed_hooks, stringed_unassigned);
split_functions sees through them so they are ordered like the C units (each moved definition keeps
its C linkage).
"""
import retail
import argparse
import json
import os
from pathlib import Path
import re
import sys

os.environ.setdefault("VC7_TAG", "vc7_exe_layout_campaign_20261011")
import build as vc7
import dll_layout

dll_layout.MODULES["exe"] = ("CodMP", "CodMP.exe")

LINKAGE = re.compile(r'\bextern\s*"C"\s*\{')
HIDDEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*|^\s*#[^\n]*', re.S | re.M)


def c_linkage_blocks(source):
    """(scan text, [(start, end)]) for the top-level `extern "C" { ... }` blocks of `source`.

    The scan text is `source` with each block's opener and closing brace replaced by blanks ending
    in ';' (a statement boundary): positions stay valid for the original text.
    """
    clean = HIDDEN.sub(lambda m: "".join("\n" if c == "\n" else " " for c in m[0]), source)
    openers = {}
    for m in LINKAGE.finditer(source):
        if clean[m.start():m.start() + 6] == "extern":
            openers[m.end() - 1] = m.start()
    if not openers:
        return source, []
    text, depth, stack, ranges = list(source), 0, [], []
    for i, c in enumerate(clean):
        if c == "{":
            if depth == 0 and i in openers:
                stack.append(openers[i])
                for k in range(openers[i], i):
                    text[k] = "\n" if source[k] == "\n" else " "
                text[i] = ";"
                continue
            depth += 1
        elif c == "}":
            if depth == 0 and stack:
                ranges.append((stack.pop(), i + 1))
                text[i] = ";"
                continue
            depth -= 1
    return "".join(text), ranges


def split_functions(source):
    """dll_layout.split_functions, seeing through top-level `extern "C" { ... }` blocks.

    The C++ units (script/, xanim/, stringed/; /TP) wrap their whole body in one linkage block, so
    the plain splitter found no top-level definitions there and they kept source order.
    Executable.ordered_source re-wraps each moved definition in its own `extern "C"` block, so
    block-scope extern declarations inside the bodies keep C linkage.
    """
    return dll_layout.split_functions(c_linkage_blocks(source)[0])


SYSTEM_INCLUDE = re.compile(r'tools[\\/]+vc7[\\/]+(?:include|platformsdk)[\\/]', re.I)
LINE_MARK = re.compile(r'^#line \d+ "([^"]*)"', re.M)


_marks_cache = {}


def system_header_at(text, pos):
    """True when the preprocessed text at pos comes from the compiler's include directories."""
    import bisect
    key = id(text)
    if key not in _marks_cache or _marks_cache[key][0] is not text:
        marks = [(m.start(), bool(SYSTEM_INCLUDE.search(m[1]))) for m in LINE_MARK.finditer(text)]
        _marks_cache[key] = (text, [m[0] for m in marks], [m[1] for m in marks])
    _, starts, system = _marks_cache[key]
    i = bisect.bisect_right(starts, pos) - 1
    return i >= 0 and system[i]


def initialiser_literals(chunk):
    """True when a top-level initialiser in this declaration chunk contains a string literal."""
    clean = HIDDEN.sub(lambda m: "".join("\n" if c == "\n" else " " for c in m[0]), chunk)
    for m in HIDDEN.finditer(chunk):
        if m[0].startswith('"'):
            head = clean[:m.start()]
            head = head[max(head.rfind(";"), head.rfind("}")) + 1:]
            if "=" in head and not re.search(r"\bextern\s*$", head):
                return True
    return False


class Executable(dll_layout.Module):
    def __init__(self):
        super().__init__("exe")

    def exclude_sources(self):
        """Drop the manifest's "exclude_sources" (project paths) from this build: tree-only units
        retail has no trace of (crash reporter, hang watchdog, console main(), diagnostics). Their
        external functions would otherwise all be linked (LTCG keeps every external definition)."""
        drop = {p.replace("/", "\\").lower() for p in self.manifest.get("exclude_sources", [])}
        found = {f.lower() for f, o in self.objs} & drop
        if found != drop:
            raise ValueError("exclude_sources not in the project: " + ", ".join(sorted(drop - found)))
        self.objs = [(f, o) for f, o in self.objs if f.lower() not in drop]

    def ordered_source(self, obj, text, source):
        for edit in self.manifest.get("declaration_rewrites", {}).get(obj, []):
            if text.count(edit["from"]) != edit["count"]:
                raise ValueError("Candidate declaration no longer matches in " + obj)
            text = text.replace(edit["from"], edit["to"])
        for name, edit in self.manifest.get("body_rewrites", {}).get(obj, {}).items():
            definitions = [f for f in split_functions(text) if f[2] == name]
            if len(definitions) != 1:
                raise ValueError("Ambiguous candidate definition: " + name)
            start, end, _, brace, _ = definitions[0]
            body = text[brace:end]
            if body.count(edit["from"]) != 1:
                raise ValueError("Candidate source no longer matches: " + name)
            text = text[:brace] + body.replace(edit["from"], edit["to"]) + text[end:]
        if obj in self.manifest.get("retain_source_order", []):
            return text, 0
        if obj == "buildNumber_mp.obj" and self.manifest.get("build_stamp_constants"):
            string = r'"(?:\\.|[^"\\])*"'
            call = re.search(r'sprintf\(\s*buildnum\s*,\s*(' + string +
                             r')\s*,\s*1412\s*,\s*(' + string + r')\s*,\s*(' + string + r')\s*\)', text)
            if not call:
                raise ValueError("Cannot recover build-stamp literals")
            declarations = "\n" + "\n".join('static const char %s[] = %s;' % (name, call[index])
                         for index, name in enumerate(("exeBuildFormat", "exeBuildDate", "exeBuildTime"), 1)) + "\n"
            text = text[:call.start()] + "sprintf(buildnum, exeBuildFormat, 1412, exeBuildDate, exeBuildTime)" + text[call.end():]
            first = split_functions(text)[0][0]
            text = text[:first] + declarations + text[first:]
        # Keep declarations and type definitions in original order. Replace
        # each old body with its prototype, then append the ordered bodies:
        # this preserves visibility for tables referring to earlier functions
        # and for functions using types/globals declared late in the unit.
        functions = [(a + re.match(r"(?:[ \t]*(?:#[^\n]*)?\n)*", text[a:b]).end(), e, n, b, st)
                     for a, e, n, b, st in split_functions(text)]
        if obj in self.manifest.get("keep_system_header_functions", []):
            # The inline functions of the compiler's own headers (<new>, <xstring>, ...) stay where
            # the headers define them: neither ordered nor counted in the manifest's occurrences.
            functions = [f for f in functions if not system_header_at(text, f[0])]
        entries = {(x["name"], x["occ"]): x for x in self.manifest.get("functions", {}).get(obj, [])}
        occ, ordered, previous = {}, [], -1
        for index, (a, e, name, brace, state) in enumerate(functions):
            occurrence = occ.get(name, 0)
            occ[name] = occurrence + 1
            entry = entries.get((name, occurrence))
            address = int(entry["raddr"], 16) if entry and entry.get("raddr") else previous
            key = (address, 0 if entry and entry.get("raddr") else 1, index)
            ordered.append((key, (a, e, name, brace, state)))
            previous = address
        ordered.sort()
        rank = {key[2]: r for r, (key, _) in enumerate(ordered)}
        defaults = {"opt_p": "on" if "/Op" in self.file_flags(source) else "off", "auto_inline": "on"}
        blocks = c_linkage_blocks(text)[1]
        pieces, position, emitted = [], 0, 0

        def bodies(lo, hi, at=None):
            # at: the text position the bodies are emitted at (None: the end of the unit).  A
            # C++-linkage definition (e.g. an inline function of a C++ standard header) emitted
            # inside an `extern "C" { ... }` block keeps its C++ linkage.
            inside = at is not None and any(lo_ <= at < hi_ for lo_, hi_ in blocks)
            for key, (a, e, name, brace, state) in ordered[lo:hi]:
                pieces.append('\n#pragma optimize("",on)\n#pragma optimize("p",%s)\n#pragma auto_inline(on)\n' % defaults["opt_p"])
                pieces.append(dll_layout.pragma_text(state) + "\n")
                linkage = any(lo_ <= a < hi_ for lo_, hi_ in blocks)
                if linkage:
                    pieces.append('extern "C" {\n' + text[a:e] + '\n}')
                elif inside:
                    pieces.append('extern "C++" {\n' + text[a:e] + '\n}')
                else:
                    pieces.append(text[a:e])

        # String literals are COMDATs emitted in reverse front-end order, so the literals of a
        # file-scope initialiser belong between the bodies around it.  Before a declaration chunk
        # whose initialisers hold string literals, emit the ordered bodies that precede the chunk's
        # following function, when all of them stood before the chunk in the source: they then
        # see exactly the declarations they saw there, and the data definition order is unchanged.
        # A trailing chunk (no following function) stays ahead of every body: retail's tr_init
        # infoParms names come out at the end of the unit's literals, as hoisted data does.
        # "definition_anchors" {obj: [names]} (exe round 48): the same for a chunk defining one of these
        # C++ objects. VC7 creates a unit's $E initializer/atexit helpers in front-end order, so
        # an object defined after functions with C++ local statics (stringed_ingame's
        # gvLanguagesAvailable after ConvertCRLiterals_Read / InsideQuotes) must stay after their bodies.
        anchor = obj not in self.manifest.get("literal_anchor_skip", [])
        anchored = self.manifest.get("definition_anchors", {}).get(obj, [])
        anchor_pattern = re.compile(r"\b(?:%s)\s*;" % "|".join(map(re.escape, anchored))) if anchored else None

        def anchors(chunk):
            return bool(anchor_pattern and anchor_pattern.search(HIDDEN.sub(" ", chunk)))
        for index in range(len(functions) + 1):
            last = index == len(functions)
            chunk_end = len(text) if last else functions[index][0]
            if anchor and not last and (initialiser_literals(text[position:chunk_end]) or anchors(text[position:chunk_end])):
                upto = rank[index]
                if upto > emitted and all(key[2] < index for key, _ in ordered[emitted:upto]):
                    bodies(emitted, upto, position)
                    emitted = upto
            pieces.append(text[position:chunk_end])
            if last:
                break
            a, e, name, brace, state = functions[index]
            prototype = re.sub(r"^\s*#[^\n]*", "", text[a:brace], flags=re.M).strip()
            prototype = re.sub(r"__declspec\s*\(\s*naked\s*\)", "", prototype)
            # C++ units: an out-of-class member definition (Class::member) is already declared
            # in its class, and redeclaring it at namespace scope is an error (C2761).
            if not re.search(r"\b\w+\s*::\s*(?:~?\w+|operator\s*[^\s(]+)\s*\(", prototype):
                pieces.append(prototype + ";\n")
            position = e
        bodies(emitted, len(ordered))
        moved = sum(key[2] != index for index, (key, _) in enumerate(ordered))
        return "".join(pieces), moved

    # crt_order prefix -> (library, subdirectory of crt/, map tag)
    CRT_LIBRARIES = {"": ("LIBCMT.LIB", "", "LIBCMT:"),
                     "libcpmt:": ("LIBCPMT.LIB", "libcpmt", "libcpmt:"),
                     "oldnames:": ("OLDNAMES.LIB", "oldnames", "OLDNAMES:")}

    @classmethod
    def crt_library(cls, entry):
        """crt_order entry -> (prefix, member)"""
        prefix = next((p for p in cls.CRT_LIBRARIES if p and entry.startswith(p)), "")
        return prefix, entry[len(prefix):]

    def extract_crt_order(self):
        """crt_order members as objects, in order: LIBCMT.LIB members by name, LIBCPMT.LIB (the C++
        library) members as "libcpmt:<member>", OLDNAMES.LIB members as "oldnames:<member>"
        (extracted to crt/, crt/libcpmt/ and crt/oldnames/)."""
        order = self.manifest.get("crt_order", [])
        if not order:
            return []
        dest = self.work / "crt"
        dest.mkdir(exist_ok=True)
        archives = {}
        for prefix, (name, subdir, tag) in self.CRT_LIBRARIES.items():
            if prefix and not any(self.crt_library(o)[0] == prefix for o in order):
                continue
            sub = dest / subdir
            sub.mkdir(exist_ok=True)
            archive = Path(vc7.TOOLCHAIN) / "lib" / name
            pdb = sub / archive.with_suffix(".pdb").name.lower()
            if archive.with_suffix(".PDB").exists() and not pdb.exists():  # debug info for the members
                dll_layout.shutil.copy2(archive.with_suffix(".PDB"), pdb)
            listing = self.run([vc7.tool("lib"), "/nologo", "/list", str(archive)], sub / "list.log")
            members = {}
            for line in listing.splitlines():
                members.setdefault(Path(line.strip().replace("\\", "/")).name.lower(), line.strip())
            archives[prefix] = (archive, sub, members)

        align = self.manifest.get("crt_section_align", {})

        def one(entry):
            prefix, member = self.crt_library(entry)
            archive, sub, members = archives[prefix]
            path = sub / member
            if not path.exists():
                self.run([vc7.tool("lib"), "/nologo", "/extract:" + members[member.lower()], "/out:" + str(path),
                          str(archive)], sub / (member + ".log"))
            if entry in align:
                self.align_coff_sections(path, align[entry])
            return str(path)
        with dll_layout.concurrent.futures.ThreadPoolExecutor(6) as pool:
            return list(pool.map(one, order))

    @staticmethod
    def align_coff_sections(path, wanted):
        """Set the alignment of the COMDAT sections holding the named symbols ({symbol: bytes}) in an extracted
        CRT object, in place and idempotently (manifest "crt_section_align"). Our LIBCPMT 7.00.9466 string.obj
        gives ?_Xran/?_Xlen 1-byte-aligned COMDATs; retail's sit 16-aligned (round 107/108 CRT pad pair)."""
        import struct
        b = bytearray(Path(path).read_bytes())
        _mach, _nsec, _ts, symp, nsym, opt, _ch = struct.unpack_from("<HHIIIHH", b, 0)
        strt = symp + nsym * 18

        def name(off):
            raw = b[off:off + 8]
            if raw[:4] == b"\0\0\0\0":
                o = struct.unpack_from("<I", raw, 4)[0]
                return b[strt + o:b.index(0, strt + o)].decode()
            return raw.rstrip(b"\0").decode()
        sections = {}
        i = 0
        while i < nsym:
            o = symp + i * 18
            n = name(o)
            if n in wanted:
                sections[n] = struct.unpack_from("<h", b, o + 12)[0]
            i += 1 + b[o + 17]
        missing = set(wanted) - set(sections)
        if missing:
            raise SystemExit("crt_section_align: %s not in %s" % (sorted(missing), path))
        codes = {1: 1, 2: 2, 4: 3, 8: 4, 16: 5, 32: 6, 64: 7}
        changed = False
        for n, sec in sections.items():
            ho = 20 + opt + (sec - 1) * 40 + 36
            fl = struct.unpack_from("<I", b, ho)[0]
            nf = (fl & ~0x00F00000) | (codes[int(wanted[n])] << 20)
            if nf != fl:
                struct.pack_into("<I", b, ho, nf)
                changed = True
        if changed:
            Path(path).write_bytes(bytes(b))

    def crt_label(self, path):
        """(member name, map tag) LINK would print for an extracted CRT object: LIBCPMT members (crt/
        libcpmt/) keep the tag LINK gives a member it pulls from libcpmt.lib; OLDNAMES members (crt/
        oldnames/, or crt_oldnames' oldnames_<member>) get "OLDNAMES:"; crt_late's libcmt_<member>
        and the crt_order LIBCMT members get "LIBCMT:"."""
        p = Path(path)
        name = p.name
        if p.parent.name.lower() == "libcpmt":
            return name, "libcpmt:"
        if p.parent.name.lower() == "oldnames":
            return name, "OLDNAMES:"
        if name.startswith("oldnames_"):
            return name[len("oldnames_"):], "OLDNAMES:"
        return self.crt_member(path), "LIBCMT:"

    def generate_imports(self, more_extra=()):
        """Import tables and thunk waves in retail order (manifest "imports": tools/layout/exe_imports.py)."""
        if not self.manifest.get("imports"):
            return None
        import exe_imports
        description = json.loads((dll_layout.HERE / self.manifest["imports"]).read_text())
        environment = vc7.env()
        search = environment["LIB"].split(os.pathsep)
        libraries = []
        for name in self.manifest.get("link_libs", self.proj["libs"]):
            found = [Path(d) / name for d in search if (Path(d) / name).exists()]
            if not found:
                raise FileNotFoundError(name)
            libraries.append(found[0])
        table = exe_imports.lib_table(libraries, vc7.tool("dumpbin"), environment)
        extra = [tuple(x) for x in description.get("extra_imports", [])] + list(more_extra)
        imports = exe_imports.Imports(description, table, extra)
        if more_extra:
            imports.m = dict(imports.m, extra_thunks=list(imports.m.get("extra_thunks", [])) + [list(x) for x in more_extra])
        imports.objects = imports.write(self.work / "imports", self.library_object)
        return imports

    def library_object(self, source):
        """exe_imports.json "library_objects": an import library's static member (tools/layout/<source>),
        compiled without /GL like a library object, so it is outside LTCG's code generation."""
        path = dll_layout.HERE / source
        out = self.work / "imports" / (Path(source).stem + ".obj")
        self.run([vc7.tool("cl"), "/nologo", "/c", "/TC", "/MT", "/O2", "/W1", "/Zl", "/Fo" + str(out), str(path)],
                 self.work / "imports" / (Path(source).stem + ".compile.log"))
        return out

    def place_imports(self, crt_objects, imports):
        """CRT members with the thunk waves after their anchors, then the tables (only .idata$ sections).
        Objects that share an anchor keep their listed order."""
        placed, idata = imports.objects
        ordered = list(crt_objects)
        count = {}
        for anchor, obj in placed:
            key = (anchor or "").lower()
            n = count.get(key, 0)
            count[key] = n + 1
            if anchor is None:
                ordered.insert(n, str(obj))
                continue
            at = [k for k, p in enumerate(ordered) if self.crt_member(p).lower() == anchor.lower()]
            if len(at) != 1:
                raise ValueError("thunk wave anchor %s is not one crt_order member" % anchor)
            ordered.insert(at[0] + 1 + n, str(obj))
        return ordered + [str(idata)]

    def relabel_imports(self, map_path, imports):
        """Show the generated imports under the import library names LINK would have printed.
        Returns the symbols LINK still resolved from an import library (they split the tables)."""
        lines = map_path.read_text(errors="replace").splitlines(True)
        line_re = re.compile(r"^( 000\d:[0-9a-f]+\s+(\S+)\s+[0-9a-f]{8} (?:f )?\s*)(\S+)(\s*)$")
        pulled = [m[2] for m in map(line_re.match, lines) if m and re.match(r"^\w+:\S+\.dll$", m[3], re.I)]
        if pulled:
            return pulled
        labels = imports.symbols()
        generated = {"imports_idata.obj"} | {Path(p).name for a, p in imports.objects[0]}

        def relabel(line):
            m = line_re.match(line)
            if m and m[3] in generated and m[2] in labels:
                return m[1] + labels[m[2]] + m[4]
            return line
        map_path.write_text("".join(relabel(l) for l in lines))
        return []

    def link(self):
        vc7.implibs(vc7.env())
        target = dll_layout.OUT / self.target
        stem = target.with_suffix("")
        options = ["/nologo", "/LTCG", "/DEBUG", "/PDB:%s.pdb" % stem,
                   "/MAP:%s.map" % stem, "/OUT:%s" % target, "/MACHINE:IX86",
                   "/FIXED", "/SUBSYSTEM:WINDOWS"]
        options += self.proj["lopts"]
        # Retail's CodeView record names c:\trees\mk\game\CoDMP.pdb (51 bytes in .rdata): link with
        # the historical PDB path like the DLL layouts (manifest "historical_metadata").
        meta = self.manifest.get("historical_metadata")
        if meta and meta.get("pdb_path"):
            options += ['/PDBALTPATH:"' + meta["pdb_path"] + '"']
        # Members left to the library search (exe_crt_order.py LATE, without "crt_late") are pulled
        # in the order their symbols become undefined; /INCLUDE names them in retail's order up front.
        options += ["/INCLUDE:" + symbol for symbol in self.manifest.get("crt_late_include", [])]
        if getattr(self, "storage", None) and hasattr(self.storage, "objects_first"):
            options += self.storage.objects_first()   # storage subsections numbered first (dll_storage)
        options += [str(self.work / o) for o in self.link_order()]
        if getattr(self, "storage", None):
            options += self.storage.objects_for_link()
        for source in self.proj["rcs"]:
            resource = self.work / (Path(source).stem + ".res")
            self.run([vc7.tool("rc"), "/r", "/fo" + str(resource)] +
                     ["/d" + d for d in self.proj["defs"]] +
                     ["/i" + i for i in self.proj["incs"]] + [source],
                     self.work / (Path(source).stem + ".rc.log"))
            options.append(str(resource))
        # Retail's import directory lists WINMM, WSOCK32, mss32, DDRAW before KERNEL32 ... and its
        # thunk groups come in that order: its command line named those libraries ahead of the
        # default libraries (manifest "link_libs"; mss32/ddraw are otherwise only #pragma
        # comment(lib) default libraries, searched after LIBCMT).
        options += self.manifest.get("link_libs", self.proj["libs"])
        crt_objects = self.extract_crt()
        # The map rewrite below tags members by bare object name; a tree unit
        # of the same name (qcommon/common.c vs libcmt common.obj) would be
        # mislabelled as CRT. (crt_late members are extracted under a "libcmt_" file name.)
        clash = {Path(p).name.lower() for p in crt_objects} & {o.lower() for f, o in self.objs}
        if clash:
            raise ValueError("crt_order member shares a tree object name: " + ", ".join(sorted(clash)))
        imports = self.generate_imports()
        base = list(options)
        for attempt in (1, 2):
            options = base + (self.place_imports(crt_objects, imports) if imports else list(crt_objects))
            rsp = self.work / "link.rsp"
            rsp.write_text("\n".join('"' + x + '"' if " " in x and not x.startswith("/DEF:") else x
                                     for x in options) + "\n")
            self.run([vc7.tool("link"), "@" + str(rsp)], self.work / "link.log")
            if not imports:
                break
            pulled = self.relabel_imports(target.with_suffix(".map"), imports)
            if not pulled:
                break
            if attempt == 2:
                raise RuntimeError("symbols still resolved from import libraries:\n  " + "\n  ".join(pulled[:30]))
            # A tree-only import (the manifest's tables are retail's): add it to the generated
            # tables like the manifest's "extra_imports" and link again.
            extra = imports.extra_for(pulled)
            print("exe_layout: tree-only imports not in exe_imports.json extra_imports: %s" % extra)
            imports = self.generate_imports(extra)
        if crt_objects:
            # Keep map provenance identical to the ordinary library build so
            # the comparison continues to classify these members as CRT. An OLDNAMES member
            # defines no addressed symbol (its weak external lists under its target's object),
            # so a LIBCMT member of the same file name keeps its tag.
            labels = {}
            for path in crt_objects:
                member, tag = self.crt_label(path)
                if tag != "OLDNAMES:" or Path(path).name not in labels:
                    labels[Path(path).name] = tag + member
            pattern = re.compile(r"(?<=\s)(" + "|".join(re.escape(name) for name in sorted(labels, key=len, reverse=True)) + r")(?=\s*$)")
            path = target.with_suffix(".map")
            path.write_text("".join(pattern.sub(lambda match: labels[match[1]], line)
                                    for line in path.read_text(errors="replace").splitlines(True)))
        return target

    def oldnames_members(self, crt):
        """Insert the manifest's "crt_oldnames" OLDNAMES.LIB members ({member, after}) after their
        anchor member. An OLDNAMES alias member has one empty .text section with LINK's default
        16-byte alignment: where retail's library search pulled one between two LIBCMT members, the
        next member starts on a 16-byte boundary (retail 0x537221-0x53722f before _strupr)."""
        entries = self.manifest.get("crt_oldnames", [])
        if not entries:
            return crt
        dest = self.work / "crt"
        archive = Path(vc7.TOOLCHAIN) / "lib" / "OLDNAMES.LIB"
        listing = self.run([vc7.tool("lib"), "/nologo", "/list", str(archive)], dest / "oldnames_list.log")
        members = {Path(line.strip().replace("\\", "/")).name.lower(): line.strip() for line in listing.splitlines() if line.strip()}
        out = list(crt)
        for entry in entries:
            path = dest / ("oldnames_" + entry["member"])
            if not path.exists():
                self.run([vc7.tool("lib"), "/nologo", "/extract:" + members[entry["member"].lower()], "/out:" + str(path),
                          str(archive)], dest / ("oldnames_" + entry["member"] + ".log"))
            at = [k for k, p in enumerate(out) if Path(p).name.lower() == entry["after"].lower()]
            if len(at) != 1:
                raise ValueError("crt_oldnames anchor %s is not one crt_order member" % entry["after"])
            out.insert(at[0] + 1, str(path))
        return out

    LATE_PREFIX = "libcmt_"

    def crt_member(self, path):
        """LIBCMT member name of an extracted object (crt_late files carry LATE_PREFIX)"""
        name = Path(path).name
        return name[len(self.LATE_PREFIX):] if name.startswith(self.LATE_PREFIX) else name

    def extract_crt(self):
        """crt_order members (dll_layout), then the manifest's "crt_late" members: the ones retail's
        LINK resolved only for LTCG code generation, after the last thunk wave. Those are extracted
        as libcmt_<member> (LIBCMT's common.obj shares qcommon/common.c's object name) and only when
        the imports are generated: otherwise they would precede every import thunk."""
        out = self.extract_crt_order()
        out = self.oldnames_members(out)
        late = self.manifest.get("crt_late", [])
        if not late or not self.manifest.get("imports"):
            return out
        dest = self.work / "crt"
        archive = Path(vc7.TOOLCHAIN) / "lib" / "LIBCMT.LIB"
        listing = self.run([vc7.tool("lib"), "/nologo", "/list", str(archive)], dest / "list.log")
        members = {}
        for line in listing.splitlines():
            members.setdefault(Path(line.strip().replace("\\", "/")).name.lower(), line.strip())
        for name in late:
            path = dest / (self.LATE_PREFIX + name)
            if not path.exists():
                self.run([vc7.tool("lib"), "/nologo", "/extract:" + members[name.lower()], "/out:" + str(path), str(archive)],
                         dest / (name + ".late.log"))
            out.append(str(path))
        return out


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--align", action="store_true")
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--link", action="store_true", help="relink already compiled generated objects")
    parser.add_argument("--baseline", default="vc7_exe_r3_final_20261011")
    parser.add_argument("--jobs", type=int, default=6)
    parser.add_argument("--only", help="rebuild these source basenames in an already populated layout build")
    parser.add_argument("--discover-storage", action="store_true")
    parser.add_argument("--manifest", type=Path, help="saved layout manifest to reproduce a checkpoint")
    parser.add_argument("--stamp", action="store_true", help="after --build/--link: apply the historical metadata (exe_metadata.py; refuses unless the stamped image is retail)")
    args = parser.parse_args()
    module = Executable()
    if args.manifest:
        module.manifest_path = args.manifest.resolve()
        module.manifest = json.loads(module.manifest_path.read_text())
    module.exclude_sources()
    os.environ["VC7_STORAGE"] = "1" if args.discover_storage or module.manifest.get("place_storage") else "0"
    if module.manifest.get("place_storage") and (args.only or args.link):
        # incremental build: the module-wide ownership plan the last full build of build/$VC7_TAG saved
        import dll_storage
        module.storage = dll_storage.CachedStorage(module)
    if args.discover_storage:
        import dll_storage
        original = dll_layout.Module
        dll_layout.Module = lambda name: module if name == "exe" else original(name)
        try:
            dll_storage.write_manifest("exe", dll_storage.discover("exe", args.jobs))
        finally:
            dll_layout.Module = original
    if args.align:
        import bytediff
        directory = Path(vc7.ROOT) / "build" / args.baseline
        bytediff.CFG["exe"] = (str(Path(vc7.ROOT) / (retail.DIR + "/CoDMP.exe")),
                               str(directory / "CodMP.exe"), str(directory / "CodMP.map"))
        bytediff.CACHE = str(directory / "cache")
        module.align(args.jobs, args.baseline)
    if args.build:
        if args.only:
            only = {name.lower() for name in args.only.split(",")}
            selected = [(f, obj) for f, obj in module.objs if Path(f.replace("\\", "/")).name.lower() in only]
            if len(selected) != len(only):
                raise ValueError("Source selection is missing or ambiguous")
            for f, obj in selected:
                module.compile(f, obj, module.preprocess(f, obj))
            module.link()
        else:
            module.build(args.jobs)
    elif args.link:
        module.link()
    if args.stamp:
        # Historical timestamps, PDB identity, Rich record and header placement only: exe_metadata
        # refuses (and writes nothing) unless the stamped image is byte-identical to retail.
        import exe_metadata
        summary = exe_metadata.stamp(dll_layout.OUT / module.target, module.manifest["historical_metadata"])
        exe_metadata.print_summary(summary)
        if not summary.get("stamped"):
            sys.exit(1)


if __name__ == "__main__":
    main()

"""Zero-initialized storage (BSS) placement for the game/cgame layout builds (cf. ui_layout.py).

usage: python tools/layout/dll_storage.py <game|cgame> --discover [--jobs N]   regenerate <module>_storage.json
       python tools/layout/dll_storage.py <game|cgame> --audit                  audit build/$VC7_TAG (vc7_<module>_layout)

LTCG emits every translation unit's zero-initialized objects into one shared .bss and orders them
itself, so the retail order cannot be reproduced by source order. As in the UI layout, each object
gets its own COFF subsection named after its recovered retail address (".bss$200A06A0"); LINK
concatenates the subsections in name order after the plain .bss, which then holds only the CRT
objects' own storage. The objects keep their original definitions and types in their own units:
the generated source of each unit wraps every zero-initialized definition (globals, tentative
definitions, file statics, the .bss$scri import block) in `#pragma bss_seg(push, ".bss$<ADDRESS>")`
... `#pragma bss_seg(pop)` with `__declspec(align(1))`, dropping a zero initializer (same storage;
VC7 would otherwise treat the object as initialized data). A function-local static is hoisted to a
file static `<module>local_<function>_<name>` just before its function and the function's references
are renamed (UI's renaming trick): a bss_seg pragma inside a function body changes VC7's LTCG register
calling conventions for that unit (cgame ui_shared_mp: 83 functions lost identity). A tentative
definition shared by several units (a common) is defined by the first unit in link order; the others
keep their tentative definition, which LINK resolves to it. Every object then sits alone in a
subsection, so the map's section table gives every object's address, statics included.
A generated <module>_zero_storage.c supplies the gap padding (unsigned char arrays, 1-byte section
alignment) and defines the CRT's communal variables (<common>: __mbctype, __bufin, ...) at their
retail addresses, since LINK would otherwise allocate commons at the end of the plain .bss.

Discovery (--discover; build/vc7_<module>_storage_discover) regenerates tools/layout/<module>_storage.json:
  1. each unit's generated (function-ordered) source is compiled without /GL and with /FAs; the
     listing names every zero-initialized object (_BSS / bss$ segments, COMM) with its exact size;
  2. the layout build is linked with each object in a numbered subsection (.bss$Qnnnnn); a /FAs
     compile of every rewritten unit first checks that each object sits alone in its subsection;
  3. retail addresses ("how"): "code" = consensus of the data operands of identical-shape code pairs
     (bytediff); "data" = relocated pointers inside initialized tables reached from that code (cvar
     tables); "near" = operands of byte-identical instruction runs inside not-yet-matching functions;
     "comment" = the address in the declaration's source comment; "gap"/"gap-ambiguous" = the free
     gap next to the object's placed tree-order neighbour. Source comments that disagree with the
     code evidence are listed in "notes".
The layout build (dll_layout.py) applies the manifest through prepare/rewrite/objects_for_link/verify
and writes build/$VC7_TAG/storage_audit_<module>.json (absolute and .data-relative addresses).
Environment: VC7_STORAGE=0 disables placement (comparison builds); VC7_STORAGE_PREFIX=<hex> inserts
that many bytes ahead of the storage block, a diagnostic that compensates for a plain .data/.bss of
the wrong size so the block's own layout can be checked at retail .data offsets.

CodMP.exe (exe_layout.py, manifest "place_storage"; discovery and resolution: tools/layout/wf_storage.py,
exe round 37). Listings are /FA (/FAs reopens every #line source). Unit sees through top-level
`extern "C" {` blocks (three C++ units still hold one). Exe-only manifest keys:
  section_predeclaration  VC7's LTCG numbers a section name like a symbol where it is first seen
                          (tie_probe.py's mod-64 units): every .bss$ subsection is declared first by
                          a generated /GL module linked ahead of every unit (objects_first), whose
                          units are rounded to a multiple of 64, so placement moves no tie.
  object_align            {key: n}, the section alignment VC7 gives each object (its /O2 preferred
                          alignment, up to 8): storage_source computes the padding from where LINK
                          actually puts each contribution, so an object retail packed tighter moves
                          alone instead of shifting everything after it.
  prefix_zero_bytes       bytes ahead of the block (as for the UI DLL): the exe's initialised .data is
                          shorter than retail's; the audit's first_subsection_offset gives the value.
The full build saves the module-wide plan (<work>/storage/plan.json); CachedStorage reuses it for
incremental builds (exe_layout.py --only / --link, lane.py build <tag> a.c). Defining the placed
communals in the non-/GL storage module instead (as the CRT's) is not code-neutral (202 lost).
"""
import retail
import argparse
import bisect
import collections
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
UNIT = {"DB": 1, "DW": 2, "DD": 4, "DQ": 8, "DT": 10, "BYTE": 1, "WORD": 2, "DWORD": 4, "QWORD": 8, "TBYTE": 10}
LOCAL = re.compile(r"^\?(\w+)@\?([0-9A-P]+)@?\?\?(\w+)@@9@9$")
# a C++ function-local static (a COMDAT): ?str@?1??Func@Class@@<signature>@4<type>A, and its construction
# guard ?$S1@?1??Func@Class@@<signature>@4IA (exe round 48)
CXXLOCAL = re.compile(r"^\?(\$?\w+)@\?([0-9A-P]+)@?\?\?(\w+)@.*@4\w")
HIDE = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//[^\n]*|^\s*#[^\n]*', re.S | re.M)


def manifest_path(module):
    # exe_layout.py --manifest: the layout manifest's "storage_manifest" (the 1.1 exe manifest names
    # exe_storage_1.1.json); the DLLs always use <module>_storage.json
    if module == "exe" and os.environ.get("VC7_STORAGE_MANIFEST"):
        return Path(os.environ["VC7_STORAGE_MANIFEST"])
    return HERE / (module + "_storage.json")


def load_manifest(module):
    p = manifest_path(module)
    return json.loads(p.read_text()) if p.exists() else None


# ---------------------------------------------------------------- compiler listing

def parse_listing(text):
    """Zero-initialized objects of one unit: [dict(name, size, kind, segment)] in listing order.

    kind: global (defined public), static (file static), local (function-local static), common.
    """
    publics = set(re.findall(r"^PUBLIC\s+(\S+)", text, re.M))
    out, seg, cur = [], None, None
    for line in text.splitlines():
        m = re.match(r"^(\S+)\s+(SEGMENT|ENDS)\b", line)
        if m:
            seg = m[1] if m[2] == "SEGMENT" else None
            cur = None
            continue
        m = re.match(r"^COMM\s+(\S+?):(BYTE|WORD|DWORD|QWORD|TBYTE)(?::([0-9a-fA-F]+)H?)?\s*$", line)
        if m:
            out.append(dict(name=m[1], size=UNIT[m[2]] * (int(m[3], 16) if m[3] else 1), kind="common", segment=None))
            continue
        # _BSS: the default; bss / bss$x: `#pragma bss_seg(".bss")` / `(".bss$x")` (the exe's client block)
        if seg is None or not (seg in ("_BSS", "bss") or seg.startswith("bss$")):
            continue
        m = re.match(r"^(\S+)?\s+(DB|DW|DD|DQ|DT)\s+([0-9a-fA-F]+)(H?)\s+DUP\s*\(\?\)", line)
        if m:
            n = UNIT[m[2]] * int(m[3], 16 if m[4] else 10)
            if m[1]:
                name = m[1]
                lm = LOCAL.match(name)
                cxx = not lm and CXXLOCAL.match(name)
                kind = "local" if lm or cxx else ("global" if name in publics else "static")
                cur = dict(name=name, size=n, kind=kind, segment=seg)
                if cxx:
                    cur["wrap"] = True
                out.append(cur)
            elif cur is not None:
                cur["size"] += n
            continue
        if re.match(r"^\s+ALIGN\s+\d+", line) or not line.strip() or line.lstrip().startswith(";"):
            continue
        if re.match(r"^\S+\s+D[BWDQT]\s", line):
            raise RuntimeError("unexpected initialized line in a BSS segment: " + line)
    return out


def c_name(row):
    m = LOCAL.match(row["name"]) or CXXLOCAL.match(row["name"])
    if m:
        return m[1], m[3]
    # a C++ static data member, ?g_mFrameList@CFxBoltFrame@@2PAU1@A (r48), nested classes too (r139); access
    # 0/1/2 is private/protected/public. Its name is class-qualified (CFxScheduler::SScheduledEffect::gmMemMgr,
    # the scopes are mangled innermost first), so same-named members of different classes stay apart (r140)
    m = re.match(r"^\?(\w+)@((?:\w+@)+)@[012]", row["name"])
    if m:
        return "::".join(m[2].split("@")[-2::-1] + [m[1]]), None
    m = re.match(r"^\?(\w+)@@3", row["name"])   # C++ linkage data at file scope, ?scrAnimPub_treeRoot@@3GA (r132)
    if m:
        return m[1], None
    if not row["name"].startswith("_"):
        raise RuntimeError("undecorated storage symbol " + row["name"])
    return row["name"][1:], None


# ---------------------------------------------------------------- C declarations

def clean_text(source):
    clean = HIDE.sub(lambda m: "".join("\n" if c == "\n" else " " for c in m[0]), source)
    return re.sub(r"__declspec\s*\((?:[^()]|\([^()]*\))*\)", lambda m: " " * len(m[0]), clean)


def statement_end(clean, i):
    """Index of the ';' ending the statement starting at i (bracket-aware)."""
    depth = 0
    for k in range(i, len(clean)):
        c = clean[k]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth < 0:
                return None
        elif c == ";" and depth == 0:
            return k
    return None


def split_top(s, sep):
    out, depth, last = [], 0, 0
    for k, c in enumerate(s):
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == sep and depth == 0:
            out.append((last, k))
            last = k + 1
    out.append((last, len(s)))
    return out


def declarators(clean, a, b):
    """Parse the declaration clean[a:b] (b at ';'): (specifier_end, [(start, end, name, init_start)]).

    Positions are absolute. Returns None for anything that is not an object declaration
    (typedef, extern, function prototype, statement)."""
    stmt = clean[a:b]
    if re.match(r"\s*(typedef|extern|return)\b", stmt) or not stmt.strip():
        return None
    pieces = split_top(stmt, ",")
    result, spec_end = [], None
    for idx, (p, q) in enumerate(pieces):
        piece = stmt[p:q]
        init = None
        eq = [x for x in split_top(piece, "=")]
        if len(eq) > 1:
            init = p + eq[1][0] - 1
            decl = piece[:eq[0][1]]
        else:
            decl = piece
        # function pointer / pointer-to-array form: first top-level parenthesis holding '*'
        paren = re.search(r"\(\s*(?:__\w+\s+)*\*[\s*]*(?:const\s+)?([A-Za-z_]\w*)", decl)
        depth0 = None
        depth = 0
        for k, c in enumerate(decl):
            if c == "(" and depth == 0:
                depth0 = k
                break
            if c in "[{":
                depth += 1
            elif c in "]}":
                depth -= 1
        if depth0 is not None:
            if not paren or paren.start() != depth0:
                return None  # prototype or something else
            name, dstart = paren[1], depth0
        else:
            # strip trailing [..] groups, the name is the last identifier
            core = decl.rstrip()
            while core.endswith("]"):
                depth, k = 0, len(core) - 1
                while k >= 0:
                    if core[k] == "]":
                        depth += 1
                    elif core[k] == "[":
                        depth -= 1
                        if depth == 0:
                            break
                    k -= 1
                core = core[:k].rstrip()
            m = re.search(r"([A-Za-z_]\w*)$", core)
            if not m:
                return None
            name = m[1]
            dstart = m.start()
            if idx == 0:
                while dstart > 0 and decl[dstart - 1] in " \t\r\n*":
                    dstart -= 1
                while dstart < m.start() and decl[dstart] in " \t\r\n":
                    dstart += 1
        if idx == 0:
            spec = decl[:dstart]
            if not re.search(r"[A-Za-z_]", spec):
                return None
            if re.search(r"\b(if|while|for|switch|return|do|else|goto|case|sizeof)\b", spec) or "=" in spec:
                return None
            spec_end = a + p + dstart
            result.append((a + p + dstart, a + p + len(decl.rstrip()), name, None if init is None else a + init))
        else:
            off = len(decl) - len(decl.lstrip())
            result.append((a + p + off, a + p + len(decl.rstrip()), name, None if init is None else a + init))
    return spec_end, result


def top_level_statements(clean, functions):
    """(start, end) of file-scope statements outside function definitions."""
    spans = sorted((f[0], f[1]) for f in functions)
    out, i, fi = [], 0, 0
    n = len(clean)
    while i < n:
        while fi < len(spans) and spans[fi][1] <= i:
            fi += 1
        if fi < len(spans) and spans[fi][0] <= i < spans[fi][1]:
            i = spans[fi][1]
            continue
        while i < n and clean[i].isspace():
            i += 1
        if i >= n:
            break
        if fi < len(spans) and spans[fi][0] <= i < spans[fi][1]:
            continue
        e = statement_end(clean, i)
        if e is None:
            break
        if fi < len(spans) and e >= spans[fi][0]:
            i = spans[fi][1]
            continue
        out.append((i, e))
        i = e + 1
    return out


def local_statements(clean, body_start, body_end):
    out = []
    for m in re.finditer(r"\bstatic\b", clean[body_start:body_end]):
        k = body_start + m.start()
        j = k
        while j > body_start and clean[j - 1] not in ";{}":
            j -= 1
        while clean[j].isspace():
            j += 1
        e = statement_end(clean, j)
        if e is not None and e < body_end:
            out.append((j, e))
    return sorted(set(out))


def source_line(text, pos):
    """(file, line) of position pos in preprocessed text, from the preceding #line directive."""
    k = text.rfind("\n#line ", 0, pos)
    if k < 0:
        if not text.startswith("#line "):
            return None, None
        k = -1
    m = re.match(r'#line (\d+) "((?:\\.|[^"])*)"', text[k + 1:])
    if not m:
        return None, None
    line = int(m[1]) + text.count("\n", text.index("\n", k + 1) + 1, pos)
    return m[2].replace("\\\\", "\\"), line


# ---------------------------------------------------------------- per-unit rewrite

LINKAGE = re.compile(r'\bextern\s*"C(?:\+\+)?"\s*\{')   # also exe_layout's extern "C++" { } wrappers (r48)


def linkage_scan(source):
    """`source` with each top-level `extern "C" {` opener blanked and its brace and closing brace
    replaced by ';' (positions unchanged), so the declarations and definitions inside such a block
    (the exe's C++ units wrap their bodies in one) are seen at file scope (cf. exe_layout.c_linkage_blocks)."""
    openers = {m.end() - 1: m.start() for m in LINKAGE.finditer(source)}
    if not openers:
        return source
    clean = HIDE.sub(lambda m: "".join("\n" if c == "\n" else " " for c in m[0]), source)
    openers = {b: a for b, a in openers.items() if clean[a:a + 6] == "extern"}
    text, depth, stack = list(source), 0, 0
    for i, c in enumerate(clean):
        if c == "{":
            if depth == 0 and i in openers:
                stack += 1
                for k in range(openers[i], i):
                    text[k] = "\n" if source[k] == "\n" else " "
                text[i] = ";"
                continue
            depth += 1
        elif c == "}":
            if depth == 0 and stack:
                stack -= 1
                text[i] = ";"
                continue
            depth -= 1
    return "".join(text)


WRAP = "@wrap"   # Unit.rewrite plan marker: wrap the function (C++ function-local static, Storage.group_wrapped)
# a declarator ending in a class-qualified name: the qualifier and the name (Unit.find)
QUALIFIED = re.compile(r"(?<![\w:])((?:[A-Za-z_]\w*\s*::\s*)+)([A-Za-z_]\w*)\s*(?:\[[^\[\]]*\]\s*)*$")


def unit_plan(objects, obj):
    """{(name, scope): (section, hoisted name | WRAP | None)} of one unit's planned objects"""
    return {(o["name"], o["scope"]): (o["section"], WRAP if o.get("wrap") else o.get("hoisted")) for o in objects
            if o["obj"] == obj and o["section"]}


class Unit:
    def __init__(self, obj, source, split_functions):
        self.obj = obj
        self.source = source
        scan = linkage_scan(source)
        self.clean = clean_text(scan)
        self.functions = split_functions(scan)
        self.declaration_cache = {}

    def find(self, name, scope):
        """Declarations of a storage object: [(stmt_start, stmt_end, spec_end, pieces, index)]."""
        if scope not in self.declaration_cache:
            if scope is None:
                stmts = top_level_statements(self.clean, self.functions)
            else:
                stmts = []
                for a, e, n, b, st in self.functions:
                    if n == scope:
                        stmts += local_statements(self.clean, b + 1, e - 1)
            declarations = collections.defaultdict(list)
            for a, b in stmts:
                if scope is not None and not re.search(r"\bstatic\b", self.clean[a:b]):
                    continue
                parsed = declarators(self.clean, a, b)
                if parsed:
                    spec_end, pieces = parsed
                    for k, piece in enumerate(pieces):
                        # a static data member's definition (FxMemPool<CEffect> CEffect::gmMemMgr;) is known by
                        # its class-qualified name only, as c_name names it (r140)
                        q = QUALIFIED.search(self.clean[a:piece[1]])
                        known = re.sub(r"\s+", "", q[1]) + piece[2] if q and q[2] == piece[2] else piece[2]
                        declarations[known].append((a, b, spec_end, pieces, k))
            self.declaration_cache[scope] = declarations
        return self.declaration_cache[scope].get(name, [])

    def rewrite(self, plan):
        """plan: {(name, scope): (section, hoisted name or None)}. Returns the new source.

        File-scope objects are wrapped in place. A function-local static is hoisted to a file
        static named `hoisted` just before its function (a bss_seg pragma inside a function body
        changes VC7's LTCG register calling conventions of that unit), and the function's later
        references to it are renamed; member accesses (.name, ->name) are left alone."""
        stmts = {}  # (a, b) -> [spec_end, pieces, {index: (section, hoisted)}]
        wraps = {}  # function name -> section (C++ function-local statics, Storage.group_wrapped)
        for (name, scope), target in plan.items():
            if target[1] == WRAP:
                if wraps.setdefault(scope, target[0]) != target[0]:
                    raise RuntimeError("%s: %s's local statics planned in two subsections" % (self.obj, scope))
                continue
            hits = self.find(name, scope)
            if not hits:
                raise RuntimeError("%s: no definition found for %s%s" % (self.obj, name, " in " + scope if scope else ""))
            if scope is not None and len(hits) != 1:
                raise RuntimeError("%s: %d local statics named %s in %s" % (self.obj, len(hits), name, scope))
            for a, b, spec_end, pieces, k in hits:
                stmts.setdefault((a, b), [spec_end, pieces, {}])[2][k] = (target, scope)
        edits, hoists = [], collections.defaultdict(list)
        functions = {n: (fa, fe) for fa, fe, n, fb, st in self.functions}
        for (a, b), (spec_end, pieces, targets) in sorted(stmts.items()):
            if re.search(r"^\s*#", self.source[a:b], re.M):
                raise RuntimeError("%s: preprocessor line inside a storage declaration at %d" % (self.obj, a))
            spec = self.source[a:spec_end].strip()
            if len(pieces) > 1 and "{" in spec:
                raise RuntimeError("%s: cannot split a declaration with an inline type: %s" % (self.obj, spec[:80]))
            repl = []
            for k, (p, q, name, init) in enumerate(pieces):
                end = init if init is not None else q
                decl = self.source[p:end].rstrip()
                if k not in targets:
                    repl.append("\n%s %s;\n" % (spec, self.source[p:q].rstrip()))
                    continue
                (section, hoisted), scope = targets[k]
                if not hoisted:
                    repl.append('\n#pragma bss_seg(push, "%s")\n__declspec(align(1)) %s %s;\n#pragma bss_seg(pop)\n'
                                % (section, spec, decl))
                    continue
                m = re.search(r"\b" + re.escape(name) + r"\b", self.clean[p:end])
                decl = self.source[p:p + m.start()] + hoisted + self.source[p + m.end():end].rstrip()
                bare = re.sub(r"\bstatic\b\s*", "", spec).strip()
                fa, fe = functions[scope]
                hoists[fa].append('#pragma bss_seg(push, "%s")\n__declspec(align(1)) static %s %s;\n#pragma bss_seg(pop)\n'
                                  % (section, bare, decl))
                for r in re.finditer(r"\b" + re.escape(name) + r"\b", self.clean[b + 1:fe]):
                    at = b + 1 + r.start()
                    before = self.clean[a:at].rstrip()
                    if before.endswith(".") or before.endswith("->"):
                        continue
                    edits.append((at, at + len(name), hoisted))
            edits.append((a, b + 1, "".join(repl)))
        for fa, texts in hoists.items():
            edits.append((fa, fa, "\n" + "".join(texts)))
        for scope, section in wraps.items():
            spans = [(fa, fe) for fa, fe, n, fb, st in self.functions
                     if n == scope and re.search(r"\bstatic\b", self.clean[fb:fe])]
            if len(spans) != 1:
                raise RuntimeError("%s: %d definitions of %s with local statics" % (self.obj, len(spans), scope))
            fa, fe = spans[0]
            edits.append((fa, fa, '\n#pragma bss_seg(push, "%s")\n' % section))
            edits.append((fe, fe, '\n#pragma bss_seg(pop)\n'))
        edits.sort(key=lambda x: (x[0], x[1]))
        out, pos = [], 0
        for start, end, text in edits:
            if start < pos:
                raise RuntimeError("%s: overlapping storage edits at %d" % (self.obj, start))
            out.append(self.source[pos:start])
            out.append(text)
            pos = end
        out.append(self.source[pos:])
        rewritten = "".join(out)
        # VC7 uses a later extern redeclaration's active BSS segment even
        # when the definition already specified another segment. Definitions
        # already visible in this unit make these redeclarations redundant.
        globals_here = {name for name, scope in plan if scope is None}
        if globals_here:
            extern = re.compile(r"\bextern\s+[^;{}()]+;")
            # An earlier extern stays only where code ahead of the definition (e.g. a header's
            # inline member) uses the name; otherwise it goes too, as before (r47).
            placed = {}
            for name in globals_here:
                m = re.search(r"__declspec\(align\(1\)\)[^;]*\b" + re.escape(name) + r"\b", rewritten)
                placed[name] = m.start() if m else -1
            def remove_redeclaration(match):
                declaration = match[0][len("extern"):]
                parsed = declarators(declaration, 0, len(declaration) - 1)
                if parsed and len(parsed[1]) == 1 and parsed[1][0][2] in globals_here:
                    name = parsed[1][0][2]
                    at = placed.get(name, -1)
                    if match.start() > at or not re.search(r"\b%s\b" % re.escape(name), rewritten[match.end():at]):
                        return ""
                return match[0]
            rewritten = extern.sub(remove_redeclaration, rewritten)
        return rewritten


# ---------------------------------------------------------------- module-wide plan

class Storage:
    """Storage state for one layout build (dll_layout.Module)."""

    def __init__(self, module, sources, jobs, discover=False):
        import dll_layout
        self.m = module
        self.name = module.module
        self.work = module.work / "storage"
        self.work.mkdir(parents=True, exist_ok=True)
        self.sources = sources  # obj -> ordered source text
        self.split = dll_layout.split_functions
        self.manifest = None if discover else load_manifest(self.name)
        self.discover = discover
        self.listings = self.list_all(jobs)
        self.plan()
        # the module-wide plan, for incremental builds of this layout build (CachedStorage)
        (self.work / "plan.json").write_text(json.dumps(self.objects, indent=0))

    # -- listings
    def listing(self, f, obj):
        stem = obj[:-4]
        gen = self.work / (stem + ".c")
        gen.write_text(self.sources[obj])
        flags = [x for x in self.m.flags + self.m.file_flags(f) if x not in ("/GL", "/Zi")]
        asm = self.work / (stem + ".asm")
        self.m.run([self.m_tool("cl")] + flags + ["/FA", "/Fa" + str(asm), "/Fo" + str(self.work / obj), str(gen)],
                   self.work / (obj + ".listing.log"))
        return parse_listing(asm.read_text(errors="replace"))

    def check(self, jobs):
        """Compile every rewritten unit without /GL: each planned object must sit alone in its
        subsection, and no core zero-initialized object may remain in the shared .bss or common."""
        def one(fo):
            f, obj = fo
            stem = obj[:-4] + ".rewritten"
            gen = self.work / (stem + ".c")
            gen.write_text(self.rewrite(obj, self.sources[obj]))
            flags = [x for x in self.m.flags + self.m.file_flags(f) if x not in ("/GL", "/Zi")]
            asm = self.work / (stem + ".asm")
            self.m.run([self.m_tool("cl")] + flags + ["/FA", "/Fa" + str(asm), "/Fo" + str(self.work / (stem + ".obj")),
                        str(gen)], self.work / (stem + ".listing.log"))
            return obj, parse_listing(asm.read_text(errors="replace"))
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            after = dict(pool.map(one, self.m.objs))
        problems = []
        owned = {(o["obj"], "_" + o["hoisted"] if o.get("hoisted") else o["symbol"]): o for o in self.objects}
        for obj, rows in after.items():
            seen = collections.Counter(r["segment"] for r in rows if r["segment"])
            for r in rows:
                o = owned.get((obj, r["name"]))
                if r["kind"] == "common":
                    if r["name"] in self.by_key and self.by_key[r["name"]]["obj"] == obj:
                        problems.append("%s: %s still common" % (obj, r["name"]))
                    continue
                if o is None:
                    problems.append("%s: unplanned storage %s in %s" % (obj, r["name"], r["segment"]))
                elif "$" + r["segment"].split("$")[-1] != "$" + o["section"].split("$")[-1] or seen[r["segment"]] != o.get("group", 1):
                    problems.append("%s: %s in %s (planned %s, %d objects)" % (obj, r["name"], r["segment"], o["section"],
                                                                             seen[r["segment"]]))
                elif r["size"] != o["size"]:
                    problems.append("%s: %s size %d, was %d" % (obj, r["name"], r["size"], o["size"]))
            names = {r["name"] for r in rows}
            for (o_obj, sym), o in owned.items():
                if o_obj == obj and sym not in names:
                    problems.append("%s: %s disappeared" % (obj, sym))
        if problems:
            raise RuntimeError("storage rewrite check failed:\n  " + "\n  ".join(problems[:40]))
        print("%s: storage rewrite verified in %d units (%d objects)" % (self.name, len(after), len(self.objects)))

    def m_tool(self, n):
        import build as vc7
        return vc7.tool(n)

    def list_all(self, jobs):
        with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
            rows = list(pool.map(lambda fo: self.listing(*fo), self.m.objs))
        return {obj: r for (f, obj), r in zip(self.m.objs, rows)}

    def plan(self):
        """Assign every core zero-initialized object an owner unit and a key."""
        order = self.m.link_order()
        defined, common = {}, collections.defaultdict(list)
        strong_symbols = set()
        if self.name == "exe":
            # Placeholder communals can be satisfied by an initialized table
            # elsewhere (including the CRT). Making them real BSS definitions
            # would introduce duplicate strong symbols.
            for obj in order:
                listing = (self.work / (obj[:-4] + ".asm")).read_text(errors="replace")
                strong_symbols.update(re.findall(r"^PUBLIC\s+(\S+)", listing, re.M))
            import build as vc7
            cache = self.work / "crt_defined_data.json"
            if cache.exists():
                strong_symbols.update(json.loads(cache.read_text()))
            else:
                output = self.m.run([vc7.tool("dumpbin"), "/nologo", "/symbols", str(Path(vc7.TOOLCHAIN) / "lib/LIBCMT.LIB")],
                                    self.work / "crt_defined_data.log")
                symbols = sorted(set(re.findall(r"^[0-9A-F]+ [0-9A-F]+ SECT\d+\s+notype\s+External\s+\|\s+(\S+)", output, re.M)))
                cache.write_text(json.dumps(symbols))
                strong_symbols.update(symbols)
        self.objects = []  # dict(key, obj, symbol, name, scope, kind, size)
        for obj in order:
            for row in self.listings[obj]:
                name, scope = c_name(row)
                if row["kind"] == "common":
                    common[row["name"]].append((obj, row))
                    continue
                if row["kind"] == "global" and row["name"] in defined:
                    raise RuntimeError("storage %s defined in %s and %s" % (row["name"], defined[row["name"]], obj))
                if row["kind"] == "global":
                    defined[row["name"]] = obj
                key = row["name"] if row["kind"] == "global" else "%s:%s" % (obj[:-4], row["name"])
                self.objects.append(dict(key=key, obj=obj, symbol=row["name"], name=name, scope=scope,
                                         kind=row["kind"], size=row["size"], segment=row["segment"]))
                if row.get("wrap"):
                    self.objects[-1]["wrap"] = True
                    # a construction guard's number ($S7) follows the unit's front-end order: the key
                    # names the guard by its function only (one guard per function in VC7)
                    self.objects[-1]["key"] = re.sub(r":\?\$S\d+@", ":?$S@", key)
        for sym, rows in common.items():
            if sym in defined or sym in strong_symbols:
                continue
            # LINK resolves a communal to its largest declaration. Give
            # ownership to that declaration so emitting a real definition
            # preserves the original allocation size.
            obj, row = max(rows, key=lambda item: item[1]["size"])
            name, scope = c_name(row)
            if self.name == "exe" and name == "Source":
                # The placeholder is const-qualified. Turning its communal
                # into a definition moves it to CONST, so keep it communal;
                # discovery accounts for it with the other plain-BSS symbols.
                continue
            self.objects.append(dict(key=sym, obj=obj, symbol=sym, name=name, scope=None, kind="common",
                                     size=max(r["size"] for o, r in rows), segment=None,
                                     common_units=[o for o, r in rows]))
        self.by_key = {o["key"]: o for o in self.objects}
        used = collections.Counter()
        for o in self.objects:
            if o["kind"] == "local" and not o.get("wrap"):
                h = "%slocal_%s_%s" % (self.name, o["scope"], o["name"])
                used[(o["obj"], h)] += 1
                o["hoisted"] = h if used[(o["obj"], h)] == 1 else "%s_%d" % (h, used[(o["obj"], h)])
        if self.discover:
            for k, o in enumerate(self.objects):
                o["section"] = ".bss$Q%05d" % k
            self.group_wrapped()
        else:
            placed = {r["key"]: r for r in self.manifest["zero_storage"] if r.get("role") != "crt"}
            missing = [o["key"] for o in self.objects if o["key"] not in placed]
            # (Defining the placed communals in the non-/GL storage module instead, as the CRT's,
            # is not code-neutral: LTCG then treats them as foreign data, exe round 37 lost 202.)
            for k, o in enumerate(self.objects):
                r = placed.get(o["key"])
                o["section"] = ".bss$%08X" % int(r["address"], 16) if r else ".bss$Z%05d" % k
            self.group_wrapped()
            self.missing = missing
            self.stale = sorted(set(placed) - set(self.by_key))
            # an object whose size changed would move every later object: reported by verify()
            self.resized = [(o["key"], placed[o["key"]]["size"], o["size"]) for o in self.objects
                            if o["key"] in placed and placed[o["key"]]["size"] != o["size"]]

    def group_wrapped(self):
        """C++ function-local statics (exe round 48): a `static string str;` inside a C++ function is a
        COMDAT with a construction guard ($S<n>) and a compiler atexit destructor, so it cannot be hoisted
        to a file static like a C local (that would change when it is constructed). Its function is
        wrapped in the subsection instead (`#pragma bss_seg(push, ...)` before the definition, pop after
        it): VC7 then emits the object and its guard there, object first. Every wrapped object of one
        function shares the subsection of the lowest planned address (retail: the guard follows)."""
        groups = collections.defaultdict(list)
        for o in self.objects:
            if o.get("wrap"):
                groups[(o["obj"], o["scope"])].append(o)
        for members in groups.values():
            sections = sorted(o["section"] for o in members if o["section"])
            for o in members:
                o["section"] = sections[0] if sections else o["section"]
                o["group"] = len(members)

    # -- build hooks
    def rewrite(self, obj, source):
        assert source == self.sources[obj]
        plan = unit_plan(self.objects, obj)
        if not plan:
            return source
        return Unit(obj, source, self.split).rewrite(plan)

    def storage_source(self, plain_lead=True):
        """Padding and CRT communal definitions, ordered by retail address (plain_lead=False:
        without the "plain_bss_lead" bytes, which libraries_for_link links as an object)."""
        man = self.manifest
        prefix = self.name + "ZeroPad_%08X"
        src = ["/* generated by tools/layout/dll_storage.py: zero-initialized storage padding */\n"]
        if self.discover:
            return "".join(src) + "int %sZeroStorageDiscovery;\n" % self.name
        rows = sorted(man["zero_storage"], key=lambda r: int(r["address"], 16))
        cursor = int(man["bss_start"], 16)
        # Bytes to insert ahead of the storage block (cf. ui_layout.json prefix_zero_bytes). The
        # VC7_STORAGE_PREFIX override (hex) is a diagnostic: it compensates for a plain .data/.bss
        # of the wrong size so the storage block's own layout can be checked at retail offsets.
        lead = int(os.environ.get("VC7_STORAGE_PREFIX", "0"), 16) or man.get("prefix_zero_bytes", 0)
        if lead:
            src.append('#pragma bss_seg(".bss$00000000")\n__declspec(align(1)) unsigned char %sPrefix[0x%x];\n'
                       % (self.name + "ZeroStorage", lead))
        # Bytes retail has between the end of .data's initialized contributions and the CRT objects' plain
        # .bss (manifest "plain_bss_lead"; game: 0x10, the CRT .bss starts at 0x2006D180, not right after
        # adj_fdiv.obj's .data at 0x2006D170).  This object is linked ahead of the CRT members, so its
        # plain .bss contribution comes first.
        plain_lead = int(man.get("plain_bss_lead", "0"), 16) if plain_lead else 0
        if plain_lead:
            src.append('#pragma bss_seg(".bss")\n__declspec(align(1)) unsigned char %sPlainBssLead[0x%x];\n'
                       % (self.name + "ZeroStorage", plain_lead))
        # "object_align" (exe): {key: n}: the section alignment VC7 gives each object in its own
        # subsection (its /O2 preferred alignment, up to 8). Where retail packed an object tighter,
        # LINK moves it to the next multiple; the padding before the following objects is computed
        # from where LINK actually puts each contribution (`actual`), so only that object moves.
        aligns = man.get("object_align", {})
        actual = cursor
        for r in rows:
            a = int(r["address"], 16)
            if a < cursor:
                raise RuntimeError("overlapping storage at %s (%s)" % (r["address"], r["key"]))
            if a > actual:
                src.append('#pragma bss_seg(".bss$%08X")\n__declspec(align(1)) unsigned char %s[0x%x];\n'
                           % (cursor, prefix % cursor, a - actual))
                actual = a
            if r.get("role") == "crt":
                src.append('#pragma bss_seg(".bss$%08X")\n__declspec(align(1)) unsigned char %s[%d];\n'
                           % (a, r["source_name"], r["size"]))
            align = 1 if r.get("role") == "crt" else aligns.get(r["key"], 1)
            actual = -(-actual // align) * align + r["size"]
            cursor = a + r["size"]
        end = int(man["bss_end"], 16)
        if actual < end:
            src.append('#pragma bss_seg(".bss$%08X")\n__declspec(align(1)) unsigned char %s[0x%x];\n'
                       % (cursor, prefix % cursor, end - actual))
        src.append("#pragma bss_seg()\n")
        return "".join(src)

    def section_predeclaration_source(self):
        """Every placement subsection, declared (an unreferenced extern under its bss_seg) in one /GL
        module linked first.

        VC7's LTCG numbers a section name like a symbol (one unit, cf. tools/layout/tie_probe.py) where
        it is first seen; a subsection first seen in a unit would shift the numbers of every later
        unit's symbols and flip scheduling ties (exe round 37: storage placement alone lost
        PC_EvaluateTokens and Netchan_Process). Declared here first, the subsections cost nothing in
        the units, and this module's own units (3 for the module + one per section) are rounded up
        to a multiple of 64 with unused declarations, so placement shifts no symbol number mod 64.
        An unreferenced extern costs no unit and emits nothing."""
        sections = sorted({o["section"] for o in self.objects if o["section"]})
        phase = (-(3 + len(sections))) % 64
        nl = chr(10)
        src = ["/* generated by tools/layout/dll_storage.py: storage subsections numbered ahead of every unit */" + nl]
        for k, section in enumerate(sections):
            src.append('#pragma bss_seg("%s")%sextern char %sStorageSection%05d[];%s' % (section, nl, self.name, k, nl))
        for k in range(phase):
            src.append('#pragma bss_seg(".bss$~phase%02d")%sextern char %sStoragePhase%02d[];%s' % (k, nl, self.name, k, nl))
        src.append("#pragma bss_seg()" + nl)
        return "".join(src), len(sections), phase

    def objects_first(self):
        """objects linked ahead of every unit: the /GL section predeclaration module (storage manifest
        "section_predeclaration"), compiled with the module's /GL C flags"""
        if not (self.manifest or {}).get("section_predeclaration"):
            return []
        import build as vc7
        out = self.work / (self.name + "_storage_sections.obj")
        if isinstance(self, CachedStorage) and out.exists():
            return [str(out)]
        text, sections, phase = self.section_predeclaration_source()
        path = self.work / (self.name + "_storage_sections.c")
        path.write_text(text)
        flags = [x for x in self.m.flags if not x.startswith(("/Fo", "/Fd"))]
        self.m.run([vc7.tool("cl")] + flags + ["/Fo" + str(out), "/Fd" + str(out.with_suffix(".pdb")), str(path)],
                   self.work / "storage_sections.compile.log")
        print("%s storage: %d subsections predeclared + %d phase declarations (%d LTCG units)"
              % (self.name, sections, phase, 3 + sections + phase))
        return [str(out)]

    def objects_for_link(self, plain_lead=True):
        import build as vc7
        path = self.work / (self.name + "_zero_storage.c")
        path.write_text(self.storage_source(plain_lead))
        out = self.work / (self.name + "_zero_storage.obj")
        self.m.run([vc7.tool("cl"), "/nologo", "/c", "/TC", "/MT", "/Zl", "/O2", "/W1", "/Fo" + str(out), str(path)],
                   self.work / "zero_storage.compile.log")
        return [str(out)]

    def libraries_for_link(self):
        """The storage module as a library searched after LIBCMT (layout manifest "crt_mode":
        "library", cf. ui_layout.py). Nothing in the units references it (they define their own
        objects), so /INCLUDE of its first definition pulls it once LIBCMT is resolved; its CRT
        communal definitions then replace LIBCMT's communals without changing which LIBCMT
        member a reference loads. A discovery build links no storage module.
        The "plain_bss_lead" bytes must precede the CRT members' plain .bss, so they are a
        separate object (objects contribute ahead of every library member)."""
        import build as vc7
        if self.discover:
            return []
        out = Path(self.objects_for_link(plain_lead=False)[0])
        inputs = []
        lead = int(self.manifest.get("plain_bss_lead", "0"), 16)
        if lead:
            path = self.work / (self.name + "_plain_bss_lead.c")
            path.write_text('#pragma bss_seg(".bss")\n__declspec(align(1)) unsigned char %sPlainBssLead[0x%x];\n'
                            % (self.name + "ZeroStorage", lead))
            obj = path.with_suffix(".obj")
            self.m.run([vc7.tool("cl"), "/nologo", "/c", "/TC", "/MT", "/Zl", "/O2", "/W1", "/Fo" + str(obj), str(path)],
                       self.work / "plain_bss_lead.compile.log")
            inputs.append(str(obj))
        anchor = re.search(r"^__declspec\(align\(1\)\) unsigned char (\w+)\[", (self.work / (self.name + "_zero_storage.c")).read_text(), re.M)
        if anchor:
            lib = out.with_suffix(".lib")
            self.m.run([vc7.tool("lib"), "/nologo", "/out:" + str(lib), str(out)], self.work / "zero_storage.lib.log")
            inputs += ["/INCLUDE:_" + anchor[1], str(lib)]
        return inputs

    # -- verification
    def tree_sections(self, target):
        import pefile
        pe = pefile.PE(str(target), fast_load=True)
        base = pe.OPTIONAL_HEADER.ImageBase
        va = {i + 1: base + s.VirtualAddress for i, s in enumerate(pe.sections)}
        data = [s for s in pe.sections if s.Name.rstrip(b"\0") == b".data"][0]
        vsize = data.Misc_VirtualSize
        dva = base + data.VirtualAddress
        pe.close()
        secs, pubs = {}, []
        self.contributions = {}   # section -> every contribution (a wrapped function's object and guard)
        for line in open(target.with_suffix(".map"), errors="replace"):
            m = re.match(r"^ (000\d):([0-9a-f]+) ([0-9a-f]+)H (\S+)\s+DATA", line)
            if m:
                secs[m[4]] = (va[int(m[1])] + int(m[2], 16), int(m[3], 16))
                self.contributions.setdefault(m[4], []).append(secs[m[4]])
            m = re.match(r"^ (000\d):([0-9a-f]+)\s+(\S+)\s+([0-9a-f]{8}) (f)? ?(i)?\s+(\S+)\s*$", line)
            if m:
                pubs.append((int(m[4], 16), m[3], m[7]))
        return secs, pubs, (dva, vsize)

    def verify(self, target):
        """Audit every storage object's address against the manifest, absolute and .data-relative."""
        secs, pubs, (dva, vsize) = self.tree_sections(target)
        pubaddr = {n: a for a, n, o in pubs}
        man = {r["key"]: r for r in self.manifest["zero_storage"]} if self.manifest else {}
        rva = int(self.manifest["retail_data"]["start"], 16) if self.manifest else 0
        rows = []
        rank = {}
        for o in sorted((o for o in self.objects if o.get("group", 1) > 1),
                        key=lambda o: int(man.get(o["key"], {}).get("address", "0"), 16)):
            rank[o["key"]] = sum(1 for k in rank if self.by_key[k]["section"] == o["section"])
        for o in self.objects:
            s = secs.get(o["section"]) if o["section"] else (pubaddr.get(o["symbol"]), o["size"])
            if o["key"] in rank:   # a wrapped function's objects, in planned address order (object, guard)
                parts = self.contributions.get(o["section"], [])
                if len(parts) > rank[o["key"]] and len(parts) == o["group"]:
                    s = parts[rank[o["key"]]]
                elif parts:   # LINK's map lists the section's COMDATs as one contribution: consecutive, 4-aligned
                    below = [m for m in self.objects if m["key"] in rank and m["section"] == o["section"]
                             and rank[m["key"]] < rank[o["key"]]]
                    s = (parts[0][0] + sum(-(-m["size"] // 4) * 4 for m in below), o["size"])
                else:
                    s = None
            want = man.get(o["key"], {}).get("address")
            rows.append(dict(key=o["key"], kind=o["kind"], obj=o["obj"], size=o["size"], tree=s[0] if s else None,
                             retail=int(want, 16) if want else None, how=man.get(o["key"], {}).get("how")))
        crt = [r for r in man.values() if r.get("role") == "crt"]
        for r in crt:
            rows.append(dict(key=r["key"], kind="crt-common", obj=None, size=r["size"],
                             tree=pubaddr.get("_" + r["source_name"]), retail=int(r["address"], 16), how=r.get("how")))
        shifts = collections.Counter()
        for r in rows:
            r["ok"] = r["tree"] is not None and r["tree"] == r["retail"]
            r["offset_ok"] = r["tree"] is not None and r["retail"] is not None and r["tree"] - dva == r["retail"] - rva
            if r["tree"] is not None and r["retail"] is not None:
                shifts[(r["tree"] - dva) - (r["retail"] - rva)] += 1
            for k in ("tree", "retail"):
                r[k] = hex(r[k]) if r[k] is not None else None
        plain = secs.get(".bss")
        subs = [v for k, v in secs.items() if k.startswith(".bss$") and k != ".bss$00000000"]
        first = min(subs)[0] if subs else None
        retail_vsize = int(self.manifest["retail_data_vsize"], 16) if self.manifest else None
        bss_start = int(self.manifest["bss_start"], 16) if self.manifest else None
        summary = dict(
            objects=len(rows), at_retail_address=sum(r["ok"] for r in rows),
            at_retail_data_offset=sum(r["offset_ok"] for r in rows),
            core=len(self.objects), core_at_retail_address=sum(r["ok"] for r in rows if r["kind"] != "crt-common"),
            core_at_retail_data_offset=sum(r["offset_ok"] for r in rows if r["kind"] != "crt-common"),
            crt_commons=len(crt), crt_commons_at_retail_address=sum(r["ok"] for r in rows if r["kind"] == "crt-common"),
            data_offset_shifts={hex(k): v for k, v in shifts.most_common()},
            data_va=dict(tree=hex(dva), retail=hex(rva)),
            data_vsize=dict(tree=hex(vsize), retail=hex(retail_vsize) if retail_vsize else None),
            first_subsection_offset=dict(tree=hex(first - dva) if first else None,
                                         retail=hex(bss_start - rva) if bss_start else None),
            plain_bss=dict(tree_offset=hex(plain[0] - dva), length=hex(plain[1]),
                           tree_end_offset=hex(plain[0] + plain[1] - dva)) if plain else None,
            missing=getattr(self, "missing", []), stale=getattr(self, "stale", []), resized=getattr(self, "resized", []))
        out = self.m.work.parent / ("storage_audit_%s.json" % self.name)
        out.write_text(json.dumps(dict(summary=summary, objects=rows), indent=1) + "\n")
        print("%s storage: %d/%d objects at retail address, %d/%d at retail .data offset (core %d/%d, CRT commons %d/%d); "
              "offset shifts %s" % (self.name, summary["at_retail_address"], len(rows), summary["at_retail_data_offset"],
                                    len(rows), summary["core_at_retail_data_offset"], summary["core"],
                                    sum(r["offset_ok"] for r in rows if r["kind"] == "crt-common"), len(crt),
                                    summary["data_offset_shifts"]))
        print("  .data VirtualSize %s (retail %s); storage subsections begin at .data+%s (retail +%s); plain .bss %s"
              % (summary["data_vsize"]["tree"], summary["data_vsize"]["retail"], summary["first_subsection_offset"]["tree"],
                 summary["first_subsection_offset"]["retail"], summary["plain_bss"]))
        if summary["missing"]:
            print("  objects missing from the manifest (rerun --discover):", summary["missing"][:20])
        if summary["stale"]:
            print("  manifest objects no longer in the tree:", summary["stale"][:20])
        if summary["resized"]:
            print("  objects whose size changed (key, manifest, tree; rerun --discover):", summary["resized"][:20])
        return summary


class CachedStorage(Storage):
    """Placement for an incremental layout build (exe_layout.py --only / --link): the module-wide
    plan (owner unit, subsection and hoisted name of every object) the last full build saved in
    <work>/storage/plan.json. A recompiled unit's planned objects are rewritten as in the full build;
    an object the unit no longer defines is skipped, and a new one stays in the plain .bss."""

    def __init__(self, module):
        import dll_layout
        self.m = module
        self.name = module.module
        self.work = module.work / "storage"
        self.split = dll_layout.split_functions
        self.manifest = load_manifest(self.name)
        self.discover = False
        path = self.work / "plan.json"
        if not path.exists():
            raise RuntimeError("no storage plan %s: storage placement needs a full build first" % path)
        self.objects = json.loads(path.read_text())
        for o in self.objects:   # a plan saved before r140 names a static data member unqualified
            o["name"], o["scope"] = c_name(dict(name=o["symbol"]))
        self.by_key = {o["key"]: o for o in self.objects}
        self.sources = {}

    def rewrite(self, obj, source):
        plan = unit_plan(self.objects, obj)
        if not plan:
            return source
        unit = Unit(obj, source, self.split)
        zero = re.compile(r"=\s*(?:0[xX]0+|0+|0?\.0*f?|\(\s*\(\s*void\s*\*\s*\)\s*0\s*\)|\{\s*0?\s*\})\s*$")

        def zero_initialized(name, scope):
            if plan[(name, scope)][1] == WRAP:
                return any(n == scope for a, e, n, b, st in unit.functions)
            # the full build planned only zero-initialised objects (listing BSS); a definition that
            # has gained a real initializer since (Unit.rewrite would drop it) is no longer storage
            hits = unit.find(name, scope)
            for a, b, spec_end, pieces, k in hits:
                init = pieces[k][3]
                if init is None:
                    continue
                text = unit.clean[init:b]
                text = text[:split_top(text, ",")[0][1]].strip()
                if not zero.match(text):
                    return False
            return bool(hits)
        keep = {k: v for k, v in plan.items() if zero_initialized(*k)}
        for name, scope in sorted(set(plan) - set(keep), key=str):
            print("%s storage: %s%s no longer a zero-initialised definition in %s (not placed)"
                  % (self.name, name, " in " + scope if scope else "", obj))
        return unit.rewrite(keep) if keep else source


# ---------------------------------------------------------------- hook entry points (dll_layout.py)

def prepare(module, texts, jobs):
    """Called by dll_layout.Module.build with the preprocessed texts. None when no manifest."""
    if os.environ.get("VC7_STORAGE") == "0":
        return None  # storage placement disabled (comparison builds)
    if load_manifest(module.module) is None and not os.environ.get("VC7_STORAGE_DISCOVER"):
        return None
    sources = {}
    for f, obj in module.objs:
        sources[obj] = module.ordered_source(obj, texts[obj], f)[0]
    st = Storage(module, sources, jobs, discover=bool(os.environ.get("VC7_STORAGE_DISCOVER")))
    if st.discover:
        st.check(jobs)
    return st


# ---------------------------------------------------------------- discovery

def crt_common_sizes(module):
    """Communal variables declared by LIBCMT members: {decorated name: size}."""
    import build as vc7
    cache = module.work / "storage" / "libcmt_commons.json"
    if cache.exists():
        return json.loads(cache.read_text())
    r = subprocess.run([vc7.tool("dumpbin"), "/nologo", "/symbols", str(Path(vc7.TOOLCHAIN) / "lib" / "LIBCMT.LIB")], env=vc7.env(),
                       capture_output=True, text=True, errors="replace")
    sizes = {}
    for line in r.stdout.splitlines():
        m = re.match(r"^[0-9A-F]{3,} ([0-9A-F]{8}) UNDEF\s+notype\s+External\s+\|\s+(\S+)", line)
        if m and int(m[1], 16):
            sizes[m[2]] = max(sizes.get(m[2], 0), int(m[1], 16))
    cache.write_text(json.dumps(sizes, indent=1))
    return sizes


def retail_votes(name, target, intervals):
    """Consensus retail address per interval key from identical-shape code pairs (cf. datamap.py)."""
    import bytediff as bd
    bd.TAG = os.environ["VC7_TAG"]
    bd.CACHE = str((Path(target).parent if name == "exe" else Path(target).parent.parent) / "cache")
    bd.CFG[name] = (bd.CFG[name][0], str(target), str(Path(target).with_suffix(".map")))
    ctx, res = bd.run(name)
    rs, ts = ctx.rs, ctx.ts
    # Resynchronized instructions are outside the primary disassembly index.
    # Index them once, preserving the previous first-hit selection order.
    resynced = {}
    for side in (rs, ts):
        index = {}
        for body in side.resync.values():
            for ea, instruction in body:
                index.setdefault(ea, instruction)
        resynced[id(side)] = index

    def data_refs(side, eas):
        out = []
        for ea in eas:
            i = bisect.bisect_left(side.addrs, ea)
            if i < len(side.addrs) and side.addrs[i] == ea:
                b, mn, ops = side.ins[i]
            else:
                hit = resynced[id(side)].get(ea)
                if hit is None:
                    out.append(())
                    continue
                b, mn, ops = hit
            vals = []
            for mm in bd.HEX.finditer(ops):
                v = int(mm.group(1) or mm.group(2), 16)
                if side.lo <= v < side.hi and not side.is_code(v):
                    vals.append(v)
            out.append(tuple(vals))
        return out

    intervals = sorted(intervals)
    starts = [iv[0] for iv in intervals]

    def locate(ta):
        i = bisect.bisect_right(starts, ta) - 1
        if i < 0:
            return None
        s, size, key = intervals[i]
        return (s, key) if ta < s + max(size, 1) else None

    import difflib
    votes = collections.defaultdict(collections.Counter)
    near = collections.defaultdict(collections.Counter)
    anchors = set()
    for p, r in zip(ctx.pairs, res):
        (rt, _, reas), (tt, _, teas) = ctx.toks(p)
        if not bd.same_shape(rt, tt):
            # A function that does not match yet still has runs of instructions that are byte-identical
            # apart from addresses; their data operands are weaker evidence ("near").
            def key(t):
                return t[0], tuple(x[0] for x in t[1])
            sm = difflib.SequenceMatcher(None, [key(t) for t in rt], [key(t) for t in tt], autojunk=False)
            for i, j, n in sm.get_matching_blocks():
                if n < 4:
                    continue
                for a, b in zip(data_refs(rs, reas[i:i + n]), data_refs(ts, teas[j:j + n])):
                    if len(a) == len(b):
                        for ra, ta in zip(a, b):
                            hit = locate(ta)
                            if hit:
                                near[hit[1]][ra - (ta - hit[0])] += 1
            continue
        for a, b in zip(data_refs(rs, reas), data_refs(ts, teas)):
            if len(a) != len(b):
                continue
            for ra, ta in zip(a, b):
                hit = locate(ta)
                if hit:
                    votes[hit[1]][ra - (ta - hit[0])] += 1
                else:
                    anchors.add((ra, ta))
    # Initialized tables holding storage addresses (e.g. cvar tables): from each code anchor
    # into initialized data, walk forward while retail and tree bytes agree (relocated dwords
    # masked); each pair of relocated pointers there is a (retail, tree) reference.
    data_votes = collections.defaultdict(collections.Counter)
    images = [image_view(ROOT_PATH / bd.CFG[name][0]), image_view(Path(target))]
    seen = set()
    for ra, ta in sorted(anchors):
        (rimg, rrel, rinit), (timg, trel, tinit) = images
        if not (tinit(ta) and rinit(ra)):
            continue
        k = 0
        while k < 0x20000 and tinit(ta + k) and rinit(ra + k):
            if (ta + k, ra - ta) in seen:
                break
            seen.add((ta + k, ra - ta))
            if (ta + k) in trel or (ra + k) in rrel:
                if not ((ta + k) in trel and (ra + k) in rrel):
                    break
                tv, rv = timg(ta + k, 4), rimg(ra + k, 4)
                hit = locate(tv)
                if hit:
                    data_votes[hit[1]][rv - (tv - hit[0])] += 1
                k += 4
                continue
            if timg(ta + k, 1) != rimg(ra + k, 1):
                break
            k += 1
    return votes, data_votes, near, res


ROOT_PATH = HERE.parent.parent


def image_view(path):
    """(read(va, n) -> int, relocated VAs, is_initialized(va)) of a PE image."""
    import pefile
    pe = pefile.PE(str(path))
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    rel = set()
    for blk in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", []):
        for e in blk.entries:
            if e.type == 3:
                rel.add(base + e.rva)
    ranges = [(base + s.VirtualAddress, base + s.VirtualAddress + min(s.SizeOfRawData, s.Misc_VirtualSize))
              for s in pe.sections if s.Name.rstrip(b"\0") in (b".rdata", b".data")]

    def read(va, n):
        return int.from_bytes(img[va - base:va - base + n], "little")

    def init(va):
        return any(lo <= va < hi for lo, hi in ranges)
    return read, rel, init


def discover(name, jobs):
    import dll_layout
    import pefile
    os.environ["VC7_STORAGE_DISCOVER"] = "1"
    m = dll_layout.Module(name)
    target = m.build(jobs)
    st = m.storage
    secs, pubs, _ = st.tree_sections(target)
    retail_path = Path(dll_layout.ROOT) / retail.DIR / Path(m.target).name
    pe = pefile.PE(str(retail_path), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    data = [s for s in pe.sections if s.Name.rstrip(b"\0") == b".data"][0]
    r_lo, r_end = base + data.VirtualAddress, base + data.VirtualAddress + data.Misc_VirtualSize
    r_init = base + data.VirtualAddress + data.SizeOfRawData
    pe.close()
    commons = crt_common_sizes(m)
    # intervals: every core object (its subsection), every other data symbol up to the next
    intervals, info = [], {}
    sub = set()
    group_size = collections.Counter()
    for o in st.objects:
        if o.get("group", 1) > 1:
            group_size[o["section"]] += -(-o["size"] // 4) * 4
    for o in st.objects:
        a, ln = secs[o["section"]]
        if o.get("group", 1) > 1 and ln == group_size[o["section"]]:
            # a wrapped C++ function's statics (object and construction guard) share one subsection
            pass
        elif ln != o["size"]:
            # These declared arrays receive 32 tail bytes in VC7's /FAs
            # common allocation. Their isolated /GL subsections use the
            # declared size. Validate both extents; all other differences fail.
            declared_arrays = {
                "_cin_qStatus": 2 * 32768 * 4, "_tr_lightVisCache": 2097152,
                "_clc_reliableCommands": 65536, "_cin_file": 65536,
                "_cin_vq4": 131072, "_cin_vq8": 524288,
                "_scrVarNodes": 65536 * 12, "_shaderTextHashTable": 8192 * 4,
                "_cl_entityBaselinesStorage": 245760,
            }
            declared = declared_arrays.get(o["key"])
            if name == "exe" and o["kind"] == "common" and o["size"] == ln + 32:
                declared = ln   # every large exe communal shows the 32 listing bytes, not only the ones named above
            if name == "exe" and declared == ln and o["size"] == declared + 32:
                print("exe: %s listing padding: %d -> %d linked bytes" % (o["key"], o["size"], ln))
                o["listing_size"] = o["size"]
                o["size"] = ln
            else:
                raise RuntimeError("%s: subsection %s holds %d bytes, listing says %d" % (o["key"], o["section"], ln, o["size"]))
        if o.get("group", 1) > 1:
            # object first, then its construction guard ($S), each 4-aligned (Storage.verify)
            members = sorted((m for m in st.objects if m["section"] == o["section"]), key=lambda m: "$S" in m["key"])
            a += sum(-(-m["size"] // 4) * 4 for m in members[:members.index(o)])
            o["group_offset"] = a - secs[o["section"]][0]
        intervals.append((a, o["size"], o["key"]))
        sub.add(a)
    plain = secs[".bss"]
    syms = sorted((a, n, ob) for a, n, ob in pubs if plain[0] <= a < plain[0] + plain[1])
    crt, data_only, near_only = [], set(), set()
    for k, (a, n, ob) in enumerate(syms):
        nxt = syms[k + 1][0] if k + 1 < len(syms) else plain[0] + plain[1]
        size = commons.get(n, nxt - a) if ob == "<common>" else nxt - a
        key = "crt:" + n
        intervals.append((a, size, key))
        crt.append(dict(key=key, symbol=n, name=n[1:], obj=ob, tree=a, size=size, common=ob == "<common>"))
    votes, data_votes, near, res = retail_votes(name, target, intervals)
    for key, c in data_votes.items():
        if key not in votes:
            votes[key] = c
            data_only.add(key)
    for key, c in near.items():
        if key not in votes:
            votes[key] = c
            near_only.add(key)

    def best(key):
        c = votes.get(key)
        if not c:
            return None, 0, 0
        ra, n = c.most_common(1)[0]
        return ra, n, sum(c.values()) - n

    alts = {k: [(hex(a), n) for a, n in c.most_common(4)] for k, c in votes.items()}

    rows = []
    for o in st.objects:
        ra, n, against = best(o["key"])
        row = dict(key=o["key"], symbol=o["symbol"], source_name=o["name"], scope=o["scope"], kind=o["kind"],
                   obj=o["obj"], size=o["size"], tree=hex(secs[o["section"]][0] + o.get("group_offset", 0)),
                   address=hex(ra) if ra is not None else None,
                   how=None if ra is None else "data" if o["key"] in data_only else "near" if o["key"] in near_only else "code",
                   votes=n, conflicting_votes=against, candidates=alts.get(o["key"], []))
        rows.append(row)
    crt_rows = []
    for c in crt:
        ra, n, against = best(c["key"])
        crt_rows.append(dict(key=c["key"], symbol=c["symbol"], name=c["name"], obj=c["obj"], size=c["size"],
                             common=c["common"], tree=hex(c["tree"]), address=hex(ra) if ra is not None else None,
                             how=None if ra is None else "data" if c["key"] in data_only else "near" if c["key"] in near_only else "code",
                             votes=n, conflicting_votes=against))
    return dict(m=m, st=st, rows=rows, crt=crt_rows, retail=(r_lo, r_init, r_end), target=target, sources=st.sources)


def comment_address(st, o, lo, hi, unit=None):
    """Retail address written in the comment of the object's source declaration, if any."""
    if unit is None:
        unit = Unit(o["obj"], st.sources[o["obj"]], st.split)
    for a, b, spec_end, pieces, k in unit.find(o["name"], o["scope"]):
        path, line = source_line(unit.source, pieces[k][0])
        if not path or not os.path.exists(path):
            continue
        try:
            text = open(path, errors="replace").read().splitlines()[line - 1]
        except IndexError:
            continue
        found = [int(x, 16) for x in re.findall(r"\b0x([0-9A-Fa-f]{8})\b", text.split("/*", 1)[-1] if "/*" in text
                                                    else text.split("//", 1)[-1] if "//" in text else "")]
        found = [x for x in found if lo <= x < hi]
        if len(found) == len(pieces):
            return found[k]
        if len(pieces) == 1 and found:
            return found[0]
    return None


def resolve(d, net_votes=False):
    """Assign every object a retail address: code/data votes, source comments, then gaps.

    net_votes (exe): place objects by their net vote count (votes minus conflicting votes), so a
    big object with a few stray conflicting votes (the exe's client block `cl`) is not displaced by
    a tiny tree-only object overlapping it."""
    st, (r_lo, r_init, r_end) = d["st"], d["retail"]
    rows = d["rows"]
    crt_rows = [c for c in d["crt"] if c["common"] and not c["symbol"].endswith("ZeroStorageDiscovery")]
    for c in crt_rows:
        c.update(role="crt", source_name=c["name"], scope=None, kind="crt-common")
    by_key = {o["key"]: o for o in st.objects}
    # Addresses earlier discoveries took from source comments.  The source no longer carries
    # retail addresses in comments (comment cleanup, 2026-10-18), so fall back to the manifest.
    previous = load_manifest(getattr(d["m"], "module", "")) or {}
    previous_comment = {e["key"]: int(e["address"], 16) for e in previous.get("objects", previous.get("zero_storage", []))
                        if isinstance(e, dict) and e.get("how") == "comment" and e.get("address")}
    units = {}
    for r in rows:
        obj = by_key[r["key"]]["obj"]
        if obj not in units:
            units[obj] = Unit(obj, st.sources[obj], st.split)
        r["comment"] = comment_address(st, by_key[r["key"]], r_lo, r_end, units[obj])
        if r["comment"] is None:
            r["comment"] = previous_comment.get(r["key"])
    placed, notes = [], []

    def free(a, size):
        if not (r_lo <= a and a + size <= r_end):
            return False
        return all(a + size <= s or e <= a for s, e, k in placed)

    everything = rows + crt_rows
    voted = [r for r in everything if r["address"]]
    if net_votes:
        voted.sort(key=lambda r: (r["how"] != "code", -(r["votes"] - r.get("conflicting_votes", 0))))
    else:
        voted.sort(key=lambda r: (r.get("conflicting_votes", 0) > 0, r["how"] != "code", -r["votes"]))
    for r in voted:
        cands = [int(a, 16) for a, n in r.get("candidates", [])] or [int(r["address"], 16)]
        c = r.get("comment")
        if c is not None and c in cands and free(c, r["size"]):
            choice = c
        else:
            choice = next((a for a in cands if free(a, r["size"])), None)
        if choice is None:
            notes.append("%s: every voted address overlaps another object %s" % (r["key"], r.get("candidates")))
            r.update(address=None, how=None)
            continue
        if c is not None and c != choice:
            notes.append("%s: source comment says %s, identical code says %s" % (r["key"], hex(c), hex(choice)))
        if choice != int(r["address"], 16):
            notes.append("%s: tie/overlap resolved to %s (votes %s)" % (r["key"], hex(choice), r.get("candidates")))
        r["address"] = hex(choice)
        placed.append((choice, choice + r["size"], r["key"]))
    for r in everything:
        if r["address"] is None and r.get("comment") is not None and free(r["comment"], r["size"]):
            r.update(address=hex(r["comment"]), how="comment")
            placed.append((r["comment"], r["comment"] + r["size"], r["key"]))
    # gaps between the placed objects, between the object's placed neighbours in tree order
    left = [r for r in everything if r["address"] is None]
    left.sort(key=lambda r: int(r["tree"], 16))
    for r in left:
        align = 4 if r["size"] >= 4 else 1
        group = crt_rows if r in crt_rows else rows
        tree = int(r["tree"], 16)
        before = [x for x in group if x["address"] and int(x["tree"], 16) < tree]
        after = [x for x in group if x["address"] and int(x["tree"], 16) > tree]
        # The nearest tree neighbour is invariant while selecting its
        # retail boundary. Compute it once rather than rescanning the
        # whole group for every candidate.
        nearest_before = max((int(x["tree"], 16) for x in before), default=None)
        nearest_after = min((int(x["tree"], 16) for x in after), default=None)
        lo_b = max((int(x["address"], 16) + x["size"] for x in before
                    if int(x["tree"], 16) == nearest_before), default=r_lo)
        hi_b = min((int(x["address"], 16) for x in after
                    if int(x["tree"], 16) == nearest_after), default=r_end)
        spans = sorted(placed)
        options = []
        for (s0, e0, k0), (s1, e1, k1) in zip(spans, spans[1:]):
            a = (e0 + align - 1) // align * align
            if a + r["size"] <= s1 and s1 - e0 < r["size"] + 32:
                options.append(a)
        inside = [a for a in options if lo_b <= a and a + r["size"] <= hi_b]
        pick = inside or options
        if pick:
            # nearest to the placed tree-order neighbour
            a = pick[0] if before or not after else pick[-1]
            r.update(address=hex(a), how="gap" if len(pick) == 1 and inside else "gap-ambiguous")
            placed.append((a, a + r["size"], r["key"]))
        else:
            r.update(how="unresolved")
    return rows, crt_rows, notes


def write_manifest(name, d):
    rows, crt_rows, notes = resolve(d)
    r_lo, r_init, r_end = d["retail"]
    allrows = [r for r in rows + crt_rows if r["address"]]
    start = min(int(r["address"], 16) for r in allrows)
    keep = ("key", "symbol", "source_name", "scope", "kind", "obj", "address", "size", "how", "votes",
            "conflicting_votes", "comment", "role")
    out_rows = []
    for r in sorted(allrows, key=lambda r: int(r["address"], 16)):
        x = {k: r.get(k) for k in keep if r.get(k) is not None or k in ("scope",)}
        if x.get("comment") is not None:
            x["comment"] = hex(x["comment"])
        out_rows.append(x)
    unresolved = [dict(key=r["key"], size=r["size"], obj=r.get("obj")) for r in rows + crt_rows if not r["address"]]
    gaps, cursor = [], start
    for r in out_rows:
        a = int(r["address"], 16)
        if a > cursor:
            gaps.append([hex(cursor), a - cursor])
        cursor = max(cursor, a + r["size"])
    if r_end > cursor:
        gaps.append([hex(cursor), r_end - cursor])
    crt_bss = [dict(symbol=c["symbol"], obj=c["obj"], retail=c["address"], tree_size=c["size"], how=c["how"])
               for c in d["crt"] if not c["common"]]
    man = dict(description="Zero-initialized storage of the retail %s DLL: every core object and CRT communal variable "
                           "at its recovered retail address (tools/layout/dll_storage.py --discover). bss_start is where "
                           "the plain .bss (CRT objects' own storage) must end; bss_end is retail .data's end." % name,
               retail_data=dict(start=hex(r_lo), initialized_end=hex(r_init), end=hex(r_end)),
               retail_data_vsize=hex(r_end - r_lo), bss_start=hex(start), bss_end=hex(r_end),
               zero_storage=out_rows, unresolved=unresolved, notes=notes, gaps=gaps, crt_plain_bss=crt_bss)
    old = load_manifest(name)
    if old and old.get("plain_bss_lead"):  # hand-set (see storage_source); discovery keeps it
        man["plain_bss_lead"] = old["plain_bss_lead"]
    manifest_path(name).write_text(json.dumps(man, indent=1) + "\n")
    hows = collections.Counter(r["how"] for r in out_rows if r.get("role") != "crt")
    chows = collections.Counter(r["how"] for r in out_rows if r.get("role") == "crt")
    print("%s: %d core objects (%s), %d CRT commons (%s); unresolved %d; gaps %d bytes in %d runs; start %s end %s"
          % (name, sum(hows.values()), dict(hows), sum(chows.values()), dict(chows), len(unresolved),
             sum(g[1] for g in gaps), len(gaps), hex(start), hex(r_end)))
    for n in notes:
        print("  note:", n)
    for u in unresolved:
        print("  unresolved:", u)
    print("->", manifest_path(name))
    return man


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("module", choices=["game", "cgame"])
    ap.add_argument("--discover", action="store_true", help="rebuild the manifest from a discovery build")
    ap.add_argument("--audit", action="store_true", help="audit the current layout build (build/$VC7_TAG)")
    ap.add_argument("--jobs", type=int, default=6)
    a = ap.parse_args()
    if a.discover:
        os.environ["VC7_TAG"] = os.environ.get("VC7_STORAGE_TAG", "vc7_%s_storage_discover" % a.module)
        sys.path.insert(0, str(HERE))
        write_manifest(a.module, discover(a.module, a.jobs))
    elif a.audit:
        os.environ.setdefault("VC7_TAG", "vc7_%s_layout" % a.module)
        sys.path.insert(0, str(HERE))
        import dll_layout
        m = dll_layout.Module(a.module)
        st = prepare(m, m.preprocess_all(a.jobs), a.jobs)
        if st is None:
            sys.exit("no manifest: run --discover first")
        st.verify(dll_layout.OUT / m.target)
    else:
        ap.error("use --discover or --audit (dll_layout.py applies the manifest and audits its build)")


if __name__ == "__main__":
    try:
        main()
    except RuntimeError as error:
        sys.exit(str(error))

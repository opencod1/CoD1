"""Build the tree with Visual C++ .NET 2002 (cl 13.00.9466, link 7.00.9466), the retail compiler.

premake has no VS 2002 action and MSBuild cannot drive VC7, so this calls cl/link directly. The
file lists and per-project defines/link options come from the premake-generated src/*/*.vcxproj
(Release|Win32), so the two builds never drift apart. Run generate.bat first if they are stale.

usage: python tools/layout/build.py [--keep-going] [--jobs N] [--only a.c,b.c] [--no-link] [proj ...]
  proj: game_mp cgame_mp ui_mp CodMP CodSP game cgame ui (default: game_mp cgame_mp ui_mp CodMP)

Toolchain: tools/vc7/{bin,include,lib,PlatformSDK} (git-ignored; see tools/vc7/README.md).
Output:    build/vc7/<proj>/ (objs, logs) and build/vc7/{CodMP.exe, CodSP.exe, main/*.dll}.
           CodMP also links build/vc7/implib/libwww.lib (project libwww, see libwww() below).
"""
import argparse, concurrent.futures as cf, json, os, re, subprocess, sys, xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
# the compiler: tools/vc7/{bin,include,lib,PlatformSDK} (tools/vc7/README.md)
TOOLCHAIN = os.path.join(ROOT, "tools", "vc7")
SRC = os.path.join(ROOT, "src")
OUT = os.path.join(ROOT, "build", os.environ.get("VC7_TAG", "vc7"))
NS = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
REL = "'$(Configuration)|$(Platform)'=='Release|Win32'"

# Retail build, from the images' Rich headers and code:
# /O2, whole-program optimisation (/GL + /LTCG), /GS cookies, static CRT, x87 only, /Zi + /DEBUG.
CFLAGS = ["/nologo", "/c", "/O2", "/GL", "/GS", "/MT", "/Zi", "/W1", "/TC"]
# VC7 accepts neither these modern-only defines' meaning nor needs them; they are harmless no-ops.
DROP_DEFS = {"_CRT_SECURE_NO_WARNINGS", "_CRT_NONSTDC_NO_DEPRECATE", "_WINSOCK_DEPRECATED_NO_WARNINGS"}
# link 7.0 does not know these (ASLR/DEP arrived later; its images have DllCharacteristics 0 anyway).
DROP_LINK = re.compile(r"^/(DYNAMICBASE|NXCOMPAT)(:NO)?$|^/OPT:(REF|NOICF)$", re.I)

# Per-project and per-file settings found by flag discovery (tools/layout/bytediff.py as the oracle):
# the retail ui project inlines only explicit __inline functions (/Ob1): 311 -> 465 identical functions.
PROJECT_FLAGS = {"ui_mp": ["/Ob1"], "game": ["/TP"]}
# (project or "*", source path suffix) -> extra flags for that one translation unit
# com_math.c (retail q_math.c) was built with /Op (improve float consistency) in every module:
# identical functions game 599->613, cgame 724->738, ui 465->470, exe 2358->2371.
FILE_FLAGS = [("*", "universal/com_math.c", ["/Op"])]
# The exe's C++ units: one /TP /GX (= /EHsc), as a project setting (exe round 132). Whether a callee may throw is read from
# its definition at LTCG: a C-linkage function defined under /GX counts as nothrow, a C++-linkage one only when it proves
# nothrow. With the units' real linkage (only what C units reach has C linkage) no unit needs another /EH flag.
CPP_UNITS = [
    "EffectsCore/FxArchive.cpp",
    "EffectsCore/FxMemMgr.cpp",
    "EffectsCore/FxPrimitives.cpp",
    "EffectsCore/FxScheduler.cpp",
    "EffectsCore/FxSystem.cpp",
    "EffectsCore/FxTemplate.cpp",
    "EffectsCore/FxUtil.cpp",
    "EffectsCore/Fxexport.cpp",
    "EffectsCore/GenericParser2.cpp",
    "pb/pbcl.cpp",
    "pb/pbmd5.cpp",
    "pb/pbsv.cpp",
    "script/scr_animtree.cpp",
    "script/scr_compiler.cpp",
    "script/scr_main.cpp",
    "script/scr_memorytree.cpp",
    "script/scr_opcode.cpp",
    "script/scr_parser.cpp",
    "script/scr_parsetree.cpp",
    "script/scr_stringlist.cpp",
    "script/scr_tempmemory.cpp",
    "script/scr_variable.cpp",
    "script/scr_vm.cpp",
    "stringed/stringed_hooks.cpp",
    "stringed/stringed_ingame.cpp",
    "stringed/stringed_interface.cpp",
    "xanim/dobj.cpp",
    "xanim/xanim.cpp",
    "xanim/xmodel.cpp",
]
FILE_FLAGS += [(proj, unit, ["/TP", "/GX"]) for proj in ("CodMP", "CodSP") for unit in CPP_UNITS]
# CodSP's camera path library (src/splines; CodMP links only the universal/splines placeholders)
SP_CPP_UNITS = ["splines/math_angles.cpp", "splines/math_matrix.cpp", "splines/math_quaternion.cpp",
                "splines/math_vector.cpp", "splines/splines.cpp", "splines/util_str.cpp"]
FILE_FLAGS += [("CodSP", unit, ["/TP", "/GX"]) for unit in SP_CPP_UNITS]
# the SP cgame builds the shared menu code like the ui module, inlining only explicit __inline functions:
# ui_shared 213 -> 269 of 278 identical
FILE_FLAGS += [("cgame", "ui/ui_shared.c", ["/Ob1"])]

# Library members the retail link pulled from SDK libraries the tree only has as .def-made import libs,
# compiled without /GL and linked after the project's objects. CodMP gets them from exe_layout.py.
LIBRARY_OBJECTS = {"CodSP": ["mss32_auto.c"]}
# Tree-only scaffolding units the retail-layout exe builds leave out (CodMP: exe_layout_l1.json exclude_sources).
EXCLUDE_SOURCES = {"CodSP": ["qcommon\crt_thunks.c"]}
# Extra link libraries, as in exe_layout_l1.json link_libs: the C runtime aliases replace crt_thunks.c.
EXTRA_LIBS = {"CodSP": ["vc7_crt_aliases.lib", "libcpmt.lib"]}

TARGETS = {  # project -> (output path relative to OUT, kind)
    "CodMP": ("CodMP.exe", "exe"),
    "CodSP": ("CodSP.exe", "exe"),
    "game_mp": ("main/game_mp_x86.dll", "dll"),
    "cgame_mp": ("main/cgame_mp_x86.dll", "dll"),
    "ui_mp": ("main/ui_mp_x86.dll", "dll"),
    # single player modules (src/ui.vcxproj etc., SINGLEPLAYER)
    "game": ("main/gamex86.dll", "dll"),
    "cgame": ("main/cgamex86.dll", "dll"),
    "ui": ("main/uix86.dll", "dll"),
}


def tool(n):
    return os.path.join(TOOLCHAIN, "bin", n.upper() + ".EXE")


def env():
    e = dict(os.environ)
    b = os.path.join(TOOLCHAIN, "bin")
    e["PATH"] = b + os.pathsep + e.get("PATH", "")
    e["INCLUDE"] = os.pathsep.join([os.path.join(TOOLCHAIN, "include"), os.path.join(TOOLCHAIN, "PlatformSDK", "Include"),
                                os.path.join(TOOLCHAIN, "PlatformSDK", "Include", "prerelease")])
    e["LIB"] = os.pathsep.join([os.path.join(TOOLCHAIN, "lib"), os.path.join(TOOLCHAIN, "PlatformSDK", "lib"),
                                os.path.join(SRC, "miles"), os.path.join(OUT, "implib")])
    # import libraries with the retail patch's hints, when it used other ones (import_hints.py); the
    # single-player images (COD1_SP_BUILD, set by tools/build.py) are an older build with the plain ones
    import import_hints
    hints = None if os.environ.get("COD1_SP_BUILD") else import_hints.make_libraries(os.path.join(OUT, "implib", "hints"))
    if hints:
        e["LIB"] = hints + os.pathsep + e["LIB"]
    for k in ("CL", "_CL_", "LINK", "_LINK_"):
        e.pop(k, None)
    return e


def text(node, path):
    n = node.find(path, NS)
    return (n.text or "") if n is not None else ""


# the folder of each premake-generated project under src/ (the module's own; the exes' in win32/)
PROJECT_DIRS = {"CodMP": "win32", "CodMP-ded": "win32", "CodSP": "win32", "game_mp": "game_mp", "cgame_mp": "cgame_mp",
                "ui_mp": "ui_mp", "game": "game", "cgame": "cgame", "ui": "ui", "libwww": "libwww"}


def project_file(name):
    return os.path.join(SRC, PROJECT_DIRS.get(name, ""), name + ".vcxproj")


def src_relative(name, path):
    """a path premake wrote relative to the project file, relative to src/ (as the tools name units)"""
    return os.path.relpath(os.path.normpath(os.path.join(os.path.dirname(project_file(name)), path)), SRC)


def parse_proj(name):
    t = ET.parse(project_file(name)).getroot()
    idg = [g for g in t.findall("m:ItemDefinitionGroup", NS) if g.get("Condition") == REL][0]
    defs = [d for d in text(idg, "m:ClCompile/m:PreprocessorDefinitions").split(";")
            if d and not d.startswith("%(") and d not in DROP_DEFS]
    incs = [src_relative(name, i) for i in text(idg, "m:ClCompile/m:AdditionalIncludeDirectories").split(";")
            if i and not i.startswith("%(")]
    libs = [l for l in text(idg, "m:Link/m:AdditionalDependencies").split(";") if l and not l.startswith("%(")]
    lopts = [o for o in re.findall(r'(?:[^\s"]|"[^"]*")+', text(idg, "m:Link/m:AdditionalOptions"))
             if not o.startswith("%(") and not DROP_LINK.match(o)]
    subsys = text(idg, "m:Link/m:SubSystem")
    # in src/-relative path order (premake orders a project's files by their path from the project
    # file; the build and link order must not depend on where that is)
    files = sorted(src_relative(name, c.get("Include")) for c in t.iter("{%s}ClCompile" % NS["m"]) if c.get("Include"))
    rcs = sorted(src_relative(name, c.get("Include")) for c in t.iter("{%s}ResourceCompile" % NS["m"]) if c.get("Include"))
    return dict(defs=defs, incs=incs, libs=libs, lopts=lopts, subsys=subsys, files=files, rcs=rcs)


def objname(f, seen):
    b = os.path.splitext(os.path.basename(f))[0]
    n, k = b, 1
    while n.lower() in seen:
        k += 1
        n = "%s_%d" % (b, k)
    seen.add(n.lower())
    return n + ".obj"


def file_flags(proj, f, extra):
    # probing only: VC7_FILE_FLAGS = JSON [[proj, suffix, [flags]], ...] replaces a unit's listed flags
    for p, suffix, fl in json.loads(os.environ.get("VC7_FILE_FLAGS", "[]")):
        if p in ("*", proj) and f.replace("\\", "/").lower().endswith(suffix.lower()):
            return list(fl)
    out = []
    for p, suffix, fl in FILE_FLAGS + extra:
        if p in ("*", proj) and f.replace("\\", "/").lower().endswith(suffix.lower()):
            out += fl
    return out


def compile_one(args):
    f, obj, flags, e, log = args
    # VC7 has no mspdbsrv: parallel cl processes cannot share one /Fd PDB.
    cmd = [tool("cl")] + flags + ["/Fo" + obj, "/Fd" + obj[:-4] + ".pdb", f]
    r = subprocess.run(cmd, cwd=SRC, env=e, capture_output=True, text=True, errors="replace")
    out = r.stdout + r.stderr
    with open(log, "w") as fh:
        fh.write(" ".join(cmd) + "\n" + out)
    errs = [l for l in out.splitlines() if re.search(r"\berror [A-Z]+\d+", l)]
    return f, r.returncode, errs


def implibs(e):
    """Import libraries the 2002 Platform SDK lacks (ddraw.lib), made from .def files with lib.exe, and
    vc7_crt_aliases.lib: crt_aliases.asm's weak externals (C names for C++ runtime functions), which
    the layout manifest's link_libs name for the retail compiler."""
    d = os.path.join(OUT, "implib")
    os.makedirs(d, exist_ok=True)
    for deff in ("ddraw.def",):
        lib = os.path.join(d, deff.replace(".def", ".lib"))
        if not os.path.exists(lib):
            subprocess.run([tool("lib"), "/nologo", "/machine:ix86", "/def:" + os.path.join(HERE, deff), "/out:" + lib],
                           env=e, check=True, capture_output=True)
    # One member per ALIAS (with the EXTERN before it), so a link pulls -- and must resolve the target
    # of -- only the aliases its C code references.
    asm = os.path.join(HERE, "crt_aliases.asm")
    lib = os.path.join(d, "vc7_crt_aliases.lib")
    if not os.path.exists(lib) or os.path.getmtime(lib) < os.path.getmtime(asm):
        objs, extern = [], None
        for line in open(asm):
            code = line.split(";", 1)[0].strip()
            if code.upper().startswith("EXTERN "):
                extern = code
            elif code.upper().startswith("ALIAS "):
                src = os.path.join(d, "crt_alias%d.asm" % len(objs))
                with open(src, "w") as fh:
                    fh.write(".386\n.model flat\n%s\n%s\nEND\n" % (extern, code))
                objs.append(src[:-4] + ".obj")
                subprocess.run([tool("ml"), "/nologo", "/c", "/coff", "/Fo" + objs[-1], src], cwd=d, env=e,
                               check=True, capture_output=True)
        subprocess.run([tool("lib"), "/nologo", "/machine:ix86", "/out:" + lib] + objs, env=e, check=True,
                       capture_output=True)
    # RAD mss32.lib's static member (MSS_auto_cleanup), which the .def-made mss32.lib lacks: built without /GL
    # as its own library, as exe_layout.py links it.
    src = os.path.join(HERE, "mss32_auto.c")
    lib = os.path.join(d, "mss32_auto.lib")
    if not os.path.exists(lib) or os.path.getmtime(lib) < os.path.getmtime(src):
        obj = os.path.join(d, "mss32_auto.obj")
        subprocess.run([tool("cl"), "/nologo", "/c", "/O2", "/GS", "/MT", "/Fo" + obj, src], cwd=d, env=e, check=True,
                       capture_output=True)
        subprocess.run([tool("lib"), "/nologo", "/machine:ix86", "/out:" + lib, obj], env=e, check=True,
                       capture_output=True)


# W3C libwww (src/libwww, project "libwww"): the static library of CodMP's HTTP/FTP downloads
# (qcommon/dl_main.c). Retail's Rich header lists its units as plain C objects built by the same cl
# without /GL; their __FILE__ strings read \trees\mksrc\libwww\Library\src\<file>.c, and cl takes
# __FILE__ from the path on its command line. So the units are compiled from a drive substituted for
# build/<tag>/libwww/root, whose trees/mksrc/libwww is a junction to src/libwww.
# /O2 /Ob1 is the VS .NET Release default (inline only __inline), and unlike the game code the
# library has no /GS cookies: 1752 of the 1763 retail functions match (with /GS 1717, /Ob2 fewer).
LIBWWW_FLAGS = ["/nologo", "/c", "/O2", "/Ob1", "/MT", "/W1", "/TC"]
LIBWWW_TREE = r"\trees\mksrc\libwww"


def subst_drive(path):
    for letter in "WVUTSRQPONMLKJIH":
        drive = letter + ":"
        if os.path.exists(drive + "\\"):
            continue
        if subprocess.run(["subst", drive, path], capture_output=True).returncode == 0:
            return drive
    raise RuntimeError("no free drive letter to substitute for " + path)


def libwww(e, jobs):
    """Build OUT/implib/libwww.lib from src/libwww/libwww.vcxproj; returns its path (None without the project)."""
    if not os.path.exists(project_file("libwww")):
        return None
    p = parse_proj("libwww")
    od = os.path.join(OUT, "libwww")
    lib = os.path.join(OUT, "implib", "libwww.lib")
    newest = max(os.path.getmtime(os.path.join(dp, f)) for dp, _, fs in os.walk(os.path.join(SRC, "libwww")) for f in fs)
    newest = max(newest, os.path.getmtime(project_file("libwww")), os.path.getmtime(__file__))
    if os.path.exists(lib) and os.path.getmtime(lib) > newest:
        return lib
    os.makedirs(os.path.join(od, "log"), exist_ok=True)
    link = os.path.join(od, "root", "trees", "mksrc", "libwww")
    if not os.path.exists(os.path.join(link, "Library")):
        os.makedirs(os.path.dirname(link), exist_ok=True)
        subprocess.run(["cmd", "/c", "mklink", "/J", link, os.path.join(SRC, "libwww")], check=True, capture_output=True)
    flags = LIBWWW_FLAGS + ["/D" + d for d in p["defs"]] + ["/I" + os.path.join(SRC, i) for i in p["incs"]]
    seen, jobs_, objs = set(), [], []
    drive = subst_drive(os.path.join(od, "root"))
    try:
        for f in p["files"]:
            rel = os.path.relpath(os.path.join(SRC, f), os.path.join(SRC, "libwww"))
            obj = os.path.join(od, objname(f, seen))
            objs.append(obj)
            cmd = [tool("cl")] + flags + ["/Fo" + obj, LIBWWW_TREE + "\\" + rel]
            jobs_.append((cmd, os.path.join(od, "log", os.path.basename(obj) + ".txt")))

        def one(job):
            cmd, log = job
            r = subprocess.run(cmd, cwd=drive + "\\", env=e, capture_output=True, text=True, errors="replace")
            with open(log, "w") as fh:
                fh.write(" ".join(cmd) + "\n" + r.stdout + r.stderr)
            return cmd[-1], r.returncode
        with cf.ThreadPoolExecutor(jobs) as ex:
            fails = [f for f, rc in ex.map(one, jobs_) if rc]
    finally:
        subprocess.run(["subst", drive, "/D"], capture_output=True)
    print("libwww: compiled %d, failed %d" % (len(jobs_) - len(fails), len(fails)))
    for f in fails:
        print("  FAIL " + f)
    if fails:
        sys.exit(1)
    if os.path.exists(lib):
        os.remove(lib)
    subprocess.run([tool("lib"), "/nologo", "/machine:ix86", "/out:" + lib] + objs, env=e, check=True, capture_output=True)
    return lib


def proj_refs(name):
    """names of the projects a .vcxproj references (premake links to sibling projects)"""
    t = ET.parse(project_file(name)).getroot()
    return [os.path.splitext(os.path.basename(r.get("Include")))[0] for r in t.iter("{%s}ProjectReference" % NS["m"])
            if r.get("Include")]


def build(name, a, e):
    p = parse_proj(name)
    od = os.path.join(OUT, name)
    os.makedirs(os.path.join(od, "log"), exist_ok=True)
    out_rel, kind = TARGETS[name]
    flags = CFLAGS + PROJECT_FLAGS.get(name, []) + a.extra.split() + ["/D" + d for d in p["defs"]] + ["/I" + i for i in p["incs"]]
    seen, jobs = set(), []
    objs = []
    only = set(x.lower() for x in a.only.split(",")) if a.only else None
    drop_src = {x.lower() for x in EXCLUDE_SOURCES.get(name, [])}
    for f in p["files"]:
        if f.lower() in drop_src:
            continue
        obj = os.path.join(od, objname(f, seen))
        objs.append(obj)
        if only and os.path.basename(f).lower() not in only:
            continue
        log = os.path.join(od, "log", os.path.basename(obj) + ".txt")
        fx = [("*", x.split("=", 1)[0], x.split("=", 1)[1].split()) for x in a.file_extra]
        ff = file_flags(name, f, fx)
        drop = {x[1:] for x in ff if x.startswith("-")}
        jobs.append((f, obj, [x for x in flags + ff if x not in drop and not x.startswith("-")], e, log))
    fails = []
    with cf.ThreadPoolExecutor(a.jobs) as ex:
        for f, rc, errs in ex.map(compile_one, jobs):
            if rc:
                fails.append((f, errs))
    print("%s: compiled %d, failed %d" % (name, len(jobs) - len(fails), len(fails)))
    for f, errs in fails:
        print("  FAIL %s (%d errors)%s" % (f, len(errs), (": " + errs[0].split(": ", 1)[-1][:110]) if errs else ""))
    for lib_src in LIBRARY_OBJECTS.get(name, []):
        obj = os.path.join(od, objname(lib_src, seen))
        log = os.path.join(od, "log", os.path.basename(obj) + ".txt")
        f, rc, errs = compile_one((os.path.join(HERE, lib_src), obj, [x for x in CFLAGS if x != "/GL"], e, log))
        if rc:
            fails.append((f, errs))
        objs.append(obj)
    if fails or a.no_link:
        return not fails
    res = []
    for rc in p["rcs"]:
        r = os.path.join(od, os.path.splitext(os.path.basename(rc))[0] + ".res")
        subprocess.run([tool("rc"), "/r", "/fo" + r] + ["/d" + d for d in p["defs"]] +
                       ["/i" + i for i in p["incs"]] + [rc], cwd=SRC, env=e, check=True, capture_output=True)
        res.append(r)
    target = os.path.join(OUT, out_rel)
    os.makedirs(os.path.dirname(target), exist_ok=True)
    stem = os.path.splitext(target)[0]
    lflags = ["/nologo", "/LTCG", "/DEBUG", "/PDB:" + stem + ".pdb", "/MAP:" + stem + ".map", "/OUT:" + target,
              "/MACHINE:IX86"]
    if kind == "dll":
        lflags += ["/DLL", "/IMPLIB:" + stem + ".lib"]
    else:
        lflags += ["/FIXED"]  # retail CoDMP.exe carries no relocations
    lflags += ["/SUBSYSTEM:" + ("CONSOLE" if p["subsys"].lower() == "console" else "WINDOWS")]
    if a.force_unresolved:  # measuring a half-converted tree: link anyway, the image is not runnable
        lflags += ["/FORCE:UNRESOLVED"]
    # Link in retail's object order (tools/layout/mkorder.py): LTCG code generation depends on it. Objects the
    # order file does not know keep their project order, after the known ones.
    lo = os.environ.get("VC7_LINK_ORDER") or os.path.join(HERE, "link_order.json")  # probing: another order file
    if os.path.exists(lo) and not os.environ.get("VC7_NO_ORDER"):
        rank = {o: k for k, o in enumerate(json.load(open(lo)).get(name, []))}
        objs = sorted(objs, key=lambda o: (rank.get(os.path.basename(o).lower(), len(rank)), objs.index(o)))
    rsp = os.path.join(od, "link.rsp")
    with open(rsp, "w") as fh:
        refs = [lib for lib in (libwww(e, a.jobs) if "libwww" in proj_refs(name) else None,) if lib]
        for x in (lflags + p["lopts"] + objs + res + p["libs"] + EXTRA_LIBS.get(name, []) + refs
                  + (["mss32_auto.lib"] if kind == "exe" and name not in LIBRARY_OBJECTS else [])):
            fh.write(('"%s"' % x if " " in x and not x.startswith("/DEF:") else x) + "\n")
    r = subprocess.run([tool("link"), "@" + rsp], cwd=SRC, env=e, capture_output=True, text=True, errors="replace")
    out = r.stdout + r.stderr
    open(os.path.join(od, "link.txt"), "w").write(out)
    errs = [l for l in out.splitlines() if re.search(r"\b(error|fatal error) LNK\d+", l)]
    if a.force_unresolved and os.path.exists(target):
        unres = sorted(set(re.findall(r"unresolved external symbol (\S+)", out)))
        print("%s: forced link, %d unresolved: %s" % (name, len(unres), " ".join(unres)))
        return True
    print("%s: link %s%s" % (name, "OK -> " + target if r.returncode == 0 else "FAILED (%d errors)" % len(errs),
                             "".join("\n  " + l for l in errs[:25])))
    return r.returncode == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("projects", nargs="*")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--only")
    ap.add_argument("--no-link", action="store_true")
    ap.add_argument("--keep-going", action="store_true")
    ap.add_argument("--force-unresolved", action="store_true",
                    help="link with /FORCE:UNRESOLVED (for comparing a partly converted tree; not runnable)")
    ap.add_argument("--extra", default="", help="extra cl flags (flag discovery)")
    ap.add_argument("--file-extra", action="append", default=[], help="'path/suffix.c=/flags' for one TU")
    a = ap.parse_args()
    e = env()
    implibs(e)
    ok = True
    for name in a.projects or ["game_mp", "cgame_mp", "ui_mp", "CodMP"]:
        ok = build(name, a, e) and ok
        if not ok and not a.keep_going:
            break
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()

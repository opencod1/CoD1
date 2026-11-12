"""Build the multiplayer and single-player images byte for byte, in one command, without the retail files.

usage: python -I tools/build.py [--vc7 DIR] [--original DIR] [--jobs N] [--keep] [--drive X:]
                                [--fetch-toolchain (--url URL --sha256 HEX | --archive PATH | --media DIR)]

For the multiplayer patch in tools/layout/VERSION (1.1 when absent) and the single-player build in
tools/layout/SP_VERSION (1.1 when absent; the 1.0-1.2 and the 1.3-1.5 releases each share one) this

  1. regenerates the projects (tools/premake5.exe vs2022, as generate.bat does);
  2. builds the layout images with the VS .NET 2002 compiler, from the committed manifests only:
       CoDMP.exe              tools/layout/exe_layout.py --build   (exe_layout_l1.json)
       main/game_mp_x86.dll   tools/layout/dll_layout.py game      (game_layout.json)
       main/cgame_mp_x86.dll  tools/layout/dll_layout.py cgame     (cgame_layout.json)
       main/ui_mp_x86.dll     tools/layout/ui_layout.py            (ui_layout.json)
       CoDSP.exe              tools/layout/exe_sp_layout.py --build (exe_sp_layout[_<SP>].json)
       gamex86.dll            tools/layout/game_sp_layout.py       (game_sp_layout.json)
       cgamex86.dll           tools/layout/cgame_sp_layout.py      (cgame_sp_layout.json)
       uix86.dll              tools/layout/ui_sp_layout.py         (ui_sp_layout.json)
  3. stamps each image with the manifest's "historical_metadata" (timestamps, PDB GUID and age,
     Rich record, PE header offset; exe_metadata.py / ui_metadata.py) and checks it against the
     recorded sha256;
  4. writes release/<VERSION>/ laid out as the game folder: CoDMP.exe, CoDSP.exe and the three
     single-player DLLs at the top, the multiplayer DLLs in main/, with their PDBs and maps.

The retail CoDSP.exe is SafeDisc-protected: its code is encrypted on disk, so the recorded sha256
of CoDSP.exe is the one of the image that equals the decrypted retail executable everywhere outside
the bytes SafeDisc and the dump wrote, which no source reproduces.

Nothing from the retail game is read unless --original names a folder holding your own copy
(the executables and DLLs, flat or with the multiplayer DLLs under main/): then each image's sha256
is compared with it and the result is PASS or FAIL (CoDSP.exe: not comparable, see above).

Options:
  --vc7 DIR          the toolchain root holding bin/, include/, lib/ and PlatformSDK/ (default
                     tools/vc7; see tools/vc7/README.md). Another folder is linked into tools/vc7 by
                     directory junctions for the build and unlinked afterwards.
  --original DIR     compare with your own retail files; exit status 1 on any mismatch.
  --mp-only, --sp-only  build only the multiplayer or only the single-player images.
  --jobs N           parallel compiles per image (the four images build at the same time).
  --keep             keep the build directories (build/<tag>*); by default only release/ is left.
  --drive X:         the drive letter for the build root (default: the first free one from Z: down).
  --fetch-toolchain  first run tools/fetch_toolchain.py (--url URL --sha256 HEX, --archive PATH or
                     --media DIR, [--7z PATH]) into the --vc7 folder.

The build environment. CoDMP.exe's LTCG output depends on the paths the compiler and linker work
with, not only on the source: the order LINK /LTCG gives some COMDATs (the 1.3 beta's FxPrimitives
vftables, the 1.4 and 1.2 images' data) changes with the checkout path, with the shape of the path
at the same length, and with the length of the temporary folder (TMP), while the drive letter and
other environment variables did not matter. So the build never runs from the checkout path itself.
build.py maps a free drive letter (subst) onto build/.vroot, where the junction 2026\\opencod1-repo
leads back to the checkout, and runs every compile and link from X:\\2026\\opencod1-repo: the shape
of the checkout every patch was verified from (F:\\2026\\opencod1-repo), with build directories of
the verified length (BUILD_PATH_LENGTH) and TMP/TEMP set to X:\\Users\\build\\AppData\\Local\\Temp,
the shape of the temporary folder of the verified builds. PATH is reduced to the toolchain and the
Windows folders. The single-player images were verified from a checkout of another length, so they
build from a second junction on the same drive, X:\\2026\\opencod1-vanilla, with build directories of
that checkout's length (SP_BUILD_PATH_LENGTH). The mapping, the junctions and the folders are removed
when the build ends.

One source tree serves both builds: the shared engine code carries the single-player differences
under #ifdef SINGLEPLAYER, and code that only newer compilers need sits in #if _MSC_VER > 1300 blocks
marked "newer compilers only". The layout tools compile preprocessed text and reorder its
definitions, so even blocks the preprocessor skips change what they compile (the line markers it
reports), and the images' LTCG ties follow that. So the build roots do not lead to the checkout
but to two views of it, build/.mpview and build/.spview: their src/ holds each source without the
newer-compilers blocks, and the multiplayer one also without the single-player blocks (exactly the
source each side compiles); tools/ is a junction to the checkout's. Build directories are
build/.mpview/build/<tag> and build/.spview/build/<tag>.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time

TOOLS = os.path.dirname(os.path.abspath(__file__))
VC7 = os.path.join(TOOLS, "vc7")          # the toolchain
ENGINE = os.path.join(TOOLS, "layout")    # the layout tools and their manifests
# the checkout root exactly as tools/layout/build.py computes it (its build/<tag> is the layout path)
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(os.path.join(ENGINE, "build.py")))))
sys.path.insert(0, ENGINE)   # python -I leaves the script's own folder out of sys.path
sys.path.insert(0, TOOLS)

import retail  # noqa: E402  tools/layout/retail.py: the patch (tools/layout/VERSION)

VERSION = retail.VERSION
# The build root every compile and link runs from: <drive>:\2026\opencod1-repo, a junction to the
# checkout (the path shape every patch was verified from: F:\2026\opencod1-repo), and the temporary
# folder of the tools (the shape of the verified builds' C:\Users\<5>\AppData\Local\Temp).
VIRTUAL_ROOT = ("2026", "opencod1-repo")
VIRTUAL_TEMP = ("Users", "build", "AppData", "Local", "Temp")
# The views of the checkout the multiplayer and single-player build roots lead to (make_view).
MP_VIEW = os.path.join(ROOT, "build", ".mpview")
SP_VIEW = os.path.join(ROOT, "build", ".spview")
# The single-player images' build root: the shape of the checkout they were verified from.
VIRTUAL_ROOT_SP = ("2026", "opencod1-vanilla")
SP_BUILD_PATH_LENGTH = 45
# Length of the build directory <build root>\build\<tag> the exe layout was verified with.
BUILD_PATH_LENGTH = {"1.1": 47}
DEFAULT_BUILD_PATH_LENGTH = 41
# Extra exe_layout.py arguments (1.1: its default manifest is the older exe_layout.json).
EXE_LAYOUT_ARGS = {"1.1": ["--manifest", "tools/layout/exe_layout_l1.json"]}
TOOLCHAIN = ("bin", "include", "lib", "PlatformSDK")


def sp_version():
    """the single-player build: tools/layout/SP_VERSION, 1.1 when absent"""
    try:
        with open(os.path.join(ENGINE, "SP_VERSION")) as f:
            return f.read().strip() or "1.1"
    except OSError:
        return "1.1"


SP_VERSION = sp_version()
SP_SUFFIX = "" if SP_VERSION == "1.1" else "_" + SP_VERSION
# tools/layout/build.py's libwww step substitutes its own drive from W: down; this one comes from Z: down.
DRIVES = "ZYXWVUTSRQPONMLKJIHGFED"

# image, build tag suffix, layout command, linked file (relative to build/<tag>), manifest
IMAGES = [
    ("CoDMP.exe", "x", ["exe_layout.py", "--build"] + EXE_LAYOUT_ARGS.get(VERSION, []), "CodMP.exe",
     "exe_layout_l1.json"),
    ("main/game_mp_x86.dll", "g", ["dll_layout.py", "game", "--no-report"], "main/game_mp_x86.dll",
     "game_layout.json"),
    ("main/cgame_mp_x86.dll", "c", ["dll_layout.py", "cgame", "--no-report"], "main/cgame_mp_x86.dll",
     "cgame_layout.json"),
    ("main/ui_mp_x86.dll", "u", ["ui_layout.py", "--no-verify"], "main/ui_mp_x86.dll", "ui_layout.json"),
]
# the single-player images (built from VIRTUAL_ROOT_SP); the DLL manifests hold one set of historical
# metadata per SP build ("historical_metadata", "historical_metadata_1.3")
SP_IMAGES = [
    ("CoDSP.exe", "S", ["exe_sp_layout.py", "--build", "--no-report"], "CodSP.exe",
     "exe_sp_layout%s.json" % SP_SUFFIX),
    ("gamex86.dll", "G", ["game_sp_layout.py", "--no-verify"], "main/gamex86.dll", "game_sp_layout.json"),
    ("cgamex86.dll", "C", ["cgame_sp_layout.py", "--no-verify"], "main/cgamex86.dll", "cgame_sp_layout.json"),
    ("uix86.dll", "U", ["ui_sp_layout.py", "--no-verify"], "main/uix86.dll", "ui_sp_layout.json"),
]


def fail(message):
    sys.exit("build.py: " + message)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def python_flags():
    """The interpreter flags for the tool subprocesses: this run's isolation, minus -I's removal of
    the script's folder (the tools import their neighbours)."""
    flags = ["-B"]
    if sys.flags.ignore_environment:
        flags.append("-E")
    if sys.flags.no_user_site:
        flags.append("-s")
    return flags


# ---------------------------------------------------------------- the build root

def is_junction(path):
    try:
        return bool(os.readlink(path))
    except (OSError, ValueError, AttributeError):
        return False


def same_dir(a, b):
    try:
        return os.path.samefile(a, b)
    except OSError:
        return False


def make_junction(target, link):
    try:
        import _winapi
        _winapi.CreateJunction(target, link)
    except (ImportError, AttributeError, OSError):
        os.symlink(target, link, target_is_directory=True)


def subst_mappings():
    """{drive: target} of the current subst mappings"""
    r = subprocess.run(["subst"], capture_output=True, text=True, errors="replace")
    out = {}
    for line in r.stdout.splitlines():
        if ":\\: => " in line:
            drive, target = line.split(": => ", 1)
            out[drive[:2].upper()] = target.strip()
    return out


class BuildRoot:
    """<drive>:\\2026\\opencod1-repo -> the checkout, and <drive>:\\Users\\build\\AppData\\Local\\Temp,
    via subst onto build/.vroot and a junction there. Nothing here walks build/.vroot: the junction
    leads back to the checkout."""

    def __init__(self, drive=None):
        self.base = os.path.join(ROOT, "build", ".vroot")
        self.link = os.path.join(self.base, *VIRTUAL_ROOT)
        self.link_sp = os.path.join(self.base, *VIRTUAL_ROOT_SP)
        self.temp = os.path.join(self.base, *VIRTUAL_TEMP)
        self.wanted = drive
        self.drive = None

    def __enter__(self):
        self.release()   # what an interrupted build left
        os.makedirs(os.path.dirname(self.link), exist_ok=True)
        os.makedirs(self.temp, exist_ok=True)
        make_junction(make_view(MP_VIEW, False), self.link)
        make_junction(make_view(SP_VIEW, True), self.link_sp)
        for letter in ([self.wanted[0].upper()] if self.wanted else DRIVES):
            drive = letter + ":"
            if os.path.exists(drive + "\\"):
                continue
            if subprocess.run(["subst", drive, self.base], capture_output=True).returncode == 0:
                self.drive = drive
                break
        if self.drive is None:
            self.release()
            fail("no free drive letter to map the build root onto (%s)" % (self.wanted or "Z: .. D:"))
        self.root = os.path.join(self.drive + "\\", *VIRTUAL_ROOT)
        self.root_sp = os.path.join(self.drive + "\\", *VIRTUAL_ROOT_SP)
        self.tmp = os.path.join(self.drive + "\\", *VIRTUAL_TEMP)
        if not same_dir(self.root, MP_VIEW) or not same_dir(self.root_sp, SP_VIEW) or not os.path.isdir(self.tmp):
            self.release()
            fail("the build root %s does not lead to %s" % (self.root, ROOT))
        return self

    def env(self):
        """the tools' environment: TMP/TEMP in the build root, PATH the toolchain and Windows only"""
        env = dict(os.environ)
        system = env.get("SystemRoot") or env.get("SYSTEMROOT") or r"C:\Windows"
        for k in list(env):
            if k.upper() in ("TMP", "TEMP", "PATH"):
                del env[k]
        env["TMP"] = env["TEMP"] = self.tmp
        env["PATH"] = os.pathsep.join([os.path.join(self.root, "tools", "vc7", "bin"),
                                       os.path.join(system, "System32"), system,
                                       os.path.join(system, "System32", "Wbem")])
        return env

    def release(self):
        for drive, target in subst_mappings().items():
            if same_dir(target, self.base) or os.path.normcase(target) == os.path.normcase(self.base):
                subprocess.run(["subst", drive, "/D"], capture_output=True)
        for link in (self.link, self.link_sp):
            if is_junction(link):
                os.rmdir(link)   # removes the link only
            elif os.path.lexists(link):
                fail("%s is not the build root junction: remove it by hand" % link)
        unlink_view_tools()
        # no junction is left below build/.vroot now; what remains is the empty skeleton and TMP
        shutil.rmtree(self.base, ignore_errors=True)

    def __exit__(self, *exc):
        self.release()


# ---------------------------------------------------------------- the byte-matched views of the source

SP_CONDITIONAL = re.compile(rb"^\s*#\s*(ifdef|ifndef)\s+SINGLEPLAYER\b")
# code for newer compilers only, which the retail compiler never saw: an #if _MSC_VER > 1300 block whose
# opening line says so
NEWER_ONLY = re.compile(rb"^\s*#\s*if\s+_MSC_VER\s*>\s*1300\b.*\bnewer compilers only\b")
DIRECTIVE = re.compile(rb"^\s*#\s*(\w+)")
SOURCE_SUFFIXES = (".c", ".cpp", ".h", ".hpp", ".inl", ".y", ".rc")


def byte_matched_text(data, single_player):
    """The source as a byte-matched image compiles it: without the blocks for newer compilers only, and
    for the multiplayer images also with the #ifdef / #ifndef SINGLEPLAYER blocks resolved for the
    multiplayer side. Other conditionals stay as they are."""
    out, stack = [], []   # per open conditional: None (another one), or [kind, branch active]

    def active(levels):
        return all(s is None or s[1] for s in levels)

    for raw in data.splitlines(keepends=True):
        m = DIRECTIVE.match(raw)
        kind = m.group(1) if m else None
        if kind == b"if" and NEWER_ONLY.match(raw):
            stack.append(["newer", False])
            continue
        if not single_player and kind in (b"ifdef", b"ifndef") and SP_CONDITIONAL.match(raw):
            stack.append(["sp", kind == b"ifndef"])
            continue
        if kind in (b"if", b"ifdef", b"ifndef"):
            keep = active(stack)
            stack.append(None)
        elif kind in (b"else", b"elif"):
            if stack and stack[-1] is not None:
                if stack[-1][0] == "newer" or kind == b"elif":
                    fail("#%s in a %s block is not supported" % (kind.decode(), stack[-1][0]))
                stack[-1][1] = not stack[-1][1]
                continue
            keep = active(stack[:-1])
        elif kind == b"endif":
            if not stack:
                fail("unbalanced #endif")
            if stack.pop() is not None:
                continue
            keep = active(stack)
        else:
            keep = active(stack)
        if keep:
            out.append(raw)
    if stack:
        fail("unterminated conditional")
    return b"".join(out)


def make_view(view, single_player):
    """build/.mpview or build/.spview: the checkout as the multiplayer or single-player images compile
    it. src/ holds each source's byte_matched_text (the other files as they are); tools/ is a junction
    to the checkout's. A build root leads here, so the images compile exactly the source they were
    matched from, at the verified paths: nothing the other build or a newer compiler needs (blocks,
    the lines the preprocessor then reports) can move their bytes."""
    unlink_view_tools(view)
    shutil.rmtree(view, ignore_errors=True)
    os.makedirs(os.path.join(view, "build"))
    src = os.path.join(ROOT, "src")
    for d, dirs, files in os.walk(src):
        dirs[:] = [x for x in dirs if not is_junction(os.path.join(d, x)) and x != ".vs"]
        out = os.path.join(view, "src", os.path.relpath(d, src))
        os.makedirs(out, exist_ok=True)
        for f in files:
            if f.endswith((".sln", ".vcxproj", ".filters", ".user")):
                continue   # premake writes the view's own projects
            path = os.path.join(d, f)
            with open(path, "rb") as fh:
                data = fh.read()
            if f.endswith(SOURCE_SUFFIXES) and (b"newer compilers only" in data or
                                                not single_player and b"SINGLEPLAYER" in data):
                data = byte_matched_text(data, single_player)
            with open(os.path.join(out, f), "wb") as fh:
                fh.write(data)
    for f in ("premake5.lua", "generate.bat"):
        shutil.copy2(os.path.join(ROOT, f), os.path.join(view, f))
    make_junction(os.path.join(ROOT, "tools"), os.path.join(view, "tools"))
    return view


def unlink_view_tools(*views):
    """remove the views' tools/ junctions (the links only; all views when none is named), before
    anything deletes a view"""
    for view in views or (MP_VIEW, SP_VIEW):
        link = os.path.join(view, "tools")
        if is_junction(link):
            os.rmdir(link)
        elif os.path.lexists(link):
            fail("%s is not the view's tools junction: remove it by hand" % link)


def remove_views():
    unlink_view_tools()
    for view in (MP_VIEW, SP_VIEW):
        shutil.rmtree(view, ignore_errors=True)


def build_tags():
    """{suffix: tag} so that every <build root>\\build\\<tag> has the verified length."""
    want = BUILD_PATH_LENGTH.get(VERSION, DEFAULT_BUILD_PATH_LENGTH)
    room = want - len(os.path.join("X:\\", *VIRTUAL_ROOT) + "\\build\\")
    base = ("rel" + VERSION.replace(".", "").replace("(", "").replace(")", ""))[:room - 1]
    base = base + "_" * (room - 1 - len(base))
    tags = {suffix: base + suffix for _, suffix, _, _, _ in IMAGES}
    room = SP_BUILD_PATH_LENGTH - len(os.path.join("X:\\", *VIRTUAL_ROOT_SP) + "\\build\\")
    base = ("sp" + SP_VERSION.replace(".", "") + "_rel" + VERSION.replace(".", "").replace("(", "").replace(")", ""))
    base = (base + "_" * room)[:room - 1]
    tags.update({suffix: base + suffix for _, suffix, _, _, _ in SP_IMAGES})
    return tags, want


# ---------------------------------------------------------------- toolchain

def link_toolchain(source):
    """Make tools/vc7/{bin,include,lib,PlatformSDK} the toolchain in `source`. Returns the junctions
    created (removed again by unlink_toolchain)."""
    source = os.path.abspath(source)
    missing = [d for d in TOOLCHAIN if not os.path.isdir(os.path.join(source, d))]
    if missing or not os.path.isfile(os.path.join(source, "bin", "CL.EXE")):
        fail("no VS .NET 2002 toolchain in %s (missing %s).\n"
             "  Populate it with: python tools/vc7/setup.py <VS .NET 2002 media root> [DIR]\n"
             "  or run this with --fetch-toolchain (see tools/fetch_toolchain.py)."
             % (source, ", ".join(missing) or "bin/CL.EXE"))
    if same_dir(source, VC7):
        return []
    created = []
    for d in TOOLCHAIN:
        link, target = os.path.join(VC7, d), os.path.join(source, d)
        if os.path.lexists(link):
            if same_dir(link, target):
                continue
            if is_junction(link):
                os.rmdir(link)   # a stale junction: removes the link only
            else:
                fail("%s exists and is not the toolchain in %s: remove it, or leave out --vc7" % (link, source))
        make_junction(target, link)
        created.append(link)
    return created


def unlink_toolchain(created):
    for link in created:
        if is_junction(link):
            os.rmdir(link)


def check_compiler():
    r = subprocess.run([os.path.join(VC7, "bin", "CL.EXE")], capture_output=True, text=True, errors="replace")
    banner = ((r.stderr or r.stdout).splitlines() or [""])[0]
    if "13.00.9466" not in banner:
        fail("tools/vc7/bin/CL.EXE is not the retail compiler (need 13.00.9466): " + banner)
    return banner


# ---------------------------------------------------------------- build steps

def generate(br):
    """premake: src/opencod1.sln and each module's .vcxproj, which tools/layout/build.py reads
    (generate.bat's default action)."""
    for root in (br.root, br.root_sp):   # the multiplayer view's projects, the checkout's
        r = subprocess.run([os.path.join(br.root, "tools", "premake5.exe"), "vs2022"], cwd=root, env=br.env(),
                           capture_output=True, text=True, errors="replace")
        if r.returncode:
            fail("premake failed in %s:\n%s%s" % (root, r.stdout, r.stderr))


def build_image(br, image, tag, command, jobs, log, sp=False):
    root = br.root_sp if sp else br.root
    env = dict(br.env(), VC7_TAG=tag)
    if sp:
        env["COD1_SP_BUILD"] = "1"   # tools/layout/build.py: no multiplayer-only link settings
    for k in ("VC7_STORAGE", "VC7_STORAGE_DISCOVER", "VC7_STORAGE_PREFIX", "VC7_STORAGE_MANIFEST",
              "VC7_FILE_FLAGS", "VC7_UI_MANIFEST", "OPENCOD1_MAIN"):
        env.pop(k, None)   # experiment switches of the matching tools
    script = os.path.join(root, "tools", "layout", command[0])
    args = [sys.executable] + python_flags() + [script] + command[1:] + ["--jobs", str(jobs)]
    start = time.time()
    with open(log, "w") as out:
        r = subprocess.run(args, cwd=root, env=env, stdout=out, stderr=subprocess.STDOUT)
    return image, r.returncode, time.time() - start


def stamp(image, linked, manifest):
    """Historical metadata from the committed manifest; no retail file. -> (ok, message)."""
    data = json.load(open(os.path.join(ENGINE, manifest)))
    from pathlib import Path
    if image in ("gamex86.dll", "cgamex86.dll", "uix86.dll"):
        meta = data.get("historical_metadata" + SP_SUFFIX)
    else:
        meta = data["historical_metadata"]
    if not meta or "sha256" not in meta:
        return False, "%s records no historical metadata with a sha256 for this build" % manifest
    if image in ("CoDMP.exe", "CoDSP.exe"):
        import exe_metadata
        s = exe_metadata.stamp(Path(linked), meta, retail_path=None)
        return bool(s.get("stamped")), s.get("refused", "")
    import ui_metadata
    try:
        ui_metadata.normalize(Path(linked), None, meta)
    except RuntimeError as error:
        return False, str(error)
    return True, ""


def release(image, out_dir, linked):
    """Copy the stamped image, its PDB and map into release/<VERSION>/ under the retail file name."""
    dest = os.path.join(out_dir, image)
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    stem, dest_stem = os.path.splitext(linked)[0], os.path.splitext(dest)[0]
    shutil.copy2(linked, dest)
    for ext in (".pdb", ".map"):
        if os.path.exists(stem + ext):
            shutil.copy2(stem + ext, dest_stem + ext)
    return dest


def build_dir(suffix, tag):
    """the image's build/<tag>, in its view (build/.mpview/build or build/.spview/build)"""
    sp = suffix in {s for _, s, _, _, _ in SP_IMAGES}
    return os.path.join(SP_VIEW if sp else MP_VIEW, "build", tag)


def find_original(folder, image):
    name = os.path.basename(image)
    for candidate in (os.path.join(folder, image), os.path.join(folder, name)):
        if os.path.isfile(candidate):
            return candidate
    return None


# ---------------------------------------------------------------- main

def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter,
                                 epilog="\n\n".join(__doc__.split("\n\n")[1:]))
    ap.add_argument("--vc7", metavar="DIR", default=VC7, help="toolchain root (default tools/vc7)")
    ap.add_argument("--original", metavar="DIR", help="your retail folder: compare the sha256 of the images")
    ap.add_argument("--mp-only", action="store_true", help="build only the multiplayer images")
    ap.add_argument("--sp-only", action="store_true", help="build only the single-player images")
    ap.add_argument("--jobs", type=int, default=min(16, os.cpu_count() or 4), help="parallel compiles per image")
    ap.add_argument("--keep", action="store_true", help="keep the intermediate build directories")
    ap.add_argument("--drive", help="drive letter for the build root (default: the first free one from Z: down)")
    ap.add_argument("--fetch-toolchain", action="store_true", help="run tools/fetch_toolchain.py first")
    ap.add_argument("--url", help="--fetch-toolchain: download the VS .NET 2002 media from this URL")
    ap.add_argument("--sha256", help="--fetch-toolchain: expected sha256 of the download / archive")
    ap.add_argument("--archive", help="--fetch-toolchain: a local ISO or archive of the media")
    ap.add_argument("--media", help="--fetch-toolchain: an already extracted media root (no 7-Zip)")
    ap.add_argument("--7z", dest="sevenzip", help="--fetch-toolchain: 7z.exe")
    a = ap.parse_args(argv)
    try:
        sys.stdout.reconfigure(line_buffering=True)   # progress lines also when redirected
    except (AttributeError, ValueError):
        pass
    if a.original and not os.path.isdir(a.original):
        fail("--original %s is not a folder" % a.original)
    if not a.fetch_toolchain and (a.url or a.archive or a.media or a.sha256 or a.sevenzip):
        fail("--url/--sha256/--archive/--media/--7z belong to --fetch-toolchain")
    if a.drive and not (len(a.drive.rstrip(":\\")) == 1 and a.drive[0].isalpha()):
        fail("--drive takes a drive letter such as X:")

    if a.mp_only and a.sp_only:
        fail("--mp-only and --sp-only exclude each other")
    images = [(i, False) for i in IMAGES] * (not a.sp_only) + [(i, True) for i in SP_IMAGES] * (not a.mp_only)
    print("opencod1 %s (single player %s): byte-identical build of %s"
          % (VERSION, SP_VERSION, ", ".join(os.path.basename(i[0]) for i, _ in images)))
    tags, length = build_tags()

    if a.fetch_toolchain:
        import fetch_toolchain
        fargs = ["--out", os.path.abspath(a.vc7)]
        for flag, value in (("--url", a.url), ("--sha256", a.sha256), ("--archive", a.archive),
                            ("--media", a.media), ("--7z", a.sevenzip)):
            if value:
                fargs += [flag, value]
        if fetch_toolchain.main(fargs):
            fail("fetching the toolchain failed")

    created = link_toolchain(a.vc7)
    try:
        print("compiler:", check_compiler())
        out_dir = os.path.join(ROOT, "release", VERSION)
        if os.path.isdir(out_dir):
            shutil.rmtree(out_dir)
        logs = os.path.join(out_dir, "logs")
        os.makedirs(logs)
        for suffix, tag in tags.items():
            shutil.rmtree(build_dir(suffix, tag), ignore_errors=True)

        results = {}
        with BuildRoot(a.drive) as br:
            print("build root: %s (-> %s), build directories %s\\build\\%s? (%d characters), TMP %s"
                  % (br.root, ROOT, br.root, tags["x"][:-1], length, br.tmp))
            print("single-player build root: %s, build directories %s\\build\\%s? (%d characters)"
                  % (br.root_sp, br.root_sp, tags["S"][:-1], SP_BUILD_PATH_LENGTH))
            generate(br)
            with concurrent.futures.ThreadPoolExecutor(len(images)) as pool:
                futures = []
                for (image, suffix, command, linked, manifest), sp in images:
                    log = os.path.join(logs, os.path.basename(image) + ".log")
                    print("building %-22s -> build/%s  (log %s)" % (image, tags[suffix], os.path.relpath(log, ROOT)))
                    futures.append(pool.submit(build_image, br, image, tags[suffix], command, a.jobs, log, sp))
                for future in concurrent.futures.as_completed(futures):
                    image, code, seconds = future.result()
                    print("  %-22s %s in %d s" % (image, "linked" if code == 0 else "FAILED (exit %d)" % code, seconds))
                    results[image] = code

        rows, ok = [], True
        for (image, suffix, command, linked, manifest), sp in images:
            linked_path = os.path.join(build_dir(suffix, tags[suffix]), linked)
            log = os.path.join(logs, os.path.basename(image) + ".log")
            if results[image] or not os.path.isfile(linked_path):
                with open(log, errors="replace") as f:
                    tail = "".join(f.readlines()[-15:])
                print("\n%s: build failed, last lines of %s:\n%s" % (image, log, tail))
                rows.append((image, None, "build failed"))
                ok = False
                continue
            stamped, message = stamp(image, linked_path, manifest)
            dest = release(image, out_dir, linked_path)
            digest = sha256(dest)
            if stamped:
                rows.append((image, digest, "identical to the recorded original"))
            else:
                rows.append((image, digest, "NOT identical (left unstamped): " + message))
                ok = False

        print("\nrelease/%s:" % VERSION)
        for image, digest, status in rows:
            print("  %-22s %s  %s" % (image, digest or "-" * 64, status))

        if a.original:
            print("\ncompared with %s:" % a.original)
            for image, digest, status in rows:
                original = find_original(a.original, image)
                if image == "CoDSP.exe":
                    print("  %-22s %s" % (image, "not comparable (the retail file is SafeDisc-encrypted)"))
                    continue
                if original is None and image in ("gamex86.dll", "cgamex86.dll", "uix86.dll"):
                    # a multiplayer-only patch (the 1.3 beta) ships no single-player files
                    print("  %-22s %s" % (image, "not in that folder (not compared)"))
                    continue
                if original is None:
                    verdict = "FAIL (no %s there)" % os.path.basename(image)
                elif digest and sha256(original) == digest:
                    verdict = "PASS"
                else:
                    verdict = "FAIL (original sha256 %s)" % sha256(original)
                if verdict != "PASS":
                    ok = False
                print("  %-22s %s" % (image, verdict))
    finally:
        unlink_toolchain(created)
        unlink_view_tools()
        if not a.keep:
            remove_views()
            for suffix, tag in tags.items():
                shutil.rmtree(build_dir(suffix, tag), ignore_errors=True)
            try:
                os.rmdir(os.path.join(ROOT, "build"))   # only when nothing else is there
            except OSError:
                pass
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())

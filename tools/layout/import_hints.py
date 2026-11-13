"""Import libraries with another toolset's hints (the 1.3 beta).

usage: python tools/layout/import_hints.py derive        write tools/layout/import_libraries.json
       python tools/layout/import_hints.py check [DIR]   compare the hint libraries in DIR (default
                                                      build/$VC7_TAG/implib/hints) with the manifest

Retail 1.3(beta) was linked with newer Platform SDK import libraries (Rich: Implib710 build 2179 for
every system DLL instead of Implib700 9210). Those libraries carry the export hints of a later Windows,
so every hint in the kernel32 / user32 / gdi32 / advapi32 / shell32 hint/name tables differs from the
ones the 2002 Platform SDK libraries in tools/vc7/PlatformSDK give. The original libraries are not part
of the toolchain, so:

derive  reads the import directories of the four retail images (names and hints only) and records, for
        each system DLL whose hints differ from the toolchain library's, the hint of every imported
        name ("libraries" {lib: {"dll": name, "hints": {import name: hint}}}).
make    (build.env() calls make_libraries) copies each listed toolchain library into
        build/<tag>/implib/hints/ with the recorded hints written into its short import members; the
        rest of each library (members, symbols, descriptors) is unchanged. build.env() puts that
        directory first on LIB, so every link (plain, layout) uses them.

Without tools/layout/import_libraries.json nothing changes.
"""
import json
import os
import struct
import sys
import tempfile
import threading

_LOCK = threading.Lock()
_DONE = set()

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
MANIFEST = os.path.join(HERE, "import_libraries.json")
SDK = os.path.join(ROOT, "tools", "vc7", "PlatformSDK", "lib")
IMAGES = ("CoDMP.exe", "game_mp_x86.dll", "cgame_mp_x86.dll", "ui_mp_x86.dll")


def find_lib(name):
    for f in os.listdir(SDK):
        if f.lower() == name.lower():
            return os.path.join(SDK, f)
    return None


def members(data):
    """(offset of member data, size) of every archive member"""
    if data[:8] != b"!<arch>\n":
        raise ValueError("not an archive")
    p = 8
    while p + 60 <= len(data):
        size = int(data[p + 48:p + 58].decode().strip())
        yield p + 60, size
        p += 60 + size + (size & 1)


def import_name(symbol, name_type):
    """the name a short import member puts in the hint/name table (IMPORT_OBJECT_NAME_TYPE)"""
    if name_type == 0:  # ordinal
        return None
    if name_type == 1:  # name
        return symbol
    s = symbol
    if s[:1] in ("?", "@", "_"):
        s = s[1:]
    if name_type == 3:  # undecorate
        s = s.split("@")[0]
    return s


def short_imports(data):
    """{(dll upper, import name): offset of the hint field} of the library's short import members"""
    out = {}
    for off, size in members(data):
        sig1, sig2 = struct.unpack_from("<HH", data, off)
        if sig1 != 0 or sig2 != 0xFFFF:
            continue
        typ = struct.unpack_from("<H", data, off + 18)[0]
        sym, dll = data[off + 20:off + size].split(b"\0")[:2]
        name = import_name(sym.decode(), (typ >> 2) & 7)
        if name is not None:
            out[(dll.decode().upper(), name)] = off + 16
    return out


def derive():
    import pefile
    import retail
    seen = {}
    for img in IMAGES:
        pe = pefile.PE(os.path.join(ROOT, retail.DIR, img))
        for e in pe.DIRECTORY_ENTRY_IMPORT:
            dll = e.dll.decode()
            for i in e.imports:
                if i.name:
                    k = (dll.upper(), i.name.decode())
                    if seen.setdefault(k, (dll, i.hint))[1] != i.hint:
                        sys.exit("%s %s: hints differ between the images" % k)
    libs = {}
    for dll in sorted({d for d, _ in seen}):
        lib = os.path.splitext(seen[next(k for k in seen if k[0] == dll)][0])[0].lower() + ".lib"
        path = find_lib(lib)
        if not path:
            print("  %s: no toolchain library (%s)" % (dll, lib))
            continue
        have = short_imports(open(path, "rb").read())
        data = open(path, "rb").read()
        names = {n: h for (d, n), (_, h) in seen.items() if d == dll}
        missing = [n for n in names if (dll, n) not in have]
        if missing:
            print("  %s: not in %s: %s" % (dll, lib, missing))
            continue
        old = {n: struct.unpack_from("<H", data, have[(dll, n)])[0] for n in names}
        diff = sum(1 for n in names if old[n] != names[n])
        print("  %-14s %-14s %3d imports, %3d hints differ" % (dll, lib, len(names), diff))
        if diff:
            libs[lib] = dict(dll=seen[next(k for k in seen if k[0] == dll)][0], hints=dict(sorted(names.items())))
    man = dict(source="retail %s import directories (names and hints only)" % retail.VERSION,
               note="hints of the retail import libraries (Implib710 2179) that the toolchain's 2002 Platform SDK "
                    "libraries do not have; tools/layout/import_hints.py writes them into copies of those libraries",
               libraries=libs)
    with open(MANIFEST, "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("-> %s (%d libraries)" % (MANIFEST, len(libs)))


def make_libraries(outdir):
    """write the hint libraries into outdir (if the manifest exists); returns outdir or None"""
    if not os.path.exists(MANIFEST):
        return None
    with _LOCK:
        if outdir not in _DONE:
            _make(outdir)
            _DONE.add(outdir)
    return outdir


def _make(outdir):
    man = json.load(open(MANIFEST))
    os.makedirs(outdir, exist_ok=True)
    stamp = os.path.getmtime(MANIFEST)
    for lib, spec in man["libraries"].items():
        dst = os.path.join(outdir, lib)
        if os.path.exists(dst) and os.path.getmtime(dst) >= stamp:
            continue
        data = bytearray(open(find_lib(lib), "rb").read())
        have = short_imports(bytes(data))
        dll = spec["dll"].upper()
        for name, hint in spec["hints"].items():
            struct.pack_into("<H", data, have[(dll, name)], hint)
        fd, tmp = tempfile.mkstemp(dir=outdir, suffix=".tmp")
        with os.fdopen(fd, "wb") as f:
            f.write(data)
        try:
            os.replace(tmp, dst)
        except PermissionError:   # another process wrote (and may be reading) it
            os.remove(tmp)
            if not os.path.exists(dst):
                raise


def check(outdir):
    man = json.load(open(MANIFEST))
    bad = 0
    for lib, spec in man["libraries"].items():
        have = short_imports(open(os.path.join(outdir, lib), "rb").read())
        data = open(os.path.join(outdir, lib), "rb").read()
        for name, hint in spec["hints"].items():
            h = struct.unpack_from("<H", data, have[(spec["dll"].upper(), name)])[0]
            if h != hint:
                bad += 1
                print("  %s %s: %d (manifest %d)" % (lib, name, h, hint))
    print("%d hints differ" % bad)
    return bad == 0


if __name__ == "__main__":
    a = sys.argv[1:]
    if a[:1] == ["derive"]:
        derive()
    elif a[:1] == ["check"]:
        d = a[1] if len(a) > 1 else os.path.join(ROOT, "build", os.environ.get("VC7_TAG", "vc7"), "implib", "hints")
        make_libraries(d)
        sys.exit(0 if check(d) else 1)
    else:
        sys.exit(__doc__)

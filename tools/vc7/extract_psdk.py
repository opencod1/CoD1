"""Extract the Platform SDK that VS .NET 2002 embeds in VS_SETUP.MSI, without installing anything.

The VC7 compiler, CRT headers and CRT libs are loose files on the disc
(PROGRAM FILES/MICROSOFT VISUAL STUDIO .NET/VC7/...). The Platform SDK (windows.h,
user32.lib, opengl32.lib, ...) is not: it ships as merge-module cabinets stored as
streams inside VS_SETUP.MSI. This script reads the MSI tables with msilib, pulls the
cabinet streams out of the OLE compound file with a small reader, expands them with
the stock Windows expand.exe and renames each file from its File-table key to its
real path under the MSI directory tree.

usage: python extract_psdk.py <VS_SETUP.MSI> <outdir> [path-filter-substring]
"""
import os, re, shutil, struct, subprocess, sys, tempfile, warnings
warnings.filterwarnings("ignore")
import msilib

MSI, OUT = sys.argv[1], sys.argv[2]
FILT = (sys.argv[3] if len(sys.argv) > 3 else "PlatformSDK").lower()


def q(db, sql, n):
    v = db.OpenView(sql)
    v.Execute(None)
    rows = []
    while True:
        r = v.Fetch()
        if r is None:
            break
        rows.append([r.GetString(i) for i in range(1, n + 1)])
    v.Close()
    return rows


# ---------------- OLE compound file reader (enough for MSI streams) ----------------
class CFB:
    def __init__(self, path):
        self.f = open(path, "rb")
        h = self.f.read(512)
        assert h[:8] == b"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1"
        self.ss = 1 << struct.unpack_from("<H", h, 0x1E)[0]
        self.mss = 1 << struct.unpack_from("<H", h, 0x20)[0]
        nfat, dir0 = struct.unpack_from("<II", h, 0x2C)
        self.cutoff, mf0, nmf, dif0, ndif = struct.unpack_from("<IIIII", h, 0x38)
        difat = list(struct.unpack_from("<109I", h, 0x4C))
        s = dif0
        for _ in range(ndif):
            d = self.sec(s)
            vals = struct.unpack("<%dI" % (self.ss // 4), d)
            difat += vals[:-1]
            s = vals[-1]
        self.fat = []
        for s in difat[:nfat]:
            self.fat += struct.unpack("<%dI" % (self.ss // 4), self.sec(s))
        dirdata = self.chain(dir0)
        self.ents = []
        for i in range(0, len(dirdata), 128):
            e = dirdata[i:i + 128]
            nl = struct.unpack_from("<H", e, 0x40)[0]
            name = e[:max(0, nl - 2)].decode("utf-16-le", "replace")
            typ = e[0x42]
            start, size = struct.unpack_from("<II", e, 0x74)
            self.ents.append((name, typ, start, size))
        root = self.ents[0]
        self.ministream = self.chain(root[2])
        self.minifat = []
        if nmf:
            d = self.chain(mf0)
            self.minifat = list(struct.unpack("<%dI" % (len(d) // 4), d))

    def sec(self, s):
        self.f.seek((s + 1) * self.ss)
        return self.f.read(self.ss)

    def chain(self, s):
        out = []
        while s < 0xFFFFFFFA:
            out.append(self.sec(s))
            s = self.fat[s]
        return b"".join(out)

    def read(self, name):
        for n, typ, start, size in self.ents:
            if n == name and typ == 2:
                if size < self.cutoff:
                    out = []
                    s = start
                    while s < 0xFFFFFFFA:
                        out.append(self.ministream[s * self.mss:(s + 1) * self.mss])
                        s = self.minifat[s]
                    return b"".join(out)[:size]
                return self.chain(start)[:size]
        raise KeyError(name)


CH = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._"


def msi_name(enc):
    out = []
    for c in enc:
        o = ord(c)
        if 0x3800 <= o < 0x4800:
            o -= 0x3800
            out.append(CH[o & 0x3F])
            out.append(CH[(o >> 6) & 0x3F])
        elif 0x4800 <= o < 0x4840:
            out.append(CH[o - 0x4800])
        elif o == 0x4840:
            out.append("!")
        else:
            out.append(c)
    return "".join(out)


def longname(s):
    s = s.split("|")[-1]
    return s


def main():
    db = msilib.OpenDatabase(MSI, msilib.MSIDBOPEN_READONLY)
    dirs = {d: (p, longname(dd.split(":")[0])) for d, p, dd in
            q(db, "SELECT Directory, Directory_Parent, DefaultDir FROM Directory", 3)}
    comps = {c: d for c, d in q(db, "SELECT Component, Directory_ FROM Component", 2)}
    media = [(int(d), int(l), c) for d, l, c in q(db, "SELECT DiskId, LastSequence, Cabinet FROM Media", 3)]
    media.sort(key=lambda m: m[1])

    def dpath(d, depth=0):
        if d not in dirs or depth > 50:
            return ""
        p, name = dirs[d]
        if not p or p == d:
            base = ""
        else:
            base = dpath(p, depth + 1)
        if name in (".", "SourceDir"):
            return base
        return os.path.join(base, name) if base else name

    files = q(db, "SELECT File, Component_, FileName, Sequence FROM File", 4)
    want = {}
    for fk, comp, fn, seq in files:
        p = os.path.join(dpath(comps.get(comp, "")), longname(fn))
        if FILT in p.lower():
            cab = None
            for d, last, c in media:
                if int(seq) <= last:
                    cab = c
                    break
            want[fk] = (p, cab)
    cabs = sorted({c for p, c in want.values() if c})
    print("files wanted:", len(want), "from cabinets:", cabs)
    cfb = CFB(MSI)
    names = {msi_name(n): n for n, t, s, z in cfb.ents}
    tmp = tempfile.mkdtemp(prefix="psdk_", dir=OUT if os.path.isdir(OUT) else None)
    for cab in cabs:
        if not cab.startswith("#"):
            print("  external cabinet (not embedded), skipped:", cab)
            continue
        stream = cab[1:]
        data = cfb.read(names[stream])
        cp = os.path.join(tmp, stream + ".cab")
        open(cp, "wb").write(data)
        xd = os.path.join(tmp, stream)
        os.makedirs(xd, exist_ok=True)
        subprocess.run(["expand.exe", cp, "-F:*", xd], stdout=subprocess.DEVNULL, check=True)
        os.remove(cp)
    ok = miss = 0
    index = {}
    for root, _, fs in os.walk(tmp):
        for f in fs:
            index[f.lower()] = os.path.join(root, f)
    for fk, (p, cab) in want.items():
        src = index.get(fk.lower())
        if not src:
            miss += 1
            continue
        dst = os.path.join(OUT, p)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.move(src, dst)
        ok += 1
    print("placed", ok, "missing", miss)


main()

"""Section contributions of a VC7 link from its PDB (MSF 7.00, DBI stream): every object's piece of
.text/.rdata/.data/.bss with address, size, characteristics (alignment) and module (object) name.

usage: python tools/layout/pdb_contribs.py <pdb> [--sec N] [--range 0xLO 0xHI] [--base 0x400000]
       (as a module: contribs(pdb) -> [(section, offset, size, characteristics, module, objfile)])
Section numbers are 1-based as in the map (0001 = .text, 0002 = .rdata, 0003 = .data). Addresses
are printed as VA when --vas is given 'auto' (computed from the map's section starts: pass --map)."""
import argparse
import re
import struct
import sys


def read_msf(path):
    data = open(path, "rb").read()
    assert data.startswith(b"Microsoft C/C++ MSF 7.00\r\n\x1aDS"), "not MSF 7.00"
    bs, fpm, nblocks, dirsize, unk, dirmap = struct.unpack_from("<6I", data, 32)
    nd = (dirsize + bs - 1) // bs
    # the block at BlockMapAddr lists the directory's blocks
    dirblocks = list(struct.unpack_from("<%dI" % nd, data, dirmap * bs))
    d = b"".join(data[b * bs:(b + 1) * bs] for b in dirblocks)[:dirsize]
    ns = struct.unpack_from("<I", d, 0)[0]
    sizes = struct.unpack_from("<%dI" % ns, d, 4)
    pos = 4 + 4 * ns
    streams = []
    for s in sizes:
        if s == 0xFFFFFFFF:
            streams.append(b"")
            continue
        n = (s + bs - 1) // bs
        blocks = struct.unpack_from("<%dI" % n, d, pos)
        pos += 4 * n
        streams.append(b"".join(data[b * bs:(b + 1) * bs] for b in blocks)[:s])
    return streams


def contribs(path):
    st = read_msf(path)
    dbi = st[3]
    (sig, ver, age, gsi, bld, psi, pdbdll, symrec, pdbrbld, modsize, secconsize, secmapsize,
     filesize, tsmapsize, mfcidx, dbghdrsize, ecsize, flags, machine, pad) = struct.unpack_from("<iIIHHHHHHiiiiiIiiHHI", dbi, 0)
    pos = 64
    mods = []
    end = pos + modsize
    while pos < end:
        # ModInfo: unused u32, SectionContrib (28), flags u16, stream u16, symbytes u32, c11 u32, c13 u32,
        # files u16, pad u16, fileoff u32, srcname u32, pdbname u32, modname\0, objname\0, align 4
        p = pos + 4 + 28 + 2 + 2 + 4 + 4 + 4 + 2 + 2 + 4 + 4 + 4
        e1 = dbi.index(b"\0", p)
        modname = dbi[p:e1].decode("latin1")
        e2 = dbi.index(b"\0", e1 + 1)
        objname = dbi[e1 + 1:e2].decode("latin1")
        pos = (e2 + 1 + 3) & ~3
        mods.append((modname, objname))
    pos = end
    ver = struct.unpack_from("<I", dbi, pos)[0]
    pos += 4
    esz = 28 if ver == 0xF12EBA2D + 0 else 28
    if ver == 0xEFFE0000 + 20140516:
        esz = 32
    out = []
    end = 64 + modsize + secconsize
    while pos + esz <= end:
        sec, _, off, size, ch, mod = struct.unpack_from("<HHiiIH", dbi, pos)
        pos += esz
        out.append((sec, off, size, ch, mods[mod][0] if mod < len(mods) else "?", mods[mod][1] if mod < len(mods) else "?"))
    return out


def align_of(ch):
    a = (ch >> 20) & 0xF
    return 1 << (a - 1) if a else 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("pdb")
    ap.add_argument("--sec", type=int)
    ap.add_argument("--map", help="map file: print VAs")
    ap.add_argument("--range", nargs=2)
    a = ap.parse_args()
    starts = {}
    if a.map:
        txt = open(a.map, errors="replace").read()
        base = int(re.search(r"Preferred load address is ([0-9a-f]+)", txt)[1], 16)
        for m in re.finditer(r"^ (000\d):([0-9a-f]+)\s+[0-9a-f]+H\s+(\S+)", txt, re.M):
            pass
        # VA of section N = first symbol VA - its offset
        for m in re.finditer(r"^ 000(\d):([0-9a-f]+)\s+\S+\s+([0-9a-f]{8})", txt, re.M):
            s = int(m[1])
            if s not in starts:
                starts[s] = int(m[3], 16) - int(m[2], 16)
    lo, hi = (int(a.range[0], 16), int(a.range[1], 16)) if a.range else (None, None)
    for sec, off, size, ch, mod, obj in contribs(a.pdb):
        if a.sec and sec != a.sec:
            continue
        va = starts.get(sec, 0) + off
        if lo is not None and not (lo <= va < hi or lo < va + size <= hi):
            continue
        print("%04x:%08x va %08x size %6x align %2d ch %08x  %s" % (sec, off, va, size, align_of(ch), ch, mod.split("\\")[-1] + (" (" + obj.split("\\")[-1] + ")" if obj and obj != mod else "")))


if __name__ == "__main__":
    main()

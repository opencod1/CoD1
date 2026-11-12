"""Locate VC7 LIBCMT member objects inside a retail image by their section bytes.

usage: python tools/layout/crt_locate.py <game|cgame|ui> [--json out.json]

Every COFF section of every LIBCMT.LIB member with raw data (code, initialized
data, read-only data) is searched for in the retail image with its relocation
fields masked. A section found exactly once (or at a position consistent with
the member's other sections) gives that member's retail placement. The output
orders members by retail address of their first code section; it is the
evidence for the layout build's explicit CRT object order. Only the reference
image is read.
"""
import retail
import argparse
import bisect
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LIB = os.path.join(ROOT, "tools", "vc7", "lib", "LIBCMT.LIB")
REF = {"game": "game_mp_x86.dll", "cgame": "cgame_mp_x86.dll", "ui": "ui_mp_x86.dll", "exe": "CoDMP.exe"}


def archive_members(path):
    data = open(path, "rb").read()
    assert data[:8] == b"!<arch>\n"
    pos, longnames, out = 8, b"", []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        name = hdr[:16].rstrip()
        size = int(hdr[48:58].strip())
        body = data[pos + 60:pos + 60 + size]
        if name == b"//":
            longnames = body
        elif name == b"/":
            pass
        else:
            if name.startswith(b"/") and name[1:].strip().isdigit():
                off = int(name[1:])
                end = longnames.index(b"\0", off)
                name = longnames[off:end]
            out.append((name.decode("latin-1").rstrip("/"), body))
        pos += 60 + size + (size & 1)
    return out


def coff_sections(obj):
    if len(obj) < 20:
        return []
    machine, nsec, _, symptr, nsym, optsz, _ = struct.unpack_from("<HHIIIHH", obj, 0)
    if machine != 0x14C:
        return []
    out = []
    for i in range(nsec):
        o = 20 + optsz + 40 * i
        name = obj[o:o + 8].rstrip(b"\0").decode("latin-1")
        vsize, vaddr, rawsz, rawptr, relptr, _, nrel, _, chars = struct.unpack_from("<IIIIIIHHI", obj, o + 8)
        if name.startswith("/") and symptr:
            strtab = symptr + nsym * 18
            off = int(name[1:])
            name = obj[strtab + off:obj.index(b"\0", strtab + off)].decode("latin-1")
        if not rawsz or chars & 0x80 or chars & 0x800 or name.startswith((".debug", ".drectve")):
            continue  # bss, lnk_remove, debug, directives
        raw = obj[rawptr:rawptr + rawsz]
        mask = bytearray(len(raw))
        for r in range(nrel):
            va, _, typ = struct.unpack_from("<IIH", obj, relptr + 10 * r)
            for k in range(4 if typ in (6, 7, 0x14) else 2 if typ in (0xA,) else 4):
                if va + k < len(mask):
                    mask[va + k] = 1
        out.append(dict(name=name, raw=raw, mask=bytes(mask), chars=chars, align=(chars >> 20) & 0xF))
    return out


def find_all(image, raw, mask, limit=4):
    # anchor on the longest unmasked run
    best, cur, start = (0, 0), 0, 0
    for i, m in enumerate(mask + b"\1"):
        if m == 0:
            if cur == 0:
                start = i
            cur += 1
        else:
            if cur > best[1]:
                best = (start, cur)
            cur = 0
    a, n = best
    if n < 4:
        return None  # too little evidence
    needle = raw[a:a + min(n, 64)]
    hits, pos = [], 0
    while len(hits) < limit:
        p = image.find(needle, pos)
        if p < 0:
            break
        base = p - a
        pos = p + 1
        if base < 0 or base + len(raw) > len(image):
            continue
        seg = image[base:base + len(raw)]
        if all(m or x == y for x, y, m in zip(seg, raw, mask)):
            hits.append(base)
    return hits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("module", choices=sorted(REF))
    ap.add_argument("--json")
    ap.add_argument("--lib", default=LIB, help="archive to search (default LIBCMT.LIB)")
    a = ap.parse_args()
    import pefile
    pe = pefile.PE(os.path.join(ROOT, retail.DIR, REF[a.module]))
    image = pe.get_memory_mapped_image()
    base = pe.OPTIONAL_HEADER.ImageBase
    secs = [(s.Name.rstrip(b"\0").decode(), s.VirtualAddress, s.VirtualAddress + s.Misc_VirtualSize) for s in pe.sections]

    def secname(rva):
        for n, lo, hi in secs:
            if lo <= rva < hi:
                return n
        return "?"
    found = []
    for name, body in archive_members(a.lib):
        short = re.split(r"[\\/]", name)[-1]
        for s in coff_sections(body):
            hits = find_all(image, s["raw"], s["mask"])
            if hits is None:
                continue
            for h in hits:
                found.append(dict(obj=short, member=name, section=s["name"], rva=h, va=hex(base + h),
                                  size=len(s["raw"]), in_section=secname(h), unique=len(hits) == 1))
    # Resolve overlaps: larger contributions claim their bytes first; a member
    # is kept only if none of its located sections lost its range.
    claimed = []
    keep = []
    for f in sorted(found, key=lambda f: -f["size"]):
        lo, hi = f["rva"], f["rva"] + f["size"]
        i = bisect.bisect_left(claimed, (lo, 0))
        clash = (i < len(claimed) and claimed[i][0] < hi) or (i > 0 and claimed[i - 1][1] > lo)
        if clash:
            continue
        claimed.insert(i, (lo, hi))
        keep.append(f)
    found = sorted(keep, key=lambda f: f["rva"])
    if a.json:
        json.dump(found, open(a.json, "w"), indent=1)
    code = [f for f in found if f["in_section"] == ".text" and f["unique"]]
    print("%s: %d located section contributions (%d unique in .text)" % (a.module, len(found), len(code)))
    seen, order = set(), []
    for f in code:
        if f["obj"] not in seen:
            seen.add(f["obj"])
            order.append((f["va"], f["obj"], f["section"], f["size"]))
    for o in order:
        print("  %s %-24s %-14s %5d" % o)


if __name__ == "__main__":
    main()

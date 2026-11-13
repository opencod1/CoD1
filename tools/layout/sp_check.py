"""Single-player exe progress: which functions of a built CodSP.exe occur in retail CoDSP.exe.

usage: python tools/layout/sp_check.py [--exe build/vc7_sp/CodSP.exe] [--retail references/CodSP.exe]
                                    [--out build/sp/sp_check.json] [--min 16] [--files]

There is no SP function list yet, so this does not pair functions by address. Each function in the
build's linker map (its bytes up to the next map symbol, trailing int3/nop padding dropped) is turned
into a pattern with relocatable operands masked -- rel32 call/jump targets and any 32-bit value that
lies inside the image -- and searched for in the retail .text. A function is FOUND when its masked
bytes occur in retail (UNIQUE when exactly once). That is code equality up to callee/data identity,
not the MATCHED of exe_check.py.

Retail CoDSP.exe ships SafeDisc-encrypted; this needs a decrypted image (references/CodSP.exe).
"""
import argparse, collections, json, os, re, sys

import capstone, pefile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import sp_version  # noqa: E402  (the SP patch's decrypted image and data folder)
MAPLINE = re.compile(r"^\s*0001:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(f\s+)?(?:i\s+)?(\S+)\s*$")


def text_of(path):
    pe = pefile.PE(path, fast_load=True)
    if any(s.Name.rstrip(b"\0").startswith(b"stxt") for s in pe.sections):
        sys.exit("%s is SafeDisc-encrypted; pass a decrypted image with --retail" % path)
    s = pe.sections[0]
    return pe.OPTIONAL_HEADER.ImageBase, pe.OPTIONAL_HEADER.SizeOfImage, s.VirtualAddress, s.get_data()


def mask_insn(ins, lo, hi):
    """bytes of a capstone (detail) instruction with its rel32 target and any 32-bit displacement or
    immediate inside [lo, hi) as None"""
    b = list(ins.bytes)
    if b[0] in (0xE8, 0xE9) and len(b) == 5:
        b[1:5] = [None] * 4
    elif b[0] == 0x0F and len(b) == 6 and 0x80 <= b[1] <= 0x8F:
        b[2:6] = [None] * 4
    for off, size in ((ins.disp_offset, ins.disp_size), (ins.imm_offset, ins.imm_size)):
        if size == 4 and off and lo <= int.from_bytes(ins.bytes[off:off + 4], "little") < hi:
            b[off:off + 4] = [None] * 4
    return b


def map_functions(path):
    rows = []
    for line in open(path, errors="replace"):
        m = MAPLINE.match(line)
        if m:
            rows.append((int(m.group(2), 16), m.group(1), bool(m.group(3)), m.group(4)))
    rows.sort()
    out = []
    for k, (va, name, is_func, obj) in enumerate(rows):
        if is_func and k + 1 < len(rows):
            out.append((va, rows[k + 1][0], name, obj))
    # statics of the same name: name|object, and name|object#k (in address order) within one object
    count = collections.Counter(name for _, _, name, _ in out)
    in_obj = collections.Counter((name, obj) for _, _, name, obj in out)
    seen = collections.Counter()
    res = []
    for va, end, name, obj in out:
        key = name
        if count[name] > 1:
            key = "%s|%s" % (name, obj)
            if in_obj[(name, obj)] > 1:
                seen[(name, obj)] += 1
                key += "#%d" % seen[(name, obj)]
        res.append((va, end, key, obj))
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=os.path.join(ROOT, "build", "vc7_sp", "CodSP.exe"))
    ap.add_argument("--retail", default=str(sp_version.EXE))
    ap.add_argument("--out", default=os.path.join(str(sp_version.EXE_DATA), "sp_check.json"))
    ap.add_argument("--min", type=int, default=16, help="skip functions shorter than this many bytes")
    ap.add_argument("--files", action="store_true", help="print the per-object table")
    a = ap.parse_args()

    base, size, tva, code = text_of(a.exe)
    _, _, rtva, rcode = text_of(a.retail)
    lo, hi = base, base + size
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True

    def pattern(buf, va):
        parts, used = [], 0
        for ins in md.disasm(buf, va):
            parts.append(b"".join(b"." if c is None else re.escape(bytes([c])) for c in mask_insn(ins, lo, hi)))
            used += ins.size
        return b"".join(parts), used

    funcs = map_functions(os.path.splitext(a.exe)[0] + ".map")
    per_obj = collections.defaultdict(lambda: [0, 0, 0, 0])  # total, found, unique, bytes found
    rows = {}
    for va, end, name, obj in funcs:
        buf = code[va - base - tva:end - base - tva].rstrip(b"\xcc\x90")
        if len(buf) < a.min:
            continue
        pat, used = pattern(buf, va)
        st = per_obj[obj]
        st[0] += 1
        if used != len(buf):
            rows[name] = {"obj": obj, "size": len(buf), "status": "UNDECODED"}
            continue
        hits = [m.start() for m in re.finditer(pat, rcode, re.S)][:4]
        if hits:
            st[1] += 1
            st[3] += len(buf)
            if len(hits) == 1:
                st[2] += 1
        rows[name] = {"obj": obj, "size": len(buf), "status": "UNIQUE" if len(hits) == 1 else "FOUND" if hits else "MISSING",
                      "retail": ["0x%x" % (base + rtva + h) for h in hits]}

    tot = [sum(v[i] for v in per_obj.values()) for i in range(4)]
    summary = {"functions": tot[0], "found": tot[1], "unique": tot[2], "found_bytes": tot[3],
               "tree_text_bytes": sum(r["size"] for r in rows.values())}
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    json.dump({"summary": summary, "objects": {k: v for k, v in sorted(per_obj.items())}, "functions": rows},
              open(a.out, "w"), indent=1)
    if a.files:
        for obj, (t, f, u, b) in sorted(per_obj.items(), key=lambda x: x[1][1] / max(x[1][0], 1)):
            print("%-28s %4d/%4d found  (%d unique)" % (obj, f, t, u))
    print("CodSP: %d/%d functions (>= %d bytes) found in retail (%.1f%%), %d unique; %d/%d code bytes"
          % (tot[1], tot[0], a.min, 100.0 * tot[1] / max(tot[0], 1), tot[2], tot[3], summary["tree_text_bytes"]))
    print("wrote", os.path.relpath(a.out, ROOT))


if __name__ == "__main__":
    main()

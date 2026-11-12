"""CoDMP.exe historical-metadata stamping (the exe analogue of dll_layout.py --stamp / ui_metadata).

usage:
  python tools/layout/exe_metadata.py diff  [--tag TAG | --exe PATH] [--json OUT.json]
        Stamps a COPY of the linked exe in memory and prints the whole-file byte distance to retail by
        region (headers, .text, .rdata, .data, .rsrc): sizes, bytes that differ at equal offsets, first
        difference, and which header fields still differ. Nothing is written except OUT.json.
  python tools/layout/exe_metadata.py stamp [--tag TAG | --exe PATH]
        Same stamping, written in place (the link product is kept as CodMP.unstamped.exe / .pdb) ONLY
        if the stamped image is byte-identical to retail (recorded sha256); otherwise it refuses, writes
        nothing, and prints the diff summary.  `python tools/layout/exe_layout.py --build --stamp` calls it.
        Without the retail file (references/ absent, as for tools/build.py) stamp checks the stamped
        image against the recorded sha256 alone; diff needs the retail file.

What is stamped (all values from exe_layout_l1.json "historical_metadata"; no byte is copied from the
retail file, which is read for comparison only):
  * the Rich record (DanS .. Rich + key, from rich_key / rich_values) and the PE header placement
    (e_lfanew = pe_offset): the headers move as one block, the gap is zero-filled;
  * IMAGE_FILE_HEADER.TimeDateStamp and the debug directory's TimeDateStamp (timestamp);
  * the CodeView RSDS GUID and age (pdb_guid / pdb_age); the PDB path itself must already be the
    historical one (exe_layout.py links with /PDBALTPATH);
  * OPTIONAL_HEADER.CheckSum (checksum, default 0: retail's is 0).
CoDMP.exe has no export directory, no bound imports, no load config and its resource directory
TimeDateStamp is 0, so - unlike the UI DLL - there is nothing else to restore.  Everything else
(code, data, relocations-free layout, section table, directories) must come out of the native link.
"""
import retail
import argparse
import hashlib
import json
import shutil
import struct
import sys
import uuid
from pathlib import Path

import pefile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
MAIN = Path("F:/2026/opencod1-vanilla")
MANIFEST = HERE / "exe_layout_l1.json"


def resolve(rel):
    for base in (ROOT, MAIN):
        if (base / rel).exists():
            return base / rel
    return ROOT / rel


RETAIL = resolve((retail.DIR + "/CoDMP.exe"))


def metadata(manifest=MANIFEST):
    return json.loads(Path(manifest).read_text())["historical_metadata"]


def stamp_bytes(linked, meta):
    """-> (stamped bytes, metadata byte ranges of the stamped image). Raises on an unexpected format."""
    native = pefile.PE(data=linked, fast_load=True)
    native.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_DEBUG"],
                                               pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_EXPORT"]])
    if hasattr(native, "DIRECTORY_ENTRY_EXPORT"):
        raise RuntimeError("CoDMP.exe has no export directory; this image has one")
    debug = [d for d in getattr(native, "DIRECTORY_ENTRY_DEBUG", []) if d.struct.Type == 2]
    if len(debug) != 1:
        raise RuntimeError("Expected one CodeView debug directory entry")
    debug_entry = debug[0].struct.get_file_offset()
    codeview = debug[0].struct.PointerToRawData
    if linked[codeview:codeview + 4] != b"RSDS":
        raise RuntimeError("Unexpected CodeView format")
    expected = meta["pdb_path"].encode("ascii") + b"\x00"
    if linked[codeview + 24:codeview + 24 + len(expected)] != expected:
        raise RuntimeError("LINK did not retain the historical PDB path (/PDBALTPATH)")
    data = bytearray(linked)
    old = native.DOS_HEADER.e_lfanew
    new = meta["pe_offset"]
    header_end = native.sections[-1].get_file_offset() + 40
    size_of_headers = native.OPTIONAL_HEADER.SizeOfHeaders
    if new + (header_end - old) > size_of_headers:
        raise RuntimeError("PE headers do not fit at the historical offset")
    headers = bytes(data[old:header_end])
    data[0x80:size_of_headers] = bytes(size_of_headers - 0x80)
    key = meta["rich_key"]
    rich = b"".join(struct.pack("<I", v ^ key) for v in [0x536E6144, 0, 0, 0] + meta["rich_values"])
    rich += b"Rich" + struct.pack("<I", key)
    if 0x80 + len(rich) > new:
        raise RuntimeError("Rich header overlaps PE header")
    data[0x80:0x80 + len(rich)] = rich
    data[new:new + len(headers)] = headers
    struct.pack_into("<I", data, 0x3C, new)
    shift = new - old
    struct.pack_into("<I", data, new + 8, meta["timestamp"])                       # FILE_HEADER.TimeDateStamp
    checksum = native.OPTIONAL_HEADER.get_field_absolute_offset("CheckSum") + shift
    struct.pack_into("<I", data, checksum, meta.get("checksum", 0))
    struct.pack_into("<I", data, debug_entry + 4, meta["timestamp"])               # debug directory (in .rdata)
    data[codeview + 4:codeview + 20] = uuid.UUID(meta["pdb_guid"]).bytes_le
    struct.pack_into("<I", data, codeview + 20, meta["pdb_age"])
    native.close()
    ranges = {"headers": (0, size_of_headers), "debug_timestamp": (debug_entry + 4, debug_entry + 8),
              "codeview_identity": (codeview + 4, codeview + 24)}
    return bytes(data), ranges


def _fields(pe):
    out = {}
    for prefix, struct_ in (("FILE_HEADER", pe.FILE_HEADER), ("OPTIONAL_HEADER", pe.OPTIONAL_HEADER)):
        for name in struct_.__keys__:
            name = name[0]
            out[prefix + "." + name] = getattr(struct_, name)
    for i, d in enumerate(pe.OPTIONAL_HEADER.DATA_DIRECTORY):
        out["DATA_DIRECTORY[%d] %s" % (i, d.name)] = (d.VirtualAddress, d.Size)
    for i, s in enumerate(pe.sections):
        out["SECTION[%d]" % i] = (s.Name.rstrip(b"\x00").decode(), s.VirtualAddress, s.Misc_VirtualSize,
                                  s.PointerToRawData, s.SizeOfRawData, s.Characteristics)
    return out


def _region(name, tree, retail, base_tree, base_retail):
    n = min(len(tree), len(retail))
    diff = [i for i in range(n) if tree[i] != retail[i]]
    first = diff[0] if diff else (n if len(tree) != len(retail) else None)
    in_place = n - len(diff)
    return {"region": name,
            "retail_offset": "0x%x" % base_retail, "tree_offset": "0x%x" % base_tree,
            "retail_bytes": len(retail), "tree_bytes": len(tree),
            "differing_at_equal_offset": len(diff), "only_one_side": abs(len(tree) - len(retail)),
            "equal_in_place": in_place,
            "first_difference": None if first is None else "0x%x" % first}


def distance(stamped, retail_bytes):
    """whole-file byte diff of a stamped image against retail, by region"""
    tree, retail = pefile.PE(data=stamped, fast_load=True), pefile.PE(data=retail_bytes, fast_load=True)
    regions = [_region("headers", stamped[:tree.OPTIONAL_HEADER.SizeOfHeaders],
                       retail_bytes[:retail.OPTIONAL_HEADER.SizeOfHeaders], 0, 0)]
    tsec = {s.Name.rstrip(b"\x00").decode(): s for s in tree.sections}
    for s in retail.sections:
        name = s.Name.rstrip(b"\x00").decode()
        t = tsec.get(name)
        r = retail_bytes[s.PointerToRawData:s.PointerToRawData + s.SizeOfRawData]
        tb = stamped[t.PointerToRawData:t.PointerToRawData + t.SizeOfRawData] if t else b""
        reg = _region(name, tb, r, t.PointerToRawData if t else 0, s.PointerToRawData)
        reg["retail_vsize"], reg["tree_vsize"] = "0x%x" % s.Misc_VirtualSize, ("0x%x" % t.Misc_VirtualSize if t else None)
        reg["retail_va"], reg["tree_va"] = "0x%x" % s.VirtualAddress, ("0x%x" % t.VirtualAddress if t else None)
        if reg["first_difference"] is not None:
            reg["first_difference_va"] = "0x%x" % (0x400000 + s.VirtualAddress + int(reg["first_difference"], 16))
        regions.append(reg)
    tail_r = retail_bytes[max(s.PointerToRawData + s.SizeOfRawData for s in retail.sections):]
    tail_t = stamped[max(s.PointerToRawData + s.SizeOfRawData for s in tree.sections):]
    if tail_r or tail_t:
        regions.append(_region("overlay", tail_t, tail_r, 0, 0))
    ft, fr = _fields(tree), _fields(retail)
    header_fields = {k: {"retail": fr.get(k), "tree": ft.get(k)} for k in sorted(set(ft) | set(fr)) if ft.get(k) != fr.get(k)}
    n = min(len(stamped), len(retail_bytes))
    whole = sum(1 for i in range(n) if stamped[i] != retail_bytes[i])
    tree.close()
    retail.close()
    return {"file_bytes": {"retail": len(retail_bytes), "tree": len(stamped)},
            "differing_at_equal_file_offset": whole + abs(len(stamped) - len(retail_bytes)),
            "identical": stamped == retail_bytes,
            "regions": regions,
            "header_fields_differing_after_stamp": {k: [str(v["retail"]), str(v["tree"])] for k, v in header_fields.items()}}


def stamp(target, meta, retail_path=RETAIL, write=True):
    """Stamp `target` in place iff that reproduces retail exactly. Returns the diff summary dict.

    retail_path None (or a missing file): no retail comparison; the stamped image must hash to the
    recorded sha256 (meta["sha256"]) instead."""
    target = Path(target)
    linked = target.read_bytes()
    if retail_path is None or not Path(retail_path).exists():
        if not write:
            raise RuntimeError("diff needs the retail CoDMP.exe (%s)" % retail_path)
        return _stamp_recorded(target, linked, meta)
    retail_bytes = Path(retail_path).read_bytes()
    if hashlib.sha256(retail_bytes).hexdigest() != meta["sha256"]:
        raise RuntimeError("Reference does not match the recorded CoD 1.1 CoDMP.exe")
    stamped, _ = stamp_bytes(linked, meta)
    summary = distance(stamped, retail_bytes)
    summary["native_sha256"] = hashlib.sha256(linked).hexdigest()
    summary["stamped_sha256"] = hashlib.sha256(stamped).hexdigest()
    if not write:
        return summary
    if stamped != retail_bytes or summary["stamped_sha256"] != meta["sha256"]:
        summary["refused"] = "stamping alone does not reproduce retail: native payload differs (nothing written)"
        return summary
    _write(target, linked, stamped, meta)
    summary["stamped"] = True
    return summary


def _write(target, linked, stamped, meta):
    target.with_suffix(".unstamped.exe").write_bytes(linked)
    pdb = target.with_suffix(".pdb")
    if pdb.exists():
        from ui_metadata import stamp_pdb
        shutil.copy2(pdb, pdb.with_suffix(".unstamped.pdb"))
        stamp_pdb(pdb, meta)
    target.write_bytes(stamped)


def _stamp_recorded(target, linked, meta):
    """stamp without the retail file: written only if the stamped image has the recorded sha256"""
    stamped, _ = stamp_bytes(linked, meta)
    digest = hashlib.sha256(stamped).hexdigest()
    summary = {"retail_compared": False, "file_bytes": {"retail": None, "tree": len(stamped)},
               "identical": digest == meta["sha256"], "regions": [], "header_fields_differing_after_stamp": {},
               "native_sha256": hashlib.sha256(linked).hexdigest(), "stamped_sha256": digest,
               "recorded_sha256": meta["sha256"]}
    if digest != meta["sha256"]:
        summary["refused"] = ("stamped sha256 %s is not the recorded %s: native payload differs (nothing written)"
                              % (digest, meta["sha256"]))
        return summary
    _write(target, linked, stamped, meta)
    summary["stamped"] = True
    return summary


def print_summary(s):
    if s.get("retail_compared") is False:
        print("no retail file: stamped image sha256 %s, recorded %s%s"
              % (s["stamped_sha256"], s["recorded_sha256"], "  IDENTICAL" if s["identical"] else ""))
        if s.get("refused"):
            print("REFUSED:", s["refused"])
        if s.get("stamped"):
            print("stamped: image identical to the recorded original (sha256 %s)" % s["stamped_sha256"])
        return
    print("file: retail %d bytes, tree %d bytes; differing at equal file offset (after stamping): %d%s"
          % (s["file_bytes"]["retail"], s["file_bytes"]["tree"], s["differing_at_equal_file_offset"],
             "  IDENTICAL" if s["identical"] else ""))
    print("%-8s %10s %10s %12s %12s %10s  %s" % ("region", "retail", "tree", "differ@eq", "equal@eq", "len diff", "first difference"))
    for r in s["regions"]:
        first = r["first_difference"] or "-"
        if r.get("first_difference_va"):
            first += " (va %s)" % r["first_difference_va"]
        print("%-8s %10d %10d %12d %12d %10d  %s" % (r["region"], r["retail_bytes"], r["tree_bytes"],
              r["differing_at_equal_offset"], r["equal_in_place"], r["only_one_side"], first))
    if s["header_fields_differing_after_stamp"]:
        print("header fields still differing after stamping (retail | tree):")
        for k, (a, b) in s["header_fields_differing_after_stamp"].items():
            print("  %-45s %s | %s" % (k, a, b))
    if s.get("refused"):
        print("REFUSED:", s["refused"])
    if s.get("stamped"):
        print("stamped: image identical to retail (sha256 %s)" % s["stamped_sha256"])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["diff", "stamp"])
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--tag")
    g.add_argument("--exe", type=Path)
    ap.add_argument("--json", type=Path)
    ap.add_argument("--manifest", type=Path, default=MANIFEST)
    a = ap.parse_args()
    exe = a.exe if a.exe else resolve("build/" + a.tag) / "CodMP.exe"
    s = stamp(exe, metadata(a.manifest), write=a.command == "stamp")
    print_summary(s)
    if a.json:
        a.json.write_text(json.dumps(s, indent=1))
    if a.command == "stamp" and not s.get("stamped"):
        sys.exit(1)


if __name__ == "__main__":
    main()

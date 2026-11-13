"""The single-player patch the SP tools compare against.

The SP patch is COD1_SP_VERSION when set, otherwise the one line in tools/layout/SP_VERSION (1.1 when
that file is absent). There are two SP builds: 1.1 (= 1.0 = 1.2) and 1.3 (= 1.4 = 1.5). The MP tools
do not read this: they follow retail.py (COD1_VERSION / tools/layout/VERSION) as before.

What follows the SP patch:

  DLL_DIR          references/cod1-windows/<patch>: the SP DLLs (uix86, cgamex86, gamex86)
  EXE              the decrypted single-player image: references/CodSP.exe (1.1) or
                   references/CoDSP-<patch>.exe (the decrypted 1.3 image)
  PROTECTED_EXE    the SafeDisc-protected image on disk, read by exe_sp_safedisc.py for 1.1 only;
                   None for every later patch (their protected files are never read)
  versioned(path)  a data file bound to the exe's addresses: the path itself for 1.1, the same name
                   with "_<patch>" before the suffix otherwise (tools/layout/funcs_sp_1.3.json,
                   tools/layout/exe_sp_layout_1.3.json, exe_sp_storage_1.3.json, exe_sp_imports_1.3.json)
  EXE_DATA         the folder of the exe's address-keyed working data (sp_src_names*.json,
                   sp_pairs.json, sp_globals*.json, crt_locate_sp.json): build/sp for 1.1,
                   build/sp/<patch> otherwise
  metadata_key()   the DLL layout manifests' historical_metadata key: "historical_metadata" for 1.1,
                   "historical_metadata_<patch>" otherwise (the DLLs' code, data and layout are the
                   same in both patches; only the stamps differ)

The DLL function lists (tools/layout/funcs_<module>_sp.json), the DLL source-name files and the
DLL layout manifests are shared by both patches: the SP DLLs' .text is byte-identical between 1.1
and 1.3.
"""
import hashlib
import os
from pathlib import Path
import struct

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
PATCHES = ("1.1", "1.3")


def _version():
    v = os.environ.get("COD1_SP_VERSION")
    if v:
        v = v.strip()
    else:
        try:
            v = (HERE / "SP_VERSION").read_text().strip() or "1.1"
        except OSError:
            v = "1.1"
    if v not in PATCHES:
        raise SystemExit("unknown single-player patch %r (SP builds: %s)" % (v, ", ".join(PATCHES)))
    return v


VERSION = _version()
DLL_DIR = ROOT / "references" / "cod1-windows" / VERSION
EXE = ROOT / "references" / ("CodSP.exe" if VERSION == "1.1" else "CoDSP-%s.exe" % VERSION)
PROTECTED_EXE = ROOT / "references" / "cod1-windows" / "1.1" / "CoDSP.exe" if VERSION == "1.1" else None
EXE_DATA = ROOT / "build" / "sp" if VERSION == "1.1" else ROOT / "build" / "sp" / VERSION


def versioned(path):
    """path for 1.1; the same name with "_<patch>" before the suffix for a later patch"""
    path = Path(path)
    return path if VERSION == "1.1" else path.with_name("%s_%s%s" % (path.stem, VERSION, path.suffix))


def dll(name):
    """the retail SP DLL of this patch (name: uix86.dll, cgamex86.dll, gamex86.dll)"""
    return DLL_DIR / name


def metadata_key():
    return "historical_metadata" if VERSION == "1.1" else "historical_metadata_" + VERSION


def metadata(manifest):
    """a DLL layout manifest's historical metadata for this patch (None when not recorded)"""
    return manifest.get(metadata_key())


def image_metadata(reference, dll=True):
    """historical metadata from a retail image's headers: Rich record, timestamps, CodeView identity
    (stamps only; no code or data). A DLL's also records its export timestamp and the file's SHA-256
    (ui_metadata.normalize checks the reference against it); the executable's has neither, as
    exe_sp_layout.json's historical_metadata."""
    import uuid
    import pefile
    data = Path(reference).read_bytes()
    pe = pefile.PE(data=data, fast_load=not dll)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_DEBUG"]])
    lfanew = pe.DOS_HEADER.e_lfanew
    rich = data.index(b"Rich", 0x80, lfanew)
    key = struct.unpack_from("<I", data, rich + 4)[0]
    words = [struct.unpack_from("<I", data, o)[0] ^ key for o in range(0x80, rich, 4)]
    if words[:4] != [0x536E6144, 0, 0, 0]:
        raise RuntimeError("unexpected Rich header")
    debug = pe.DIRECTORY_ENTRY_DEBUG[0].struct
    cv = debug.PointerToRawData
    if data[cv:cv + 4] != b"RSDS":
        raise RuntimeError("unexpected CodeView record")
    meta = dict(pe_offset=lfanew, rich_key=key, rich_values=words[4:], timestamp=pe.FILE_HEADER.TimeDateStamp)
    if dll:
        meta["export_timestamp"] = pe.DIRECTORY_ENTRY_EXPORT.struct.TimeDateStamp
    meta.update(pdb_guid=str(uuid.UUID(bytes_le=data[cv + 4:cv + 20])), pdb_age=struct.unpack_from("<I", data, cv + 20)[0],
                pdb_path=data[cv + 24:data.index(b"\0", cv + 24)].decode("ascii"))
    if dll:
        meta["sha256"] = hashlib.sha256(data).hexdigest()
    pe.close()
    return meta


if __name__ == "__main__":
    print("SP patch %s: DLLs %s, exe %s" % (VERSION, DLL_DIR.relative_to(ROOT), EXE.relative_to(ROOT)))

"""Restore recorded historical metadata, only after native payload verification.

No executable instructions, initialized game/CRT data or relocations are patched.
The retail file is used for comparison only. All stamp values come from the
checked-in layout manifest; no reference bytes are copied to either output.
"""
import hashlib
import math
from pathlib import Path
import shutil
import struct
import uuid

import pefile


def stamp_pdb(path, metadata):
    """Update MSF7 Info/DBI identities without touching symbols or line tables."""
    data = bytearray(path.read_bytes())
    if not data.startswith(b"Microsoft C/C++ MSF 7.00\r\n\x1aDS\x00\x00\x00"):
        raise RuntimeError("Unsupported PDB container")
    page_size, _, _, directory_size, _, blockmap = struct.unpack_from("<6I", data, 32)
    pages = math.ceil(directory_size / page_size)
    directory_blocks = struct.unpack_from("<%dI" % pages, data, blockmap * page_size)
    directory = b"".join(data[b * page_size:(b + 1) * page_size] for b in directory_blocks)[:directory_size]
    count = struct.unpack_from("<I", directory)[0]
    sizes = struct.unpack_from("<%dI" % count, directory, 4)
    cursor, streams = 4 + count * 4, []
    for size in sizes:
        n = 0 if size == 0xFFFFFFFF else math.ceil(size / page_size)
        streams.append(struct.unpack_from("<%dI" % n, directory, cursor))
        cursor += 4 * n

    def write(stream, offset, value):
        if offset + len(value) > sizes[stream]:
            raise RuntimeError("Truncated PDB identity stream")
        for i, byte in enumerate(value):
            block, within = divmod(offset + i, page_size)
            data[streams[stream][block] * page_size + within] = byte

    write(1, 4, struct.pack("<II", metadata["timestamp"], metadata["pdb_age"]) + uuid.UUID(metadata["pdb_guid"]).bytes_le)
    write(3, 8, struct.pack("<I", metadata["pdb_age"]))
    path.write_bytes(data)


def normalize(target, reference, metadata):
    """Stamp `target` in place with the recorded metadata, only if that reproduces the original image.

    With a reference file, every section payload is first compared with it. Without one
    (reference None or a missing file: tools/build.py), nothing is read but the linked image and
    the manifest: the stamped image must then hash to the recorded sha256. Either way nothing is
    written unless the result is the original image.
    """
    linked = target.read_bytes()
    retail_bytes = None
    if reference is not None and Path(reference).exists():
        retail_bytes = Path(reference).read_bytes()
        if hashlib.sha256(retail_bytes).hexdigest() != metadata["sha256"]:
            raise RuntimeError("Reference does not match the recorded CoD 1.1 UI target")
    native = pefile.PE(data=linked)
    retail = pefile.PE(data=retail_bytes) if retail_bytes is not None else None
    debug = native.DIRECTORY_ENTRY_DEBUG[0]
    if debug.struct.Type != 2 or linked[debug.struct.PointerToRawData:debug.struct.PointerToRawData + 4] != b"RSDS":
        raise RuntimeError("Unexpected CodeView format")
    debug_offset = debug.struct.get_file_offset()
    codeview = debug.struct.PointerToRawData
    export = native.DIRECTORY_ENTRY_EXPORT.struct.get_file_offset()
    expected = metadata["pdb_path"].encode("ascii") + b"\x00"
    if linked[codeview + 24:codeview + 24 + len(expected)] != expected:
        raise RuntimeError("LINK did not retain the historical PDB path")
    allowed = set(range(debug_offset + 4, debug_offset + 8))
    allowed.update(range(codeview + 4, codeview + 24))
    allowed.update(range(export + 4, export + 8))
    sections = []
    if retail is not None and len(native.sections) != len(retail.sections):
        raise RuntimeError("Section count changed")
    for a, b in zip(native.sections, retail.sections) if retail is not None else ():
        if (a.Name, a.VirtualAddress, a.Misc_VirtualSize, a.PointerToRawData, a.SizeOfRawData, a.Characteristics) != (b.Name, b.VirtualAddress, b.Misc_VirtualSize, b.PointerToRawData, b.SizeOfRawData, b.Characteristics):
            raise RuntimeError("Section layout changed")
        differences = [a.PointerToRawData + i for i, (x, y) in enumerate(zip(a.get_data(), b.get_data())) if x != y]
        unexpected = set(differences) - allowed
        if unexpected:
            raise RuntimeError("Native payload differs at " + str(sorted(unexpected)[:10]))
        sections.append(dict(name=a.Name.rstrip(b"\x00").decode(), bytes=a.SizeOfRawData, differing_bytes_before_stamp=len(differences)))

    data = bytearray(linked)
    old = native.DOS_HEADER.e_lfanew
    new = metadata["pe_offset"]
    header_end = native.sections[-1].get_file_offset() + 40
    headers = data[old:header_end]
    data[0x80:native.OPTIONAL_HEADER.SizeOfHeaders] = bytes(native.OPTIONAL_HEADER.SizeOfHeaders - 0x80)
    key = metadata["rich_key"]
    rich = b"".join(struct.pack("<I", v ^ key) for v in [0x536E6144, 0, 0, 0] + metadata["rich_values"])
    rich += b"Rich" + struct.pack("<I", key)
    if 0x80 + len(rich) > new:
        raise RuntimeError("Rich header overlaps PE header")
    data[0x80:0x80 + len(rich)] = rich
    data[new:new + len(headers)] = headers
    struct.pack_into("<I", data, 0x3C, new)
    struct.pack_into("<I", data, new + 8, metadata["timestamp"])
    struct.pack_into("<I", data, debug_offset + 4, metadata["timestamp"])
    data[codeview + 4:codeview + 20] = uuid.UUID(metadata["pdb_guid"]).bytes_le
    struct.pack_into("<I", data, codeview + 20, metadata["pdb_age"])
    struct.pack_into("<I", data, export + 4, metadata["export_timestamp"])
    native.close()
    if retail is not None:
        retail.close()
    digest = hashlib.sha256(data).hexdigest()
    if retail_bytes is None and digest != metadata["sha256"]:
        raise RuntimeError("Stamped image sha256 %s is not the recorded %s: the native payload differs "
                           "(nothing written)" % (digest, metadata["sha256"]))
    if retail_bytes is not None and (bytes(data) != retail_bytes or digest != metadata["sha256"]):
        differences = [i for i, (a, b) in enumerate(zip(data, retail_bytes)) if a != b]
        raise RuntimeError("Metadata recipe did not reproduce the whole image: " + str(differences[:20]))
    target.with_suffix(".unstamped.dll").write_bytes(linked)
    pdb = target.with_suffix(".pdb")
    shutil.copy2(pdb, pdb.with_suffix(".unstamped.pdb"))
    stamp_pdb(pdb, metadata)
    target.write_bytes(data)
    return dict(sections=sections, native_sha256=hashlib.sha256(linked).hexdigest(),
                final_sha256=digest, file_bytes=len(data), whole_image_identical=True,
                metadata_normalized=True, native_payload_identical=True,
                compared_with_reference=retail_bytes is not None)

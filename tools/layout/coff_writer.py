"""Minimal i386 COFF object writer (sections, relocations, symbols) for generated link inputs.

Used by exe_imports.py to emit import descriptors, lookup/address tables, hint/name entries and
import thunks as ordinary objects, so their order on LINK's command line fixes their layout.
"""
import struct

IMAGE_REL_I386_DIR32 = 0x0006
IMAGE_REL_I386_DIR32NB = 0x0007

SCN_CODE = 0x00000020
SCN_IDATA = 0x00000040
SCN_EXECUTE = 0x20000000
SCN_READ = 0x40000000
SCN_WRITE = 0x80000000
ALIGN = {1: 0x00100000, 2: 0x00200000, 4: 0x00300000, 8: 0x00400000, 16: 0x00500000}

SYM_EXTERNAL = 2
SYM_STATIC = 3


class Section:
    def __init__(self, name, characteristics, align):
        self.name = name
        self.characteristics = characteristics | ALIGN[align]
        self.data = bytearray()
        self.relocs = []      # (offset, symbol name, type)

    def emit(self, raw):
        offset = len(self.data)
        self.data += raw
        return offset

    def reloc(self, offset, symbol, kind):
        self.relocs.append((offset, symbol, kind))


class Object:
    def __init__(self):
        self.sections = []
        self.symbols = []     # [name, value, section index (1-based, 0 = undefined), type, class]
        self.index = {}

    def section(self, name, characteristics, align):
        s = Section(name, characteristics, align)
        self.sections.append(s)
        return s

    def define(self, name, section, value, function=False, external=True):
        if name in self.index:
            raise ValueError("symbol defined twice: " + name)
        self.index[name] = len(self.symbols)
        self.symbols.append([name, value, self.sections.index(section) + 1, 0x20 if function else 0,
                             SYM_EXTERNAL if external else SYM_STATIC])

    def symbol(self, name):
        """index of `name`, adding an undefined external reference if new"""
        if name not in self.index:
            self.index[name] = len(self.symbols)
            self.symbols.append([name, 0, 0, 0, SYM_EXTERNAL])
        return self.index[name]

    def write(self, path):
        for s in self.sections:
            for offset, name, kind in s.relocs:
                self.symbol(name)
        strings = bytearray()
        header_size = 20 + 40 * len(self.sections)
        pos = header_size
        layout = []
        for s in self.sections:
            raw = pos if s.data else 0
            pos += len(s.data)
            rel = pos if s.relocs else 0
            pos += 10 * len(s.relocs)
            layout.append((raw, rel))
        symtab = pos
        out = bytearray(struct.pack("<HHIIIHH", 0x14C, len(self.sections), 0, symtab, len(self.symbols), 0, 0))
        for s, (raw, rel) in zip(self.sections, layout):
            name = s.name.encode("ascii")
            if len(name) > 8:
                offset = 4 + len(strings)
                strings.extend(name + b"\0")
                name = ("/%d" % offset).encode("ascii")
            out += name.ljust(8, b"\0")
            out += struct.pack("<IIIIIIHHI", 0, 0, len(s.data), raw, rel, 0, len(s.relocs), 0, s.characteristics)
        for s in self.sections:
            out += s.data
            for offset, name, kind in s.relocs:
                out += struct.pack("<IIH", offset, self.index[name], kind)
        assert len(out) == symtab
        for name, value, section, typ, cls in self.symbols:
            raw = name.encode("ascii")
            if len(raw) <= 8:
                field = raw.ljust(8, b"\0")
            else:
                field = struct.pack("<II", 0, 4 + len(strings))
                strings.extend(raw + b"\0")
            out += field + struct.pack("<IhHBB", value, section, typ, cls, 0)
        out += struct.pack("<I", 4 + len(strings)) + strings
        with open(path, "wb") as f:
            f.write(out)

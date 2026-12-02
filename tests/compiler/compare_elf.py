#!/usr/bin/env python3
"""Compares two ELF relocatable objects as plan 0.2:E2.T1's decision 3
defines a match: the header's e_machine and e_flags; each section's type, flags, entry size, size and bytes;
every relocation section's type, flags and entry size, and every
relocation, by offset, type, the symbol or section it names, and
addend; and every named symbol's binding, type, size, section and value.
Section order, section symbols and .llvm_addrsig may differ.

Usage: compare_elf.py EXPECTED.o ACTUAL.o [--without SECTION]... [--local-as-section]
  --without: leave a section (and its relocations) out
  --local-as-section: read a relocation against a local symbol as one
  against its section, the symbol's value added (RISC-V's GNU as keeps
  the symbol, ptasm the section: plan 0.2:E2.T2's known deviation), and
  leave out the .L symbols the reference keeps only for that
Standard-library Python only.
"""

import struct
import sys

IGNORED = {"", ".symtab", ".strtab", ".shstrtab", ".llvm_addrsig"}
LOCAL_AS_SECTION = False


class Elf:
    def __init__(self, path):
        with open(path, "rb") as handle:
            self.data = handle.read()
        if self.data[:4] != b"\x7fELF":
            sys.exit(f"{path}: not an ELF file")
        self.is64 = self.data[4] == 2
        self.order = "<" if self.data[5] == 1 else ">"
        if self.is64:
            fields = struct.unpack_from(self.order + "16xHHIQQQIHHHHHH", self.data, 0)
            shoff, shentsize, shnum, shstrndx = fields[5], fields[10], fields[11], fields[12]
        else:
            fields = struct.unpack_from(self.order + "16xHHIIIIIHHHHHH", self.data, 0)
            shoff, shentsize, shnum, shstrndx = fields[5], fields[10], fields[11], fields[12]
        self.machine, self.flags = fields[1], fields[6]  # e_machine, e_flags
        self.sections = []
        for index in range(shnum):
            at = shoff + index * shentsize
            if self.is64:
                name, kind, flags, _, offset, size, link, info, align, entsize = struct.unpack_from(
                    self.order + "IIQQQQIIQQ", self.data, at)
            else:
                name, kind, flags, _, offset, size, link, info, align, entsize = struct.unpack_from(
                    self.order + "IIIIIIIIII", self.data, at)
            self.sections.append({"name_offset": name, "type": kind, "flags": flags, "offset": offset,
                                  "size": size, "link": link, "info": info, "entsize": entsize})
        names = self.sections[shstrndx]
        for section in self.sections:
            section["name"] = self.string(names, section["name_offset"])
        self.symbols = self.read_symbols()

    def string(self, table, offset):
        start = table["offset"] + offset
        return self.data[start:self.data.index(b"\0", start)].decode()

    def bytes_of(self, section):
        if section["type"] == 8:  # SHT_NOBITS
            return b""
        return self.data[section["offset"]:section["offset"] + section["size"]]

    def read_symbols(self):
        symtab = next((s for s in self.sections if s["type"] == 2), None)
        if symtab is None:
            return []
        strtab = self.sections[symtab["link"]]
        size = 24 if self.is64 else 16
        result = []
        for at in range(symtab["offset"], symtab["offset"] + symtab["size"], size):
            if self.is64:
                name, info, _, shndx, value, symsize = struct.unpack_from(self.order + "IBBHQQ", self.data, at)
            else:
                name, value, symsize, info, _, shndx = struct.unpack_from(self.order + "IIIBBH", self.data, at)
            result.append({"name": self.string(strtab, name), "bind": info >> 4, "type": info & 0xF,
                           "shndx": shndx, "value": value, "size": symsize})
        return result

    def section_name(self, shndx):
        special = {0: "UND", 0xFFF1: "ABS", 0xFFF2: "COM"}
        return special.get(shndx, self.sections[shndx]["name"] if shndx < len(self.sections) else str(shndx))

    def target(self, symbol_index):
        symbol = self.symbols[symbol_index]
        if symbol["type"] == 3:  # STT_SECTION: by its section's name
            return "section " + self.section_name(symbol["shndx"])
        return symbol["name"]

    def relocations(self):
        """{section name: sorted [(offset, type, target, addend)]}"""
        result = {}
        for section in self.sections:
            if section["type"] not in (4, 9):  # SHT_RELA, SHT_REL
                continue
            rela = section["type"] == 4
            size = (24 if rela else 16) if self.is64 else (12 if rela else 8)
            entries = []
            for at in range(section["offset"], section["offset"] + section["size"], size):
                if self.is64:
                    offset, info = struct.unpack_from(self.order + "QQ", self.data, at)
                    symbol, kind = info >> 32, info & 0xFFFFFFFF
                    addend = struct.unpack_from(self.order + "q", self.data, at + 16)[0] if rela else 0
                else:
                    offset, info = struct.unpack_from(self.order + "II", self.data, at)
                    symbol, kind = info >> 8, info & 0xFF
                    addend = struct.unpack_from(self.order + "i", self.data, at + 8)[0] if rela else 0
                target = self.target(symbol)
                named = self.symbols[symbol] if symbol < len(self.symbols) else None
                if (LOCAL_AS_SECTION and rela and named and named["bind"] == 0 and named["type"] in (0, 1, 2)
                        and 0 < named["shndx"] < 0xFF00):
                    target = "section " + self.section_name(named["shndx"])
                    addend += named["value"]
                entries.append((offset, kind, target, addend))
            result[self.sections[section["info"]]["name"]] = sorted(entries)
        return result

    def named_symbols(self):
        return sorted((s["name"], s["bind"], s["type"], s["size"], self.section_name(s["shndx"]), s["value"])
                      for s in self.symbols if s["name"] and s["type"] != 3
                      and not (LOCAL_AS_SECTION and s["bind"] == 0 and s["name"].startswith(".L")))


def main():
    global LOCAL_AS_SECTION
    arguments = sys.argv[1:]
    if "--local-as-section" in arguments:
        LOCAL_AS_SECTION = True
        arguments.remove("--local-as-section")
    for index, argument in enumerate(arguments[:-1]):
        if argument == "--without":
            IGNORED.add(arguments[index + 1])
            IGNORED.add(".rela" + arguments[index + 1])
    expected, actual = Elf(arguments[0]), Elf(arguments[1])
    problems = []
    for key in ("machine", "flags"):  # the header's e_machine and e_flags (plan 0.2:E4.A11)
        if getattr(expected, key) != getattr(actual, key):
            problems.append(f"header: e_{key} {getattr(expected, key):#x} expected, {getattr(actual, key):#x} got")
    wanted = {s["name"]: s for s in expected.sections if s["name"] not in IGNORED and s["type"] not in (4, 9)}
    got = {s["name"]: s for s in actual.sections if s["name"] not in IGNORED and s["type"] not in (4, 9)}
    for name in sorted(set(wanted) | set(got)):
        if name not in got or name not in wanted:
            problems.append(f"section {name}: only in {'the reference' if name in wanted else 'ptasm'}")
            continue
        for key in ("type", "flags", "entsize", "size"):
            if wanted[name][key] != got[name][key]:
                problems.append(f"section {name}: {key} {wanted[name][key]:#x} expected, {got[name][key]:#x} got")
        if expected.bytes_of(wanted[name]) != actual.bytes_of(got[name]):
            a, b = expected.bytes_of(wanted[name]), actual.bytes_of(got[name])
            at = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), min(len(a), len(b)))
            problems.append(f"section {name}: bytes differ at offset {at:#x}")
    # Relocation sections' own headers (plan 0.2:E4.A12: SHF_INFO_LINK);
    # which entries they hold is compared below.
    wanted_headers = {s["name"]: s for s in expected.sections if s["name"] not in IGNORED and s["type"] in (4, 9)}
    got_headers = {s["name"]: s for s in actual.sections if s["name"] not in IGNORED and s["type"] in (4, 9)}
    for name in sorted(set(wanted_headers) & set(got_headers)):
        for key in ("type", "flags", "entsize"):
            if wanted_headers[name][key] != got_headers[name][key]:
                problems.append(f"section {name}: {key} {wanted_headers[name][key]:#x} expected, "
                                f"{got_headers[name][key]:#x} got")
    wanted_relocations = {k: v for k, v in expected.relocations().items() if k not in IGNORED}
    got_relocations = {k: v for k, v in actual.relocations().items() if k not in IGNORED}
    for name in sorted(set(wanted_relocations) | set(got_relocations)):
        a, b = wanted_relocations.get(name, []), got_relocations.get(name, [])
        for entry in sorted(set(a) - set(b)):
            problems.append(f"relocation in {name} missing: {entry}")
        for entry in sorted(set(b) - set(a)):
            problems.append(f"relocation in {name} not expected: {entry}")
    a, b = expected.named_symbols(), actual.named_symbols()
    for entry in sorted(set(a) - set(b)):
        problems.append(f"symbol missing: {entry}")
    for entry in sorted(set(b) - set(a)):
        problems.append(f"symbol not expected: {entry}")
    for problem in problems:
        print(problem)
    if problems:
        sys.exit(1)
    print(f"match: {len(wanted)} sections, {sum(len(v) for v in wanted_relocations.values())} relocations, "
          f"{len(a)} symbols")


if __name__ == "__main__":
    main()

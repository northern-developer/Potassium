#!/usr/bin/env python3
"""Two decodetree files decode the same words to the same instructions
(plan 0.3:E18.T57): ptsim's insns.decode against QEMU's own.

Usage: decode_check.py OURS THEIRS OBJECT...
       decode_check.py --short OURS16 THEIRS16 OBJECT...

With --short (plan 0.3:E20.T96), RISC-V's two widths: each 16-bit
instruction of the objects (the low two bits not 11; 32-bit ones are
stepped over) must first match, in file order, as groups do, ptsim's
`c_` pattern that is QEMU's pattern in RV32_C_NAMES; and every C pattern
of ptsim's must be met.

Each OBJECT is a 32-bit ELF object (ptasm's -f elf); every 4-byte word of
its executable sections must match the same pattern in both files, or none
in either (an illegal instruction, or data), and at most one of each. Reads only
what decodetree's patterns fix: argument sets, field definitions, the
formats' and the patterns' fixed bits; groups are read as their patterns.
"""

import re
import struct
import sys

FIELD = re.compile(r"^[a-zA-Z][a-zA-Z0-9_]*:s?[0-9]+$")
BITS = re.compile(r"^[01.\-]+$")


def fixed_bits(tokens, width, formats, where):
    """(mask, value) of the bits the tokens fix, and the format named."""
    mask = value = 0
    position = width
    for token in tokens:
        if token.startswith("@"):
            fmt_mask, fmt_value = formats[token[1:]]
            mask |= fmt_mask
            value |= fmt_value
        elif BITS.match(token):
            for char in token:
                position -= 1
                if char in "01":
                    mask |= 1 << position
                    value |= int(char) << position
        elif FIELD.match(token):
            position -= int(token.split(":")[1].lstrip("s"))
        # %field, &args and name=value take no bits.
    if position not in (0, width):
        raise SystemExit(f"{where}: {width - position} bits, not {width}")
    return mask, value


# QEMU's name for each C form's pattern: the instruction it expands to.
RV32_C_NAMES = {
    "c_addi4spn": "addi", "c_lw": "lw", "c_sw": "sw", "c_nop": "addi", "c_addi": "addi", "c_jal": "jal",
    "c_li": "addi", "c_addi16sp": "addi", "c_lui": "lui", "c_srli": "srli", "c_srai": "srai", "c_andi": "andi",
    "c_sub": "sub", "c_xor": "xor", "c_or": "or", "c_and": "and", "c_j": "jal", "c_beqz": "beq", "c_bnez": "bne",
    "c_slli": "slli", "c_lwsp": "lw", "c_jr": "jalr", "c_mv": "addi", "c_ebreak": "ebreak", "c_jalr": "jalr",
    "c_add": "add", "c_swsp": "sw",
}


def read_ordered(path):
    """A 16-bit decodetree file's patterns, in order: (name, mask, value)."""
    formats = {}
    patterns = []
    for number, raw in enumerate(open(path, encoding="utf-8"), 1):
        line = raw.split("#", 1)[0].strip()
        if not line or line[0] in "&%{}[]":
            continue
        tokens = line.split()
        where = f"{path}:{number}"
        if tokens[0].startswith("@"):
            formats[tokens[0][1:]] = fixed_bits(tokens[1:], 16, formats, where)
        elif not tokens[0].startswith("c64_") and tokens[0] != "addiw":  # RV64's: refused on RV32
            patterns.append((tokens[0], *fixed_bits(tokens[1:], 16, formats, where)))
    return patterns


def short_words(path):
    """Every 16-bit instruction of an ELF32 object's executable sections."""
    words = dict(code_words(path, raw=True))
    for start, code in words.items():
        at = 0
        while at + 2 <= len(code):
            half, = struct.unpack_from("<H", code, at)
            if half == 0:  # the illegal instruction (padding): trans_ refuses it
                at += 2
                continue
            if half & 3 == 3:
                at += 4
                continue
            yield start + at, half
            at += 2


def first(patterns, word):
    return next((name for name, mask, value in patterns if word & mask == value), None)


def check_short(argv):
    ours, theirs = read_ordered(argv[0]), read_ordered(argv[1])
    failures = checked = 0
    met = set()
    for path in argv[2:]:
        for at, word in short_words(path):
            mine, qemu = first(ours, word), first(theirs, word)
            checked += 1
            met.add(mine)
            if mine is None or RV32_C_NAMES.get(mine) != qemu:
                failures += 1
                print(f"{path}+{at:#x}: {word:#06x}: ptsim's {mine}, QEMU's {qemu}")
    unmet = sorted({name for name, _, _ in ours} - met)
    if unmet:
        print("patterns no object has: " + ", ".join(unmet))
    print(f"{checked} instructions, {failures} decoded differently")
    return 1 if failures or unmet or not checked else 0


def read_decode(path, width=32):
    """Every pattern of a decodetree file: name -> (mask, value)."""
    formats = {}
    patterns = {}
    for number, raw in enumerate(open(path, encoding="utf-8"), 1):
        line = raw.split("#", 1)[0].strip()
        if not line or line[0] in "&%{}[]":
            continue
        tokens = line.split()
        where = f"{path}:{number}"
        if tokens[0].startswith("@"):
            formats[tokens[0][1:]] = fixed_bits(tokens[1:], width, formats, where)
        else:
            if tokens[0] in patterns:
                raise SystemExit(f"{where}: {tokens[0]} twice")
            patterns[tokens[0]] = fixed_bits(tokens[1:], width, formats, where)
    return patterns


def code_words(path, raw=False):
    """Every 4-byte word of an ELF32 object's executable sections."""
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        raise SystemExit(f"{path}: not a 32-bit ELF object")
    order = "<" if data[5] == 1 else ">"
    shoff, = struct.unpack_from(order + "I", data, 32)
    shentsize, shnum = struct.unpack_from(order + "HH", data, 46)
    for index in range(shnum):
        _, kind, flags, _, offset, size = struct.unpack_from(order + "IIIIII", data, shoff + index * shentsize)
        if kind == 1 and flags & 0x4:  # SHT_PROGBITS, SHF_EXECINSTR
            if raw:
                yield offset, data[offset:offset + size]
                continue
            for at in range(offset, offset + size - size % 4, 4):
                yield at - offset, struct.unpack_from(order + "I", data, at)[0]


def matches(patterns, word):
    return sorted(name for name, (mask, value) in patterns.items() if word & mask == value)


def main(argv):
    if len(argv) >= 5 and argv[1] == "--short":
        return check_short(argv[2:])
    if len(argv) < 4:
        raise SystemExit(__doc__)
    ours, theirs = read_decode(argv[1]), read_decode(argv[2])
    failures = checked = 0
    for path in argv[3:]:
        for at, word in code_words(path):
            mine, qemu = matches(ours, word), matches(theirs, word)
            checked += 1
            if len(mine) > 1 or mine != qemu:
                failures += 1
                print(f"{path}+{at:#x}: {word:#010x}: ptsim's {mine or 'none'}, QEMU's {qemu or 'none'}")
    print(f"{checked} words, {failures} decoded differently")
    return 1 if failures or not checked else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

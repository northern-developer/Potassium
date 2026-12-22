#!/usr/bin/env python3
"""Two decodetree files decode the same words to the same instructions
(plan 0.3:E18.T57): ptsim's insns.decode against QEMU's own.

Usage: decode_check.py OURS THEIRS OBJECT...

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


def code_words(path):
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
            for at in range(offset, offset + size - size % 4, 4):
                yield at - offset, struct.unpack_from(order + "I", data, at)[0]


def matches(patterns, word):
    return sorted(name for name, (mask, value) in patterns.items() if word & mask == value)


def main(argv):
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

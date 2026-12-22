#!/usr/bin/env python3
"""Writes machines/AMD64.json from the tables below (plan 0.2:E1.T2),
and with --forms a source holding one line of every form, in AT&T, for
the test that compares ptasm's bytes with llvm-mc's.

x86-64's encodings are regular but many: each instruction in up to four
widths, each memory operand in its ModRM/SIB shapes, with the
registers that need their own forms (rsp/r12, rbp/r13). Writing them
by hand would be thousands of lines; this keeps the instruction set in
one table, and the machine file is still the artifact ptasm reads.

The scope is E1.T2's census of clang's integer output (decision 6):
its instructions, in their 8-, 32- and 64-bit forms.

Usage: gen-amd64.py [--check] [--forms OUT.s] [--out PATH]
  --check  fail if machines/AMD64.json isn't what this writes
Standard-library Python only.
"""

import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TARGET = os.path.join(HERE, "..", "machines", "AMD64.json")

NAMES64 = ["rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi"] + [f"r{n}" for n in range(8, 16)]
NAMES32 = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"] + [f"r{n}d" for n in range(8, 16)]
NAMES16 = ["ax", "cx", "dx", "bx", "sp", "bp", "si", "di"] + [f"r{n}w" for n in range(8, 16)]
NAMES8 = ["al", "cl", "dl", "bl", "spl", "bpl", "sil", "dil"] + [f"r{n}b" for n in range(8, 16)]
NAMES = {64: NAMES64, 32: NAMES32, 16: NAMES16, 8: NAMES8}

# ---------------------------------------------------------------- fields

FIELDS = {}


def add(name, spec):
    if name in FIELDS and FIELDS[name] != spec:
        sys.exit(f"gen-amd64.py: field {name} defined twice, differently")
    FIELDS[name] = spec
    return name


def con(value, bits, lsb):
    return add(f"c{bits}_{lsb}_{value:x}", {"build": "con", "value": hex(value), "bits": bits, "lsb": lsb})


def rex():
    return add("rex", {"build": "con", "value": "0b0100", "bits": 4, "lsb": 4, "optional": True})


def reg_field(lsb, rex_bit):
    """A register's low three bits at lsb, its fourth in REX bit rex_bit."""
    return add(f"r{lsb}_{rex_bit}", {"build": "reg", "pieces": [{"bits": 3, "lsb": lsb, "valueLsb": 0},
                                                                {"bits": 1, "lsb": rex_bit, "valueLsb": 3}]})


def number(kind, bits, lsb, signed=False, target=None, parts=None, tag=""):
    spec = {"build": kind, "bits": bits, "lsb": lsb}
    if signed:
        spec["signed"] = True
    if target:
        spec["target"] = target
    if parts:
        spec["parts"] = parts
    return add(f"{kind}{bits}_{lsb}{'s' if signed else ''}{('_' + target) if target else ''}{tag}", spec)


def scale(lsb):
    return add(f"scl_{lsb}", {"build": "scl", "bits": 2, "lsb": lsb})


# ---------------------------------------------------------------- encodings

REX_R, REX_X, REX_B = 2, 1, 0


class Enc:
    """One form's encoding, built in byte order: REX, the opcode, ModRM,
    SIB, a displacement, an immediate."""

    def __init__(self, w):
        self.w = w
        self.fields = []
        self.frm = {}
        self.at = 8  # bits; byte 0 is REX, filled in by done()
        self.rex_used = set()

    def byte(self, value):
        self.fields.append(con(value, 8, self.at))
        self.at += 8

    def opcode(self, opcodes, plus_reg=None):
        """The opcode bytes; with plus_reg ("op1"), the last one's low
        three bits are that register's."""
        for value in opcodes[:-1]:
            self.byte(value)
        if plus_reg is None:
            self.byte(opcodes[-1])
            return
        self.fields.append(con(opcodes[-1] >> 3, 5, self.at + 3))
        self.reg(plus_reg, self.at, REX_B)
        self.at += 8

    def reg(self, source, lsb, rex_bit):
        name = reg_field(lsb, rex_bit)
        self.fields.append(name)
        self.frm[name] = source
        self.rex_used.add(rex_bit)

    def bits3(self, value, lsb):
        self.fields.append(con(value, 3, lsb))

    def modrm(self, mod, reg, rm):
        """reg: an operand ("op2") or a digit; rm: an operand's register,
        or a digit (with a SIB or RIP form)."""
        self.fields.append(con(mod, 2, self.at + 6))
        if isinstance(reg, str):
            self.reg(f"{reg}.reg1", self.at + 3, REX_R)
        else:
            self.bits3(reg, self.at + 3)
        if isinstance(rm, str):
            self.reg(rm, self.at, REX_B)
        else:
            self.bits3(rm, self.at)
        self.at += 8

    def sib(self, scale_source, index, base):
        """index/base: a register source, or (low bits, REX bit value)."""
        if scale_source is None:
            self.fields.append(con(0, 2, self.at + 6))
        else:
            name = scale(self.at + 6)
            self.fields.append(name)
            self.frm[name] = scale_source
        for value, lsb, rex_bit in ((index, self.at + 3, REX_X), (base, self.at, REX_B)):
            if isinstance(value, str):
                self.reg(value, lsb, rex_bit)
            else:
                self.bits3(value[0], lsb)
                self.fields.append(con(value[1], 1, rex_bit))
                self.rex_used.add(rex_bit)
        self.at += 8

    def num(self, kind, bits, source, signed=False, target=None, parts=None, tag=""):
        name = number(kind, bits, self.at, signed, target, parts, tag)
        self.fields.append(name)
        if source is not None:
            self.frm[name] = source
        self.at += bits

    def zero(self, bits):
        self.fields.append(con(0, bits, self.at))
        self.at += bits

    def done(self):
        head = [rex(), con(1 if self.w == 64 else 0, 1, 3)]
        for bit in (REX_R, REX_X, REX_B):
            if bit not in self.rex_used:
                head.append(con(0, 1, bit))
        return {"size": self.at // 8, "fields": head + self.fields, "from": self.frm}


# ---------------------------------------------------------------- operands

def width_suffix(width):
    return f":{width}" if width else ""


def memory_forms(op, width, build):
    """Every shape of a memory operand at position `op` ("op1"): yields
    (pattern, encode), encode(enc, reg) writing ModRM onward with `reg`
    in ModRM's reg field, or None for an error form (a message)."""
    w = width_suffix(width)
    base, index = f"{op}.reg1", f"{op}.reg2"
    special = {"rsp": (4, 0), "r12": (4, 1)}
    frame = {"rbp": (5, 0), "r13": (5, 1)}

    def plain(mod, disp):
        def encode(enc, reg):
            enc.modrm(mod, reg, base)
            if disp:
                enc.num("imm", disp, f"{op}.num1", signed=True)
        return encode

    def via_sib(mod, disp, low_rex, disp_zero=False):
        def encode(enc, reg):
            enc.modrm(mod, reg, 4)
            enc.sib(None, (4, 0), low_rex)
            if disp_zero:
                enc.zero(8)
            elif disp:
                enc.num("imm", disp, f"{op}.num1", signed=True)
        return encode

    yield f"[reg]{w}", plain(0, 0)
    yield f"[reg + imm8]{w}", plain(1, 8)
    yield f"[reg + imm]{w}", plain(2, 32)
    for name, low_rex in special.items():
        yield f"[{name}]{w}", via_sib(0, 0, low_rex)
        yield f"[{name} + imm8]{w}", via_sib(1, 8, low_rex)
        yield f"[{name} + imm]{w}", via_sib(2, 32, low_rex)
    for name, (low, rex_b) in frame.items():
        def encode(enc, reg, low=low, rex_b=rex_b):
            enc.fields.append(con(1, 2, enc.at + 6))
            if isinstance(reg, str):
                enc.reg(f"{reg}.reg1", enc.at + 3, REX_R)
            else:
                enc.bits3(reg, enc.at + 3)
            enc.bits3(low, enc.at)
            enc.fields.append(con(rex_b, 1, REX_B))
            enc.rex_used.add(REX_B)
            enc.at += 8
            enc.zero(8)
        yield f"[{name}]{w}", encode

    def rip(enc, reg):
        enc.modrm(0, reg, 5)
        enc.num("pcrel", 32, f"{op}.num1")
    yield f"[pc + imm|local|reloc]{w}", rip

    def scaled(mod, disp):
        scale_part = f"{op}.num2" if disp else f"{op}.num1"

        def encode(enc, reg):
            enc.modrm(mod, reg, 4)
            enc.sib(scale_part, index, base)
            if disp:
                enc.num("imm", disp, f"{op}.num1", signed=True)
        return encode

    yield f"[reg + reg * imm]{w}", scaled(0, 0)
    yield f"[reg + reg * imm + imm8]{w}", scaled(1, 8)
    yield f"[reg + reg * imm + imm]{w}", scaled(2, 32)
    for name, (low, rex_b) in frame.items():  # no base with mod 0: a zero disp8
        def encode(enc, reg, low=low, rex_b=rex_b):
            enc.modrm(1, reg, 4)
            enc.sib(f"{op}.num1", index, (low, rex_b))
            enc.zero(8)
        yield f"[{name} + reg * imm]{w}", encode
    for shape in ("[reg + rsp * imm]", "[reg + rsp * imm + imm8]", "[reg + rsp * imm + imm]",
                  "[rbp + rsp * imm]", "[r13 + rsp * imm]"):
        yield shape + w, "%rsp can't be an index register"


# ---------------------------------------------------------------- instructions

INSTRUCTIONS = {}


def form(mnemonic, pattern, encoding):
    INSTRUCTIONS.setdefault(mnemonic.upper(), {})[pattern] = encoding


def rm_forms(mnemonic, width, opcodes, reg, rm_op, other=None, extra=None, mem_width=None):
    """A ModRM instruction: `rm_op` ("op1"/"op2") in r/m, register-direct
    and every memory shape; `reg` in ModRM's reg field (an operand or a
    digit); `other` the rest of the pattern around it; `extra(enc)`
    after ModRM (an immediate)."""
    w = width
    mw = width if mem_width is None else mem_width
    for rm_pattern, encode in [(f"reg{w}", None)] + list(memory_forms(rm_op, mw, None)):
        pattern = other(rm_pattern) if other else rm_pattern
        if isinstance(encode, str):
            form(mnemonic, pattern, {"error": encode})
            continue
        enc = Enc(w)
        enc.opcode(opcodes)
        if encode is None:
            enc.modrm(3, reg, f"{rm_op}.reg1")
        else:
            encode(enc, reg)
        if extra:
            extra(enc)
        form(mnemonic, pattern, enc.done())


ALU = {"add": 0, "sub": 5, "and": 4, "xor": 6, "cmp": 7}
JCC = {"je": 0x4, "jne": 0x5, "ja": 0x7, "jae": 0x3, "jle": 0xE, "jge": 0xD}
SHIFTS = {"shl": 4, "shr": 5}


def imm_extra(bits, signed, source="op2.num1", kind="imm"):
    return lambda enc: enc.num(kind, bits, source, signed=signed)


def alu():
    for name, n in ALU.items():
        base = n * 8
        for w in (8, 32, 64):
            byte = w == 8
            mr = base + (0 if byte else 1)
            rm_ = base + (2 if byte else 3)
            # r/m, reg (llvm-mc and GNU as write reg, reg this way too)
            rm_forms(name, w, [mr], "op2", "op1", lambda p, w=w: f"{p}, reg{w}")
            # reg, memory
            for pattern, encode in memory_forms("op2", w, None):
                full = f"reg{w}, {pattern}"
                if isinstance(encode, str):
                    form(name, full, {"error": encode})
                    continue
                enc = Enc(w)
                enc.opcode([rm_])
                encode(enc, "op1")
                form(name, full, enc.done())
            # r/m, immediate
            if byte:
                rm_forms(name, w, [0x80], n, "op1", lambda p: f"{p}, imm8", imm_extra(8, False))
                acc = Enc(w)
                acc.opcode([base + 4])
                acc.num("imm", 8, "op2.num1")
                form(name, "al, imm8", acc.done())
            else:
                rm_forms(name, w, [0x83], n, "op1", lambda p: f"{p}, imm8", imm_extra(8, True))
                rm_forms(name, w, [0x81], n, "op1", lambda p: f"{p}, imm", imm_extra(32, w == 64))
                label_immediate(name, w, [0x81], n)
                accumulator = "rax" if w == 64 else "eax"
                acc = Enc(w)
                acc.opcode([base + 5])
                acc.num("imm", 32, "op2.num1", signed=w == 64)
                form(name, f"{accumulator}, imm", acc.done())
                # the general imm8 form, named too, so it stays the smaller choice
                form(name, f"{accumulator}, imm8", named_general_imm8(w, n))


def named_general_imm8(w, n):
    enc = Enc(w)
    enc.opcode([0x83])
    enc.fields.append(con(3, 2, enc.at + 6))
    enc.bits3(n, enc.at + 3)
    enc.bits3(0, enc.at)
    enc.fields.append(con(0, 1, REX_B))
    enc.rex_used.add(REX_B)
    enc.at += 8
    enc.num("imm", 8, "op2.num1", signed=True)
    return enc.done()


def label_immediate(name, w, opcodes, digit):
    """reg, an address as an immediate (`addq $sym, %rax`): a 32-bit field
    the linker fills, sign-extended at 64 bits (R_X86_64_32S), as GAS does."""
    enc = Enc(w)
    enc.opcode(opcodes)
    enc.modrm(3, digit, "op1.reg1")
    enc.num("addr", 32, "op2.num1", signed=w == 64)
    form(name, f"reg{w}, local|reloc", enc.done())


def test():
    for w in (8, 32, 64):
        byte = w == 8
        rm_forms("test", w, [0x84 if byte else 0x85], "op2", "op1", lambda p, w=w: f"{p}, reg{w}")
        rm_forms("test", w, [0xF6 if byte else 0xF7], 0, "op1",
                 lambda p: f"{p}, imm{'8' if byte else ''}", imm_extra(8 if byte else 32, w == 64))
        if not byte:
            label_immediate("test", w, [0xF7], 0)


def mov():
    for w in (8, 32, 64):
        byte = w == 8
        rm_forms("mov", w, [0x88 if byte else 0x89], "op2", "op1", lambda p, w=w: f"{p}, reg{w}")
        for pattern, encode in memory_forms("op2", w, None):
            full = f"reg{w}, {pattern}"
            if isinstance(encode, str):
                form("mov", full, {"error": encode})
                continue
            enc = Enc(w)
            enc.opcode([0x8A if byte else 0x8B])
            encode(enc, "op1")
            form("mov", full, enc.done())
        # memory, immediate
        for pattern, encode in memory_forms("op1", w, None):
            full = f"{pattern}, imm{'8' if byte else ''}"
            if isinstance(encode, str):
                form("mov", full, {"error": encode})
                continue
            enc = Enc(w)
            enc.opcode([0xC6 if byte else 0xC7])
            encode(enc, 0)
            enc.num("imm", 8 if byte else 32, "op2.num1", signed=w == 64)
            form("mov", full, enc.done())
    # reg, immediate: B0+r ib, B8+r id; 64-bit: C7 /0 id when it fits, else B8+r io
    for w, opcode, bits in ((8, 0xB0, 8), (32, 0xB8, 32)):
        enc = Enc(w)
        enc.opcode([opcode], plus_reg="op1.reg1")
        enc.num("imm", bits, "op2.num1")
        form("mov", f"reg{w}, imm{'8' if w == 8 else ''}", enc.done())
    enc = Enc(32)
    enc.opcode([0xB8], plus_reg="op1.reg1")
    enc.num("addr", 32, "op2.num1")
    form("mov", "reg32, local|reloc", enc.done())
    enc = Enc(64)
    enc.opcode([0xC7])
    enc.modrm(3, 0, "op1.reg1")
    enc.num("imm", 32, "op2.num1", signed=True)
    form("mov", "reg64, imm32", enc.done())
    enc = Enc(64)
    enc.opcode([0xC7])
    enc.modrm(3, 0, "op1.reg1")
    enc.num("addr", 32, "op2.num1", signed=True)
    form("mov", "reg64, local|reloc", enc.done())
    for mnemonic in ("mov", "movabs"):
        enc = Enc(64)
        enc.opcode([0xB8], plus_reg="op1.reg1")
        enc.num("imm", 64, "op2.num1")
        form(mnemonic, "reg64, imm", enc.done())
    enc = Enc(64)
    enc.opcode([0xB8], plus_reg="op1.reg1")
    enc.num("addr", 64, "op2.num1")
    form("movabs", "reg64, local|reloc", enc.done())


def lea():
    for w in (32, 64):
        for pattern, encode in memory_forms("op2", 0, None):
            full = f"reg{w}, {pattern}"
            if isinstance(encode, str):
                form("lea", full, {"error": encode})
                continue
            enc = Enc(w)
            enc.opcode([0x8D])
            encode(enc, "op1")
            form("lea", full, enc.done())


def unary(mnemonic, opcode8, opcode, digit, widths=(8, 32, 64)):
    for w in widths:
        rm_forms(mnemonic, w, [opcode8 if w == 8 else opcode], digit, "op1")


def imul():
    for w in (32, 64):
        rm_forms("imul", w, [0x0F, 0xAF], "op1", "op2", lambda p, w=w: f"reg{w}, {p}")


def shifts():
    for name, n in SHIFTS.items():
        for w in (32, 64):
            rm_forms(name, w, [0xC1], n, "op1", lambda p: f"{p}, imm8", imm_extra(8, False))
            rm_forms(name, w, [0xD1], n, "op1", lambda p: f"{p}, imm=1")  # by 1: D1, as GAS and llvm-mc write it
            rm_forms(name, w, [0xD3], n, "op1", lambda p: f"{p}, cl")


def stack():
    for name, opcode in (("push", 0x50), ("pop", 0x58)):
        enc = Enc(0)
        enc.opcode([opcode], plus_reg="op1.reg1")
        form(name, "reg64", enc.done())


def branches():
    enc = Enc(0)
    enc.opcode([0xE8])
    enc.num("pcrel", 32, "op1.num1", target="call")
    form("call", "imm|local|reloc", enc.done())
    for name, digit in (("call", 2), ("jmp", 4)):
        enc = Enc(0)
        enc.opcode([0xFF])
        enc.modrm(3, digit, "op1.reg1")
        form(name, "reg64", enc.done())
        # through memory (plan 0.2:E2.A5): a 64-bit address whatever the suffix
        for pattern, encode in memory_forms("op1", 0, None):
            if isinstance(encode, str):
                form(name, pattern, {"error": encode})
                continue
            enc = Enc(0)
            enc.opcode([0xFF])
            encode(enc, digit)
            form(name, pattern, enc.done())
    enc = Enc(0)
    enc.opcode([0xEB])
    enc.num("pcrel", 8, "op1.num1", target="jump")
    form("jmp", "local", enc.done())
    enc = Enc(0)
    enc.opcode([0xE9])
    enc.num("pcrel", 32, "op1.num1", target="jump")
    form("jmp", "imm|reloc", enc.done())
    for name, cc in JCC.items():
        enc = Enc(0)
        enc.opcode([0x70 + cc])
        enc.num("pcrel", 8, "op1.num1", target="jump")
        form(name, "local", enc.done())
        enc = Enc(0)
        enc.opcode([0x0F, 0x80 + cc])
        enc.num("pcrel", 32, "op1.num1", target="jump")
        form(name, "imm|reloc", enc.done())


def symbol_parts():
    """sym@PLT and sym@GOTPCREL (plan 0.2:E2.T1, decision 6): parts written
    after the symbol, each with its own relocation type (elf.relocations
    "pcrel32:@plt", "pcrel32:@gotpcrel")."""
    for name, opcode, target in (("call", 0xE8, "call"), ("jmp", 0xE9, "jump")):
        enc = Enc(0)
        enc.opcode([opcode])
        enc.num("pcrel", 32, "op1.num1", target=target)
        form(name, "@plt(local|reloc)", enc.done())
    enc = Enc(64)
    enc.opcode([0x8B])
    enc.modrm(0, "op1", 5)
    enc.num("pcrel", 32, "op2.num1")
    form("mov", "reg64, [pc + @gotpcrel(local|reloc)]:64", enc.done())
    # call *sym@GOTPCREL(%rip), clang's -fno-plt: R_X86_64_GOTPCRELX, which
    # has no REX prefix to relax by (plan 0.2:E2.A5).
    for name, digit in (("call", 2), ("jmp", 4)):
        enc = Enc(0)
        enc.opcode([0xFF])
        enc.modrm(0, digit, 5)
        enc.num("pcrel", 32, "op1.num1", parts={"@gotpcrel": {"relocation": 41}}, tag="_gotx")
        form(name, "[pc + @gotpcrel(local|reloc)]", enc.done())


def plain():
    for name, w, opcodes in (("ret", 0, [0xC3]), ("syscall", 0, [0x0F, 0x05]), ("cqo", 64, [0x99]),
                             ("cdq", 0, [0x99])):
        enc = Enc(w)
        enc.opcode(opcodes)
        form(name, "", enc.done())


def extend():
    for w in (32, 64):
        for source, opcode in ((8, 0xBE), (16, 0xBF)):
            rm_forms("movsx", w, [0x0F, opcode], "op1", "op2", lambda p, w=w: f"reg{w}, {p}",
                     mem_width=source)
            # the register form: rm_forms wrote reg{w} for the source; fix its width
            INSTRUCTIONS["MOVSX"][f"reg{w}, reg{source}"] = INSTRUCTIONS["MOVSX"].pop(f"reg{w}, reg{w}")
    rm_forms("movsxd", 64, [0x63], "op1", "op2", lambda p: f"reg64, {p}", mem_width=32)
    INSTRUCTIONS["MOVSXD"]["reg64, reg32"] = INSTRUCTIONS["MOVSXD"].pop("reg64, reg64")


def build():
    alu()
    test()
    mov()
    lea()
    unary("inc", 0xFE, 0xFF, 0)
    unary("idiv", None, 0xF7, 7, widths=(32, 64))
    imul()
    shifts()
    stack()
    branches()
    plain()
    extend()
    symbol_parts()


# ---------------------------------------------------------------- the file

# LLVM's DWARF numbers for the 64-bit registers: rax rdx rcx rbx rsi rdi
# rbp rsp, then r8-r15, then rip (16); not the encoding order.
DWARF = {"rax": 0, "rdx": 1, "rcx": 2, "rbx": 3, "rsi": 4, "rdi": 5, "rbp": 6, "rsp": 7,
         **{f"r{n}": n for n in range(8, 16)}, "rip": 16}


def registers():
    entries = {}
    for width, names in NAMES.items():
        for number, name in enumerate(names):
            entry = {"number": number, "bits": width}
            if width == 64:
                entry["dwarf"] = DWARF[name]
            if width == 8 and name in ("spl", "bpl", "sil", "dil"):
                entry["requires"] = "rex"
            if width == 64 and name == "rsp":
                entry["role"] = "sp"
            entries[name] = entry
    entries["rip"] = {"role": "pc", "bits": 64, "dwarf": DWARF["rip"]}
    return entries


def machine():
    build()
    return {
        "$schema": "machine_schema.json",
        "kind": "machine",
        "schemaVersion": 2,
        "cpuName": "AMD64 (x86-64's integer instructions as clang writes them; generated by scripts/gen-amd64.py)",
        "description": {"regCount": 16, "regBits": 64, "addressBits": 64, "byteOrder": "little",
                        "relOffset": "after"},
        "registers": registers(),
        # The System V AMD64 psABI's stack; the unwind facts follow from it
        # (plan 0.2:E4.T3): rsp the CFA at offset 8, the return address
        # pushed by call, saved at CFA - 8 in rip's column (16).
        "abi": {"stack": {"register": "rsp", "grows": "down", "align": 16, "redZone": 128}},
        "syntaxes": {
            "att": {"suffixes": {"b": 8, "w": 16, "l": 32, "q": 64},
                    "aliases": {"cqto": "CQO", "cltd": "CDQ",
                                "movsbl": {"as": "MOVSX", "memory": 8}, "movswl": {"as": "MOVSX", "memory": 16},
                                "movsbq": {"as": "MOVSX", "memory": 8}, "movswq": {"as": "MOVSX", "memory": 16},
                                "movslq": {"as": "MOVSXD", "memory": 32}}},
            "intel": {"widths": {"byte": 8, "word": 16, "dword": 32, "qword": 64}},
        },
        # A NOP of each length, 1 to 15 bytes, as llvm-mc pads code (measured, llvm-mc 21).
        "nops": ["0x90", "0x66 0x90", "0x0f 0x1f 0x00", "0x0f 0x1f 0x40 0x00", "0x0f 0x1f 0x44 0x00 0x00",
                 "0x66 0x0f 0x1f 0x44 0x00 0x00", "0x0f 0x1f 0x80 0x00 0x00 0x00 0x00",
                 "0x0f 0x1f 0x84 0x00 0x00 0x00 0x00 0x00", "0x66 0x0f 0x1f 0x84 0x00 0x00 0x00 0x00 0x00",
                 "0x66 0x2e 0x0f 0x1f 0x84 0x00 0x00 0x00 0x00 0x00"]
                + ["0x66 " * extra + "0x66 0x2e 0x0f 0x1f 0x84 0x00 0x00 0x00 0x00 0x00" for extra in range(1, 6)],
        "elf": {"eMachine": 62, "elfClass": 64, "globalJumps": "resolve",
                "relocations": {"addr16": 12, "addr32": 10, "addr32:signed": 11, "addr64": 1,
                                "pcrel32:call": 4, "pcrel32:jump": 4, "pcrel32": 2,
                                "pcrel32:@plt": 4, "pcrel32:@gotpcrel": 42},
                "gotRelocations": [41, 42]},
        "fields": dict(sorted(FIELDS.items())),
        "instructions": {name: {"forms": dict(sorted(forms.items()))} for name, forms in sorted(INSTRUCTIONS.items())},
    }


# ---------------------------------------------------------------- the forms test

SUFFIX = {8: "b", 16: "w", 32: "l", 64: "q"}
ATT_NAMES = {"MOVSX": {(32, 8): "movsbl", (32, 16): "movswl", (64, 8): "movsbq", (64, 16): "movswq"},
             "MOVSXD": {(64, 32): "movslq"}}
NO_SUFFIX = {"PUSH": "pushq", "POP": "popq", "CALL": "callq", "JMP": "jmp", "RET": "retq", "SYSCALL": "syscall",
             "CQO": "cqto", "CDQ": "cltd"}


def split_operands(pattern):
    operands, depth, current = [], 0, ""
    for character in pattern:
        depth += character == "["
        depth -= character == "]"
        if character == "," and depth == 0:
            operands.append(current.strip())
            current = ""
        else:
            current += character
    return [operand for operand in operands + [current.strip()] if operand]


def att_operand(mode, slot):
    """An AT&T operand for one mode, or None to leave the form out."""
    regs = {64: ["%rbx", "%r9"], 32: ["%ebx", "%r9d"], 16: ["%bx", "%r9w"], 8: ["%sil", "%r9b"]}
    base = mode.split("]")[0].strip("[") if mode.startswith("[") else None
    if base is None:
        if mode.startswith("reg"):
            return regs[int(mode[3:])][slot % 2]
        if mode.startswith("imm="):
            return "$" + mode[4:]
        if mode == "imm8":
            return "$-5"
        if mode == "imm32":
            return "$-2"
        if mode == "imm":
            return "$100000"
        if mode in ("local", "reloc"):
            return None  # an address as an immediate: in its own lines below
        if mode.isalpha():
            return "%" + mode  # a named register
        return None
    words = [word.strip() for word in base.replace("*", "+").split("+")]
    first = "%rbx" if words[0] == "reg" else ("%" + words[0] if words[0] != "pc" else None)
    if words[0] == "pc":
        return {"local": "near_label(%rip)", "reloc": "ext_sym(%rip)", "imm": "-16(%rip)"}.get(words[1])
    if len(words) == 1:
        return f"({first})"
    if len(words) == 2:
        return {"imm8": f"-8({first})", "imm": f"1000({first})"}[words[1]]
    index = "%r9" if words[1] == "reg" else "%" + words[1]
    disp = {"imm8": "-8", "imm": "1000"}.get(words[3], "") if len(words) == 4 else ""
    return f"{disp}({first},{index},4)"


def att_mnemonic(name, pattern):
    if name in NO_SUFFIX:
        return NO_SUFFIX[name]
    if name.startswith("J"):
        return name.lower()
    widths = [int(word[3:]) for word in pattern.replace(",", " ").split() if word.startswith("reg") and word[3:]]
    memory = [int(part.split(":")[1]) for part in split_operands(pattern) if ":" in part]
    if name in ATT_NAMES:
        source = memory[0] if memory else widths[1]
        return ATT_NAMES[name][(widths[0], source)]
    width = (memory or widths or [0])[0]
    if name == "MOVABS":
        return "movabsq"
    return name.lower() + SUFFIX.get(width, "")


def forms_source():
    lines = ["# Generated by scripts/gen-amd64.py --forms: one line of every AMD64.json form,",
             "# for tests/cmake/compiler_reference.cmake to compare with llvm-mc. Not checked in.",
             # Declared, so pass 1 sizes the jumps to it as external (until branch relaxation, 0.2:E3.T2).
             "\t.extern\text_sym", "\t.text"]
    branches = []
    for name, forms in sorted(INSTRUCTIONS.items()):
        for pattern, encoding in sorted(forms.items()):
            if "error" in encoding:
                continue
            modes = [m for m in split_operands(pattern)]
            if "@" in pattern:
                continue  # in their own lines below
            if name in ("CALL", "JMP") or name.startswith("J"):
                if pattern == "reg64":
                    branches.append(f"\t{att_mnemonic(name, pattern)}\t*%rbx")
                elif pattern == "local":
                    branches.append(f"\t{att_mnemonic(name, pattern)}\tnear_label")
                elif pattern.startswith("["):
                    operand = att_operand(pattern, 0)
                    if operand is not None:
                        branches.append(f"\t{att_mnemonic(name, pattern)}\t*{operand}")
                elif pattern.endswith("reloc"):
                    branches.append(f"\t{att_mnemonic(name, pattern)}\text_sym")
                continue
            operands = [att_operand(mode, slot) for slot, mode in enumerate(modes)]
            if any(operand is None for operand in operands):
                continue
            text = ", ".join(reversed(operands))
            lines.append(f"\t{att_mnemonic(name, pattern)}\t{text}".rstrip())
    lines += ["\tmovq\text_sym@GOTPCREL(%rip), %rbx", "\tmovq\text_sym@GOTPCREL(%rip), %r9"]
    branches += ["\tcallq\text_sym@PLT", "\tjmp\text_sym@PLT",
                 "\tcallq\t*ext_sym@GOTPCREL(%rip)", "\tjmpq\t*ext_sym@GOTPCREL(%rip)",
                 "\tcallq\t*ext_sym(%rip)", "\tjmpq\t*near_label(%rip)", "\tcallq\t*-16(%rip)"]
    lines += branches
    lines += ["near_label:", "\tretq", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--out", default=TARGET)
    parser.add_argument("--forms", help="also write the forms test source here")
    args = parser.parse_args()
    text = json.dumps(machine(), indent=1) + "\n"
    if args.forms:
        with open(args.forms, "w", encoding="utf-8") as handle:
            handle.write(forms_source())
    if args.check:
        with open(args.out, encoding="utf-8") as handle:
            if handle.read() != text:
                sys.exit(f"gen-amd64.py: {args.out} isn't what this script writes; run it")
        return
    with open(args.out, "w", encoding="utf-8") as handle:
        handle.write(text)


if __name__ == "__main__":
    main()

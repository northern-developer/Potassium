#!/usr/bin/env python3
"""The semantics tester (plan 0.2:E5.T1): runs programs from a machine
file's micro-ops.

Usage: ptsem.py PTASM MACHINE.json PROGRAM.s|FOLDER [--steps N] [--fail]
                 [--org ADDRESS --state OUT.json]

With --fail, every program must fail (the tester's own tests). With
--org, the program is assembled at that address; --state writes one
program's final state (PC, registers, the bytes it stored) as JSON, for
the QEMU cross-check (qemu_check.py).

Each program is assembled by ptasm (-f srec) and run from the start
address (the S-record start, or the lowest address loaded) until the
machine file's abi breakpoint instruction, a halt() or a step limit.
Instructions are decoded from the forms ptasm itself expanded
(`ptasm --dump-forms`), and each is executed from its semantics. The
program's comments give what must hold at the end:

    ; expect: R10 = 0x12345
    ; expect: mem32[0x100] = 5        (also mem8, mem16, mem64)
    ; expect: C = 1                   (a flag, or any register-list name)

A failure is any expectation that doesn't hold, an instruction that
doesn't decode (or decodes two ways), and an operation used outside its
defined range: a shift by the width or more, an undefined result (a
division by zero) written anywhere or tested. Standard-library Python
only.

A program that needs a model other than the machine file's default says
so in a comment, `; model: virt`.

With a system file beside the machine file (<CPU>.system.json, plan
0.3:E1.T1; checked first with ptasm --check-system), the registers start
at their reset values, and exceptions are taken as it says: a trap(name),
a word that doesn't decode, a misaligned access, a reg(...) access
above the current mode or to an unlisted address, and a "privileged"
instruction above it raise theirs, precisely (nothing the instruction
wrote is kept). Its fixed fields, read-only registers and ignored
addresses hold on every write. Without one, a trap fails the program.
"""

import json
import os
import re
import subprocess
import sys
import tempfile

DEFAULT_STEPS = 100000


class Failure(Exception):
    pass


class Stop(Exception):
    pass


class Raised(Exception):
    """An exception an instruction raises; `address` is a data address, if any."""

    def __init__(self, name, address=None):
        super().__init__(name)
        self.name, self.address = name, address


class Undefined:
    """A value LLVM calls poison: fine unless it is used."""

    def __init__(self, why):
        self.why = why


# ---- Reading the semantics

TOKEN = re.compile(r"\s*(?:(-?0[xX][0-9a-fA-F]+|-?0[bB][01]+|-?\d+)|([A-Za-z_$][\w.]*)|(.))")


def parse(text):
    """Semantics text -> statements, each ('call', name, args) / ('num', n) / ('name', s)."""
    tokens = []
    for number, name, other in TOKEN.findall(text):
        if number:
            tokens.append(("num", int(number, 0)))
        elif name:
            tokens.append(("name", name))
        elif other.strip():
            tokens.append(("op", other))
    position = 0

    def value():
        nonlocal position
        kind, item = tokens[position]
        position += 1
        if kind == "num":
            return ("num", item)
        if position < len(tokens) and tokens[position] == ("op", "("):
            position += 1
            args = []
            if tokens[position] != ("op", ")"):
                while True:
                    args.append(value())
                    if tokens[position] == ("op", ","):
                        position += 1
                        continue
                    break
            position += 1  # ")"
            return ("call", item, args)
        return ("name", item)

    statements = []
    while position < len(tokens):
        statements.append(value())
        if position < len(tokens) and tokens[position] == ("op", ";"):
            position += 1
    return statements


# ---- The machine


def mask(width):
    return (1 << width) - 1


def signed(value, width):
    value &= mask(width)
    return value - (1 << width) if value >> (width - 1) & 1 else value


def number(value):
    """A system file's number: a JSON number or a string, "0x100"."""
    return int(value, 0) if isinstance(value, str) else value


class System:
    """The system file, as the tester uses it."""

    def __init__(self, data, machine):
        self.exceptions = data.get("exceptions", {})
        self.entry = data.get("entry", {})
        self.privilege = data.get("privilege")
        spaces = data.get("spaces", {})
        self.ignored = {name for name, space in spaces.items() if space.get("unlisted") == "ignore"}
        self.unlisted = {name: space["unlisted"]["trap"] for name, space in spaces.items()
                         if isinstance(space.get("unlisted"), dict)}
        self.by_address = {name for name, space in spaces.items() if space.get("accessFromAddress") == "riscv"}
        self.registers = {}  # key -> its system-file entry
        for name, entry in data.get("registers", {}).items():
            if name.upper() == "PC":
                continue
            key = machine.key_of(name)
            if key is None:  # only the system file knows it
                key = name.upper()
                machine.names[key] = key
                machine.addressed[(entry["space"], number(entry["index"]))] = key
                if "bits" in entry:
                    machine.widths[key] = entry["bits"]
            self.registers[key] = entry
        misaligned = data.get("memory", {}).get("misaligned", "allow")
        if isinstance(misaligned, dict) and ("load" in misaligned or "store" in misaligned):
            self.misaligned = {kind: misaligned.get(kind, "allow") for kind in ("load", "store")}
        else:
            self.misaligned = {"load": misaligned, "store": misaligned}
        self.misaligned = {kind: None if value == "allow" else value["trap"] for kind, value in self.misaligned.items()}

    def raiser(self, cause):
        """The exception `cause` raises, or None."""
        for name, kind in sorted(self.exceptions.items(), key=lambda item: item[1]["priority"]):
            if cause in kind["raisedBy"]:
                return name
        return None


class Machine:
    def __init__(self, tables, system=None):
        self.tables = tables
        self.jump_to = None  # a write to a `jump` register: where the next instruction is
        description = tables["description"]
        self.width = description["regBits"] or 32
        self.little = description["byteOrder"] == "little"
        self.rel_after = description["relOffset"] == "after"
        self.registers = {}   # "R<n>" or a list name (upper case) -> value
        self.constants = {}   # "R<n>" -> its constant
        self.names = {}       # a list name -> its key ("R<n>", or the name)
        self.flags = {}       # a flag -> (its register's key, bit)
        self.widths = {}
        self.spaces = {name: space["bits"] for name, space in tables.get("spaces", {}).items()}
        self.addressed = {}   # (space, index) -> its key
        for entry in tables["registers"]:
            key = "R%d" % entry["number"] if "number" in entry else entry["name"].upper()
            self.names[entry["name"].upper()] = key
            if "space" in entry:
                self.addressed[(entry["space"], entry["index"])] = key
            if "const" in entry:
                self.constants[key] = entry["const"] & mask(self.width)
            if entry.get("bits"):
                self.widths[key] = entry["bits"]
            for flag, bit in entry.get("flags", {}).items():
                self.flags[flag.upper()] = (key, bit)
        self.memory = {}
        self.written = set()  # every address a store wrote
        self.pc = 0
        self.classes = tables.get("classes", {})
        self.forms = self.decoder(tables["forms"])
        breakpoint = (tables.get("abi") or {}).get("breakpoint")
        self.breakpoint = breakpoint.upper() if breakpoint else None
        self.system = System(system, self) if system else None
        if self.system:
            for key, entry in self.system.registers.items():
                if "reset" in entry:
                    self.registers[key] = number(entry["reset"]) & mask(self.width_of(key))

    # -- state

    def key_of(self, name):
        upper = name.upper()
        if re.fullmatch(r"R\d+", upper):
            return upper
        if upper in self.names:
            return self.names[upper]
        return None

    def key_at(self, space, address):
        """reg(space, address): its register, the address cut to the space's bits."""
        address &= mask(self.spaces[space])
        return self.addressed.get((space, address), "%s:%d" % (space, address))

    def width_of(self, key):
        return self.widths.get(key, self.width)

    def read_register(self, key):
        if key in self.constants:
            return self.constants[key]
        return self.registers.get(key, 0) & mask(self.width_of(key))

    def write_register(self, key, value):
        """A write as the CPU does it: constants, read-only registers and
        ignored addresses keep their value, read-only fields theirs, fixed
        fields theirs; then the register's effects (plan 0.3:E18.T63): a
        `levelStatus` register keeps its value (its bits are its lines'), a
        `warl` field written a value it doesn't name keeps its own, and a
        write to a `jump` register sends the next instruction there."""
        if key in self.constants:
            return
        system = self.system
        if system:
            if ":" in key and key.split(":")[0] in system.ignored:
                return
            entry = system.registers.get(key, {})
            effects = entry.get("effects", [])
            if entry.get("access") == "r" or "levelStatus" in effects:
                return
            old = self.registers.get(key, 0)
            for field in entry.get("fields", {}).values():
                low = field.get("lsb", 0)
                bits = mask(field["bits"]) << low
                legal = [number(named) for named in field.get("values", {}).values()]
                if field.get("access") == "r" or ("warl" in effects and legal and ((value & bits) >> low) not in legal):
                    value = (value & ~bits) | (old & bits)
                if "fixed" in field:
                    value = (value & ~bits) | (number(field["fixed"]) << low)
            if "jump" in effects:
                self.jump_to = value & mask(self.width)
        self.registers[key] = value & mask(self.width_of(key))

    def target(self, text):
        """"SR" or "SR.SM": (key, high bit, low bit)."""
        name, _, field = text.partition(".")
        key = self.key_of(name)
        if not field:
            return key, self.width_of(key) - 1, 0
        place = self.system.registers[key]["fields"][field]
        low = place.get("lsb", 0)
        return key, low + place["bits"] - 1, low

    def read_target(self, text):
        key, high, low = self.target(text)
        return (self.read_register(key) >> low) & mask(high - low + 1)

    def set_target(self, text, value):
        key, high, low = self.target(text)
        bits = mask(high - low + 1) << low
        self.write_register(key, (self.read_register(key) & ~bits) | ((value << low) & bits))

    def mode(self):
        return self.read_target(self.system.privilege["mode"])

    def check_access(self, key, write, space, address):
        """A reg(...) access: an unlisted address may trap; one above the
        current mode, or a write to a read-only address, raises the violation."""
        system = self.system
        if not system:
            return
        if ":" in key and space in system.unlisted:
            raise Raised(system.unlisted[space])
        if not system.privilege:
            return
        violation = system.privilege["violation"]
        if space in system.by_address:
            # RISC-V's CSR numbers: bits 9:8 the lowest mode, 11:10 = 3 read-only.
            if self.mode() < (address >> 8) & 3 or (write and (address >> 10) & 3 == 3):
                raise Raised(violation)
            return
        needed = system.registers.get(key, {}).get("privilege", {}).get("write" if write else "read")
        if needed and self.mode() < number(system.privilege["modes"][needed]):
            raise Raised(violation)

    def check_privileged(self, form):
        """An instruction above the current mode raises the violation."""
        needed = form.get("privileged")
        system = self.system
        if needed is None or not system or not system.privilege:
            return
        modes = system.privilege["modes"]
        lowest = max(number(v) for v in modes.values()) if needed is True else number(modes[needed])
        if self.mode() < lowest:
            raise Raised(system.privilege["violation"])

    def check_aligned(self, address, size, kind):
        if self.system and self.system.misaligned[kind] and address % size:
            raise Raised(self.system.misaligned[kind], address)

    def in_place(self, text):
        """A register or field's bits where they sit: "mtvec.BASE" is mtvec & ~3."""
        key, high, low = self.target(text)
        return self.read_register(key) & (mask(high - low + 1) << low)

    def read_memory(self, address, size):
        data = [self.memory.get((address + i) & mask(64), 0) for i in range(size)]
        return int.from_bytes(bytes(data), "little" if self.little else "big")

    def write_memory(self, address, size, value):
        data = (value & mask(size * 8)).to_bytes(size, "little" if self.little else "big")
        for i, byte in enumerate(data):
            self.memory[(address + i) & mask(64)] = byte
            self.written.add((address + i) & mask(64))

    # -- decoding

    def decoder(self, forms):
        decoders = []
        for form in forms:
            if form.get("semantics") is None:
                continue  # pseudo-instructions and forms with no semantics aren't decoded
            entry = {"form": form, "statements": parse(form["semantics"]), "size": form["size"]}
            if "bytes" in form:
                entry["bytes"] = bytes(form["bytes"])
            else:
                fixed_mask = fixed_value = 0
                for name, field in form["fields"].items():
                    if field["build"] == "con":
                        value = field["value"]
                    elif name in form["set"]:
                        value = form["set"][name]
                    else:
                        continue
                    for piece in field["pieces"]:
                        bits = (value >> piece["valueLsb"]) & mask(piece["bits"])
                        fixed_mask |= mask(piece["bits"]) << piece["lsb"]
                        fixed_value |= bits << piece["lsb"]
                entry["mask"], entry["match"] = fixed_mask, fixed_value
            decoders.append(entry)
        return decoders

    def word(self, address, size):
        return self.read_memory(address, size)

    def undecoded_size(self):
        """The bytes of the word at the PC that no form decodes. With forms of
        2 and 4 bytes, the low bits that every 4-byte form fixes alike say
        which; else 0, for a 4-byte word."""
        if {entry["size"] for entry in self.forms} != {2, 4}:
            return 0
        long = [entry for entry in self.forms if entry["size"] == 4]
        common = 0xFFFF
        for entry in long:
            common &= entry["mask"] & ~(entry["match"] ^ long[0]["match"])
        return 2 if common and self.word(self.pc, 2) & common != long[0]["match"] & common else 4

    def decode(self, address):
        found = []
        for entry in self.forms:
            size = entry["size"]
            if "bytes" in entry:
                if bytes(self.memory.get(address + i, 0) for i in range(size)) == entry["bytes"]:
                    found.append(entry)
            elif self.word(address, size) & entry["mask"] == entry["match"] and self.legal(entry, address):
                found.append(entry)
        if not found:
            raise Failure("0x%x: %s doesn't decode" % (address, self.word(address, 4).to_bytes(4, "big").hex()))
        # A form that fixes all of another's bits and more is its special
        # case, and wins (RV32I's C.NOP, a word of C.ADDI's; MSP430's RET,
        # POP's word for R0).
        masks = [entry["mask"] for entry in found if "mask" in entry]
        found = [entry for entry in found
                 if not any(other != entry.get("mask") and other & entry.get("mask", other) == entry.get("mask")
                            for other in masks)]
        mnemonics = {entry["form"]["mnemonic"] for entry in found}
        # The same bits under two names (RV32I's CSRRW with an immediate is
        # CSRRWI) are one instruction when their semantics are the same.
        if len(mnemonics) > 1 and len({entry["form"]["semantics"] for entry in found}) > 1:
            raise Failure("0x%x decodes as %s" % (address, " and ".join(sorted(mnemonics))))
        # One mnemonic's forms with the same bits (LUI imm and %hi): each
        # is run, and they must agree.
        distinct, seen = [], set()
        for entry in found:
            if entry["form"]["semantics"] not in seen:
                seen.add(entry["form"]["semantics"])
                distinct.append(entry)
        return distinct

    def legal(self, entry, address):
        """False for a reserved word of the form's: a "nonzero" field at 0,
        or a register outside a field's class."""
        form, word = entry["form"], self.word(address, entry["size"])
        fields = form["fields"]
        if any(field_bits(fields[name], word) == 0 for name in form.get("nonzero", [])):
            return False
        return all(register_of(field, field_bits(field, word), self.classes) is not None
                   for field in fields.values() if "class" in field)

    def operands(self, entry, address):
        form, values = entry["form"], {}
        if "bytes" in form:
            return values
        word = self.word(address, entry["size"])
        for name, field in form["fields"].items():
            if name not in form["operands"]:
                continue
            value, top = 0, 0
            for piece in field["pieces"]:
                value |= ((word >> piece["lsb"]) & mask(piece["bits"])) << piece["valueLsb"]
                top = max(top, piece["valueLsb"] + piece["bits"])
            if field["build"] == "reg":
                values[name] = ("reg", "R%d" % register_of(field, value, self.classes))
                continue
            if field["build"] == "pcrel" or field["signed"]:
                value = signed(value, top)
            if field["build"] == "pcrel":
                value += address + (entry["size"] if self.rel_after else 0)
            values[name] = ("num", value & mask(self.width))
        return values


class Step:
    """One instruction's execution: reads see the state before it."""

    def __init__(self, machine, entry, address):
        self.machine, self.entry, self.address = machine, entry, address
        self.fields = machine.operands(entry, address)
        self.temporaries = {}
        self.writes = []      # (key, value) in order
        self.stores = []      # (address, size, value)
        self.pc = None
        self.trap = None
        self.halted = False
        self.text = "%s %s" % (entry["form"]["mnemonic"], entry["form"]["form"])

    def fail(self, message):
        raise Failure("0x%x %s: %s" % (self.address, self.text, message))

    # -- values: (value, width)

    def value(self, node):
        kind = node[0]
        width = self.machine.width
        if kind == "num":
            return node[1] & mask(width), width
        if kind == "name":
            return self.name(node[1])
        return self.call(node[1], node[2])

    def name(self, name):
        width = self.machine.width
        if name == "pc.next":
            return (self.address + self.entry["size"] * (1 + self.entry["form"]["delaySlot"])) & mask(width), width
        if name.upper() == "PC":
            return self.address, width
        if name in self.temporaries:
            return self.temporaries[name]
        if "." in name and self.machine.system:  # a register's field, "mstatus.MPP"
            _, high, low = self.machine.target(name)
            return self.machine.read_target(name), high - low + 1
        if name in self.fields:
            kind, item = self.fields[name]
            if kind == "reg":
                return self.machine.read_register(item), self.machine.width_of(item)
            return item, width
        if name.upper() in self.machine.flags:
            key, bit = self.machine.flags[name.upper()]
            return (self.machine.read_register(key) >> bit) & 1, 1
        key = self.machine.key_of(name)
        if key is not None:
            return self.machine.read_register(key), self.machine.width_of(key)
        self.fail("'%s' has no value" % name)

    def register_at(self, args, write=False):
        space = args[0][1]
        address = self.defined(self.value(args[1]))[0] & mask(self.machine.spaces[space])
        key = self.machine.key_at(space, address)
        self.machine.check_access(key, write, space, address)
        return key

    def defined(self, result):
        if isinstance(result[0], Undefined):
            self.fail("an undefined value is used: " + result[0].why)
        return result

    def call(self, callee, args):
        operation, _, suffix = callee.partition(".")
        if callee in ("ncarry.sub", "halfcarry.add", "halfcarry.sub"):
            operation, suffix = callee, ""
        if operation == "select":
            condition = self.defined(self.value(args[0]))[0]
            return self.value(args[1] if condition else args[2])
        if operation == "setcc":
            a, aw = self.defined(self.value(args[0]))
            b, bw = self.defined(self.value(args[1]))
            return int(compare(a, b, max(aw, bw), args[2][1])), 1
        if operation == "number":
            return int(self.fields[args[0][1]][1][1:]), self.machine.width
        if operation == "reg":
            key = self.register_at(args)
            return self.machine.read_register(key), self.machine.width_of(key)
        values = [self.defined(self.value(arg)) for arg in args]
        if operation == "load":
            size = int(suffix[1:]) // 8
            self.machine.check_aligned(values[0][0], size, "load")
            loaded = self.machine.read_memory(values[0][0], size)
            if suffix[0] == "s":
                loaded = signed(loaded, size * 8) & mask(self.machine.width)
            return loaded, self.machine.width
        width = int(suffix) if suffix.isdigit() else max([w for _, w in values] + [1])
        if operation in ("sext", "zext", "trunc"):
            low = values[0][0] & mask(width)
            if operation == "trunc":
                return low, width
            return (signed(low, width) if operation == "sext" else low) & mask(self.machine.width), self.machine.width
        result = evaluate(operation, [v for v, _ in values], width, self)
        if isinstance(result, tuple):
            return result
        if isinstance(result, Undefined):
            return result, width
        return result & mask(width), width

    # -- statements

    def run(self, statements):
        for statement in statements:
            self.statement(statement)

    def statement(self, node):
        name, args = node[1], node[2]
        if name == "set":
            if args[0][0] != "name":  # reg(space, address)
                result = self.defined(self.value(args[1]))
                self.writes.append((("key", self.register_at(args[0][2], write=True)), result[0]))
                return
            target = args[0][1]
            result = self.value(args[1])
            if re.fullmatch(r"t\d+", target) and target not in self.fields:
                self.temporaries[target] = result
                return
            self.defined(result)
            if target.upper() == "PC":
                self.pc = result[0]
            else:
                self.writes.append((target, result[0]))
        elif name == "if":
            if self.defined(self.value(args[0]))[0]:
                self.run(args[1:])
        elif name.startswith("store."):
            address = self.defined(self.value(args[0]))[0]
            size = int(name.split(".")[1]) // 8
            self.machine.check_aligned(address, size, "store")
            self.stores.append((address, size, self.defined(self.value(args[1]))[0]))
        elif name == "trap":
            if self.machine.system and args[0][1] in self.machine.system.exceptions:
                raise Raised(args[0][1])
            self.trap = args[0][1]
        elif name == "halt":
            self.halted = True
        elif name == "fence":
            pass
        else:
            self.fail("%s isn't run by the tester" % name)

    def commit(self):
        machine = self.machine
        for target, value in self.writes:
            if isinstance(target, tuple):
                machine.write_register(target[1], value)
                continue
            if "." in target:
                machine.set_target(target, value)
                continue
            if target in self.fields:
                key = self.fields[target][1]
            elif target.upper() in machine.flags:
                key, bit = machine.flags[target.upper()]
                current = machine.registers.get(key, 0)
                machine.write_register(key, (current & ~(1 << bit)) | ((value & 1) << bit))
                continue
            else:
                key = machine.key_of(target)
            machine.write_register(key, value)
        for address, size, value in self.stores:
            machine.write_memory(address, size, value)


def compare(a, b, width, condition):
    sa, sb = signed(a, width), signed(b, width)
    return {"eq": a == b, "ne": a != b, "lt": sa < sb, "le": sa <= sb, "gt": sa > sb, "ge": sa >= sb,
            "ult": a < b, "ule": a <= b, "ugt": a > b, "uge": a >= b}[condition]


def evaluate(operation, values, width, step):
    full = mask(width)
    s = [signed(v, width) for v in values]

    def shift_amount():
        if values[1] >= width:
            step.fail("%s by %d, not below the width %d" % (operation, values[1], width))
        return values[1]

    if operation == "add":
        return values[0] + values[1]
    if operation == "sub":
        return values[0] - values[1]
    if operation == "mul":
        return values[0] * values[1]
    if operation == "neg":
        return -values[0]
    if operation in ("and", "or", "xor"):
        return {"and": values[0] & values[1], "or": values[0] | values[1], "xor": values[0] ^ values[1]}[operation]
    if operation == "not":
        return ~values[0]
    if operation in ("andn", "orn", "xnor"):
        return {"andn": values[0] & ~values[1], "orn": values[0] | ~values[1], "xnor": ~(values[0] ^ values[1])}[operation]
    if operation == "shl":
        return values[0] << shift_amount()
    if operation == "srl":
        return values[0] >> shift_amount()
    if operation == "sra":
        return s[0] >> shift_amount()
    if operation in ("rotl", "rotr"):
        n = shift_amount()
        n = n if operation == "rotl" else (width - n) % width
        return (values[0] << n) | (values[0] >> (width - n)) if n else values[0]
    if operation in ("udiv", "urem"):
        if values[1] == 0:
            return Undefined("%s by 0" % operation)
        return values[0] // values[1] if operation == "udiv" else values[0] % values[1]
    if operation in ("sdiv", "srem"):
        if s[1] == 0 or (s[0] == -(1 << (width - 1)) and s[1] == -1):
            return Undefined("%s of %d by %d" % (operation, s[0], s[1]))
        quotient = abs(s[0]) // abs(s[1]) * (1 if (s[0] < 0) == (s[1] < 0) else -1)
        return quotient if operation == "sdiv" else s[0] - quotient * s[1]
    if operation == "mulhu":
        return (values[0] * values[1]) >> width
    if operation == "mulhs":
        return (s[0] * s[1]) >> width
    if operation == "mulhsu":
        return (s[0] * values[1]) >> width
    if operation in ("smin", "smax"):
        return (min if operation == "smin" else max)(s[0], s[1])
    if operation in ("umin", "umax"):
        return (min if operation == "umin" else max)(values[0], values[1])
    if operation == "abs":
        return abs(s[0])
    if operation == "extract":
        return (values[0] >> values[1]) & mask(values[2]), values[2]
    if operation == "deposit":
        field = mask(values[3]) << values[2]
        return ((values[0] & ~field) | ((values[1] << values[2]) & field)) & full
    if operation == "ctlz":
        return width - values[0].bit_length()
    if operation == "cttz":
        return (values[0] & -values[0]).bit_length() - 1 if values[0] else width
    if operation == "ctpop":
        return bin(values[0]).count("1")
    if operation == "bswap":
        return int.from_bytes(values[0].to_bytes(width // 8, "little"), "big")
    if operation == "bitreverse":
        return int(format(values[0], "0%db" % width)[::-1], 2)
    if operation == "fshl":
        n = values[2] % width
        return (((values[0] << width) | values[1]) << n) >> width
    if operation == "fshr":
        n = values[2] % width
        return ((values[0] << width) | values[1]) >> n
    flag = flag_value(operation, values, s, width)
    if flag is not None:
        return int(flag), 1
    step.fail("'%s' isn't run by the tester" % operation)


def flag_value(operation, values, s, width):
    low, high = -(1 << (width - 1)), (1 << (width - 1)) - 1
    carry = values[2] if len(values) > 2 else 0
    if operation in ("uaddo", "uaddo_carry"):
        return values[0] + values[1] + carry > mask(width)
    if operation in ("saddo", "saddo_carry"):
        return not low <= s[0] + s[1] + carry <= high
    if operation in ("usubo", "usubo_carry"):
        return values[0] < values[1] + carry
    if operation == "ncarry.sub":
        return values[0] >= values[1]
    if operation in ("ssubo", "ssubo_carry"):
        return not low <= s[0] - s[1] - carry <= high
    if operation == "umulo":
        return values[0] * values[1] > mask(width)
    if operation == "smulo":
        return not low <= s[0] * s[1] <= high
    if operation == "zero":
        return values[0] == 0
    if operation == "sign":
        return s[0] < 0
    if operation == "parity":
        return bin(values[0] & 0xFF).count("1") % 2 == 0
    if operation == "halfcarry.add":
        return (values[0] & 0xF) + (values[1] & 0xF) > 0xF
    if operation == "halfcarry.sub":
        return (values[0] & 0xF) < (values[1] & 0xF)
    return None


# ---- Running a program


def load_srec(path, machine):
    start = None
    with open(path) as handle:
        for line in handle:
            line = line.strip()
            kind = line[:2]
            if kind in ("S1", "S2", "S3"):
                width = {"S1": 2, "S2": 3, "S3": 4}[kind]
                data = bytes.fromhex(line[4:-2])
                address = int.from_bytes(data[:width], "big")
                for i, byte in enumerate(data[width:]):
                    machine.memory[address + i] = byte
            elif kind in ("S7", "S8", "S9"):
                width = {"S7": 4, "S8": 3, "S9": 2}[kind]
                start = int(line[4:4 + width * 2], 16)
    if not machine.memory:
        raise Failure("the program is empty")
    return start if start else min(machine.memory)


def expectations(path):
    found = []
    with open(path) as handle:
        for number, line in enumerate(handle, 1):
            match = re.search(r";\s*expect:\s*(\S+)\s*=\s*(\S+)", line)
            if match:
                found.append((number, match.group(1), int(match.group(2), 0)))
    return found


def check(machine, wanted):
    problems = []
    for line, target, value in wanted:
        memory = re.fullmatch(r"mem(8|16|32|64)\[(.+)\]", target)
        if memory:
            got = machine.read_memory(int(memory.group(2), 0), int(memory.group(1)) // 8)
            value &= mask(int(memory.group(1)))
        elif target.upper() in machine.flags:
            key, bit = machine.flags[target.upper()]
            got = (machine.read_register(key) >> bit) & 1
        elif target.upper() == "PC":
            got = machine.pc
        else:
            key = machine.key_of(target)
            if key is None:
                problems.append("line %d: '%s' isn't a register, a flag, PC or memN[address]" % (line, target))
                continue
            got = machine.read_register(key)
            value &= mask(machine.width_of(key))
        if got != value:
            problems.append("line %d: %s is 0x%x, expected 0x%x" % (line, target, got, value))
    return problems


RAN = set()  # the mnemonics any program ran


def take_exception(machine, raised, address, size, jump):
    """Takes an exception as the system file's entry says: each saved
    register from the state before, then "set", then the delay-slot flag,
    then the vector."""
    system = machine.system
    kind = system.exceptions[raised.name]
    in_slot = jump is not None
    if in_slot:
        saved_pc = jump[2]  # the jump's own address
    elif kind["pc"] == "next":
        saved_pc = (address + size) & mask(machine.width)
    else:
        saved_pc = address
    fault = {"fetch": address, "data": raised.address, "instruction": machine.word(address, size or 4),
             "zero": 0, "none": None}[kind["address"]]
    code = kind["number"]
    if isinstance(code, dict):  # by the mode it was raised in
        modes = system.privilege["modes"]
        code = code[next(name for name, value in modes.items() if number(value) == machine.mode())]
    vector = machine.in_place(kind["vector"]) if isinstance(kind["vector"], str) and not \
        re.fullmatch(r"0[xX][0-9a-fA-F]+|\d+", kind["vector"]) else number(kind["vector"])
    saves = []
    for register, what in system.entry.get("save", {}).items():
        if what == "pc":
            saves.append((register, saved_pc))
        elif what == "number":
            saves.append((register, number(code)))
        elif what == "interrupt":
            saves.append((register, 0))  # the tester raises exceptions only
        elif what == "address":
            if fault is not None:
                saves.append((register, fault))
        else:
            saves.append((register, machine.read_target(what)))
    for register, value in saves:
        machine.set_target(register, value)
    for target, value in system.entry.get("set", {}).items():
        machine.set_target(target, number(value))
    flag = system.entry.get("delaySlot", {}).get("flag")
    if flag:
        machine.set_target(flag, 1 if in_slot else 0)
    machine.pc = vector


def state_of(machine):
    """The final state, as qemu_check.py compares it."""
    registers = {key: machine.read_register(key) for key in
                 ["R%d" % n for n in range(machine.tables["description"]["regCount"])]}
    flags = {flag: (machine.read_register(key) >> bit) & 1 for flag, (key, bit) in machine.flags.items()}
    memory = {str(address): machine.memory[address] for address in sorted(machine.written)}
    return {"pc": machine.pc, "registers": registers, "flags": flags, "memory": memory}


def model_of(program):
    """The --model arguments of a program's `; model:` comment, if it has one."""
    with open(program) as handle:
        named = re.search(r";\s*model:\s*(\S+)", handle.read())
    return ["--model", named.group(1)] if named else []


def forms_of(ptasm, machine_path, program):
    """The forms ptasm expands for a program, by its model; with a field's
    register class, the machine's classes too."""
    def dump(what):
        return json.loads(subprocess.run([ptasm, what, "-m", machine_path, *model_of(program)],
                                         capture_output=True, text=True, check=True).stdout)

    tables = dump("--dump-forms")
    if any("class" in field for form in tables["forms"] for field in form.get("fields", {}).values()):
        tables["classes"] = dump("--dump-machine")["classes"]
    return tables


def register_of(field, value, classes):
    """The register number a reg field's bits name: of its class, the
    member whose number ends in them (GPRC's 0 is x8); None for bits no
    member has. Without a class, the bits themselves."""
    if "class" not in field:
        return value
    width = mask(sum(piece["bits"] for piece in field["pieces"]))
    numbers = (int(re.search(r"\d+$", name).group()) for name in classes[field["class"]])
    return next((number for number in numbers if number & width == value), None)


def field_bits(field, word):
    """The value a field's pieces hold in an instruction's word."""
    value = 0
    for piece in field["pieces"]:
        value |= ((word >> piece["lsb"]) & mask(piece["bits"])) << piece["valueLsb"]
    return value


def for_model(system, machine_path, program):
    """The system file with the applied model's own reset values and memory
    (SPEC-SYS-7): the program's model, else the machine file's default."""
    models = (system or {}).get("models")
    if not models:
        return system
    named = model_of(program)
    if named:
        model = named[1]
    else:
        with open(machine_path) as handle:
            model = json.load(handle).get("defaultModel")
    own = models.get(model, {})
    registers = dict(system.get("registers", {}))
    for name, value in own.get("reset", {}).items():
        registers[name] = {**registers.get(name, {}), "reset": value}
    merged = {**system, "registers": registers}
    if "memory" in own:
        merged["memory"] = own["memory"]
    return merged


def run(ptasm, machine_path, tables, program, steps, org=None, state=None, system=None):
    system = for_model(system, machine_path, program)
    machine = Machine(tables, system)
    with tempfile.TemporaryDirectory() as folder:
        srec = os.path.join(folder, "program.srec")
        command = [ptasm, program, "-m", machine_path, *model_of(program), "-f", "srec", "-o", srec]
        if org is not None:
            command += ["--org", str(org)]
        result = subprocess.run(command, capture_output=True, text=True)
        if result.returncode != 0:
            raise Failure("ptasm: " + result.stderr.strip())
        machine.pc = load_srec(srec, machine)
    jump = None  # (target, instructions left before it, the jump's address)
    for _ in range(steps):
        try:
            entries = machine.decode(machine.pc)
        except Failure:
            cause = machine.system.raiser("decode") if machine.system else None
            if cause is None:
                raise
            take_exception(machine, Raised(cause), machine.pc, machine.undecoded_size(), jump)
            jump = None
            continue
        entry = entries[0]
        if entry["form"]["mnemonic"] == machine.breakpoint:
            break
        step = Step(machine, entry, machine.pc)
        RAN.add(entry["form"]["mnemonic"])
        try:
            run_step(machine, step, entries)
        except Raised as raised:
            take_exception(machine, raised, machine.pc, entry["size"], jump)
            jump = None
            continue
        if step.trap is not None:
            raise Failure("0x%x: trap(%s) with no handler" % (machine.pc, step.trap))
        step.commit()
        if step.halted:
            break
        if machine.jump_to is not None:  # a write to a `jump` register
            machine.pc, machine.jump_to, jump = machine.jump_to, None, None
            continue
        after = (machine.pc + entry["size"]) & mask(machine.width)
        if jump is not None:
            target, left, source = jump
            jump = None if left <= 1 else (target, left - 1, source)
            if left <= 1:
                after = target
        if step.pc is not None:
            if entry["form"]["delaySlot"]:
                jump = (step.pc, entry["form"]["delaySlot"], machine.pc)
            else:
                after = step.pc
        machine.pc = after
    else:
        raise Failure("still running after %d instructions" % steps)
    if state is not None:
        state.update(state_of(machine))
        return []
    return check(machine, expectations(program))


def run_step(machine, step, entries):
    """Runs an instruction's semantics, and each other form with its bits:
    they must agree."""
    entry = entries[0]
    machine.check_privileged(entry["form"])
    step.run(entry["statements"])
    for other in entries[1:]:
        alternative = Step(machine, other, machine.pc)
        alternative.run(other["statements"])
        mine = [(step.fields.get(t, (0, t))[1], v) for t, v in step.writes], step.stores, step.pc, step.trap
        theirs = [(alternative.fields.get(t, (0, t))[1], v) for t, v in alternative.writes], \
            alternative.stores, alternative.pc, alternative.trap
        if mine != theirs:
            raise Failure("0x%x: forms %r and %r of %s disagree" % (
                machine.pc, entry["form"]["form"], other["form"]["form"], entry["form"]["mnemonic"]))


def load_system(ptasm, machine_path):
    """The system file beside the machine file, checked by ptasm; None if there is none."""
    base = machine_path[:-len(".json")] if machine_path.endswith(".json") else machine_path
    path = base + ".system.json"
    if not os.path.exists(path):
        return None
    checked = subprocess.run([ptasm, "--check-system", "-m", machine_path], capture_output=True, text=True)
    if checked.returncode != 0:
        print("%s: FAIL ptasm --check-system: %s" % (os.path.basename(path), checked.stderr.strip()))
        sys.exit(1)
    with open(path) as handle:
        return json.load(handle)


def main():
    arguments = sys.argv[1:]
    steps = DEFAULT_STEPS
    if "--steps" in arguments:
        index = arguments.index("--steps")
        steps = int(arguments[index + 1])
        del arguments[index:index + 2]
    must_fail = "--fail" in arguments
    if must_fail:
        arguments.remove("--fail")
    org = state_path = None
    for option in ("--org", "--state"):
        if option in arguments:
            index = arguments.index(option)
            value = arguments[index + 1]
            del arguments[index:index + 2]
            if option == "--org":
                org = int(value, 0)
            else:
                state_path = value
    ptasm, machine_path, target = arguments
    system = load_system(ptasm, machine_path)
    if state_path is not None:
        state = {}
        try:
            run(ptasm, machine_path, forms_of(ptasm, machine_path, target), target, steps, org, state, system)
        except Failure as failure:
            print("%s: FAIL %s" % (os.path.basename(target), failure))
            sys.exit(1)
        with open(state_path, "w") as handle:
            json.dump(state, handle)
        sys.exit(0)
    programs = sorted(os.path.join(target, name) for name in os.listdir(target)
                      if name.endswith((".s", ".asm"))) if os.path.isdir(target) else [target]
    failed = 0
    defined, breakpoint = set(), ""
    for program in programs:
        try:
            tables = forms_of(ptasm, machine_path, program)
            defined |= {form["mnemonic"] for form in tables["forms"] if form.get("semantics") is not None}
            breakpoint = ((tables.get("abi") or {}).get("breakpoint") or "").upper()
            problems = run(ptasm, machine_path, tables, program, steps, system=system)
        except Failure as failure:
            problems = [str(failure)]
        name = os.path.basename(program)
        if must_fail:
            print("%s: %s" % (name, "fails, as it must: " + problems[0] if problems else "PASSES, but must fail"))
            failed += 0 if problems else 1
        elif problems:
            failed += 1
            for problem in problems:
                print("%s: FAIL %s" % (name, problem))
        else:
            print("%s: ok" % name)
    if not must_fail:
        unrun = sorted(defined - RAN - {breakpoint})
        print("not run by any program: %s" % (", ".join(unrun) if unrun else "none"))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""rtl-i386 (plan 0.3:E20.T104): programs assembled by ptasm run on ao486 (RTL)
and on Bochs, the state equal after each instruction; their linked bytes equal
to llvm-mc's, since two models agree on a wrong byte that is still legal.
Every instruction of each program must run, and together they must use every
form of I386.json.

--plant checks the checks: one register changed in ptasm's image must be seen
by the byte comparison, and by the lockstep when only ao486 runs it.
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import build  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
PROGRAMS = {"arith": ["arith"], "branch": ["branch", "branch_far"]}
REGISTERS = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"]  # R0..R7
# The state's columns, as both models print them; then the flags C P A Z S O.
COLUMNS = ["eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp", "eip"]
FLAGS = "cpazso"
STUB, TEXT = 0x1000, 0x2000


def run(*command):
    return subprocess.run([str(c) for c in command], check=True, capture_output=True,
                          text=True).stdout


def to_llvm(source):
    """The program in llvm-mc's Intel syntax."""
    out = [".intel_syntax noprefix"]
    for line in source.splitlines():
        line = line.split(";")[0].strip()
        if not line:
            continue
        line = re.sub(r"\bR([0-7])\b", lambda m: REGISTERS[int(m.group(1))], line)
        for ours, theirs in ((".TEXT", ".text"), (".DATA", ".data"), (".GLOBAL", ".globl"),
                             (".EXTERN", ".extern"), (".WORD", ".short")):
            line = line.replace(ours, theirs)
        line = re.sub(r"^INC \[", "inc dword ptr [", line)
        line = re.sub(r"^(MOV|ADD|SUB|AND|CMP) (\w+), ([A-Za-z_]\w*)$",
                      lambda m: m.group(0) if m.group(3) in REGISTERS
                      else f"{m.group(1)} {m.group(2)}, offset {m.group(3)}", line)
        out.append(line)
    return "\n".join(out) + "\n"


def forms_used(source):
    """(mnemonic, form key) of each form of I386.json the source writes."""
    forms = json.loads((HERE.parents[2] / "machines/I386.json").read_text())["instructions"]
    externs = set(re.findall(r"^\.EXTERN (\w+)", source, re.M))

    def kinds(operand):
        if re.fullmatch(r"R[0-7]", operand):
            return "reg"
        if operand.startswith("["):
            return f"[{kinds(operand[1:-1])}]"
        if re.match(r"\d", operand):
            return "imm"
        return "reloc" if operand in externs else "local"

    used = set()
    for line in source.splitlines():
        words = line.split(";")[0].split(None, 1)
        if not words or words[0] not in forms:
            continue
        operands = [kinds(o.strip()) for o in words[1].split(",")] if len(words) > 1 else []
        for key in forms[words[0]]["forms"]:
            slots = key.split(", ") if key else []
            if len(slots) == len(operands) and all(
                    o.strip("[]") in s.strip("[]").split("|") and o[:1] == "[" if s[:1] == "["
                    else o in s.split("|") for o, s in zip(operands, slots)):
                used.add((words[0], key))
                break
        else:
            sys.exit(f"no form of I386.json for: {line.strip()}")
    every = {(name, key) for name, i in forms.items() for key in i["forms"]}
    return used, every


def link(args, objects, work, name):
    elf, image = work / f"{name}.elf", work / f"{name}.bin"
    run(args.ld, "-m", "elf_i386", "-T", HERE / "link.ld", "-o", elf, work / "start.o", *objects)
    run(args.objcopy, "-O", "binary", elf, image)
    return elf, image


def assemble(args, program, work):
    """Link the program twice, from ptasm's objects and from llvm-mc's."""
    ours, theirs = [], []
    for part in PROGRAMS[program]:
        source = HERE / f"{part}.asm"
        ours.append(work / f"{part}.ptasm.o")
        run(args.ptasm, "-m", HERE.parents[2] / "machines/I386.json", "-f", "elf", source,
            "-o", ours[-1])
        text = work / f"{part}.s"
        text.write_text(to_llvm(source.read_text()))
        theirs.append(work / f"{part}.llvm.o")
        run(args.llvm_mc, "-triple=i386", "-filetype=obj", text, "-o", theirs[-1])
    return link(args, ours, work, program), link(args, theirs, work, f"{program}-llvm")


def rtl_states(model, image):
    result = subprocess.run([str(model), str(image)], capture_output=True, text=True, timeout=120)
    if result.returncode != 0:
        sys.exit(f"ao486 didn't reach the OUT to port 0xF4 (exit {result.returncode})")
    return [line.split()[1:] for line in result.stdout.splitlines() if line.startswith("S ")]


def bochs_states(model, image):
    """Run bochs486 as a co-process: it asks for every memory access."""
    mem = bytearray(1 << 20)
    data = image.read_bytes()
    mem[STUB:STUB + len(data)] = data
    mem[0xFFFF0:0xFFFF5] = bytes([0xEA, 0x00, 0x10, 0x00, 0x00])
    process = subprocess.Popen([str(model)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               text=True, errors="replace")

    def send(text):
        process.stdin.write(text + "\n")
        process.stdin.flush()

    kind, fields, states = None, {}, []
    try:
        for line in process.stdout:
            line = line.strip()
            if line.startswith("start_"):
                kind, fields = line.split(":")[0], {}
            elif ":" in line:
                key, value = line.split(":", 1)
                fields[key] = value.strip()
            elif not line and kind:
                if kind == "start_input":
                    send("continue: 0")
                elif kind in ("start_read", "start_read_code"):
                    a = int(fields["address"], 16) & 0xFFFFC
                    send("%08x" % int.from_bytes(mem[a:a + 4], "little"))
                elif kind == "start_write":
                    a = int(fields["address"], 16) & 0xFFFFC
                    for i in range(4):
                        if int(fields["byteena"], 16) >> i & 1:
                            mem[a + i] = int(fields["data"], 16) >> 8 * i & 255
                elif kind == "start_check_interrupt":
                    send("100")
                elif kind == "start_io_write" and int(fields["address"], 16) == 0xF4:
                    return states
                elif kind == "start_output":
                    states.append([fields[c] for c in COLUMNS]
                                  + ["".join(fields[f + "flag"] for f in FLAGS)])
                    if len(states) > 10000:
                        break
                kind = None
        sys.exit("Bochs didn't reach the OUT to port 0xF4")
    finally:
        process.kill()
        process.wait()


def of_program(states):
    """From the state on entry to the program to the one after its last RET."""
    states = [[int(v, 16) for v in s[:-1]] + [s[-1]] for s in states]
    eips = [s[8] for s in states]
    if TEXT not in eips:
        sys.exit("the program was never entered")
    first = eips.index(TEXT)
    last = next((i for i in range(first + 1, len(states)) if eips[i] < TEXT), None)
    if last is None:
        sys.exit("the program never returned to the stub")
    return states[first:last + 1]


def differences(rtl, bochs, image):
    """Compare state by state. A is undefined after AND (Intel SDM vol. 2A,
    AND, "Flags Affected": "The state of the AF flag is undefined"), and stays
    so until ADD, SUB, CMP (81 /0, /5, /7) or INC (FF /0) sets it."""
    data = image.read_bytes()
    found, a_undefined, at = [], False, None
    for n, (r, b) in enumerate(zip(rtl, bochs)):
        if at is not None:
            opcode, modrm = data[at - STUB], data[at - STUB + 1]
            if opcode == 0x81:
                a_undefined = modrm >> 3 & 7 == 4
            elif opcode == 0xFF:
                a_undefined = False
        names = COLUMNS + [f + "flag" for f in FLAGS]
        for name, x, y in zip(names, r[:-1] + list(r[-1]), b[:-1] + list(b[-1])):
            if x != y and not (name == "aflag" and a_undefined):
                found.append(f"instruction {n} at {at or 0:#x}: {name} ao486 {x} Bochs {y}")
        if found:
            return found
        at = r[8]
    if len(rtl) != len(bochs):
        found.append(f"ao486 ran {len(rtl)} states, Bochs {len(bochs)}")
    return found


def not_run(args, elf, states):
    listing = run(args.objdump, "-d", "--section=.text", "--no-show-raw-insn", elf)
    addresses = {int(a, 16) for a in re.findall(r"^\s*([0-9a-f]+):", listing, re.M)}
    return sorted(addresses - {s[8] for s in states[:-1]})


def main():
    parser = argparse.ArgumentParser()
    for name in ("ptasm", "llvm-mc", "ld", "objcopy", "objdump", "verilator", "ao486", "bochs",
                 "work"):
        parser.add_argument(f"--{name}", required=True)
    parser.add_argument("--plant", action="store_true")
    args = parser.parse_args()
    work = pathlib.Path(args.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    rtl_model, bochs_model = build.build(args.verilator, args.ao486, args.bochs, work)
    run(args.llvm_mc, "-triple=i386", "-filetype=obj", HERE / "start.s", "-o", work / "start.o")

    if args.plant:
        (_, image), (_, reference) = assemble(args, "arith", work)
        data = bytearray(image.read_bytes())
        at = data.index(b"\x81\xc3", TEXT - STUB)  # ADD R3 (ebx), imm32
        data[at + 1] = 0xC2                        # the same on edx
        planted = work / "planted.bin"
        planted.write_bytes(data)
        by_bytes = planted.read_bytes() != reference.read_bytes()
        found = differences(of_program(rtl_states(rtl_model, planted)),
                            of_program(bochs_states(bochs_model, image)), image)
        print(f"planted ADD R2 for ADD R3 at {at + STUB:#x}:")
        print(f"  bytes differ from llvm-mc's: {by_bytes}")
        print("  lockstep: " + (found[0] if found else "no difference"))
        return 0 if by_bytes and found else 1

    used, every = set(), set()
    failed = False
    for program, parts in PROGRAMS.items():
        for part in parts:
            forms, every = forms_used((HERE / f"{part}.asm").read_text())
            used |= forms
        (elf, image), (_, reference) = assemble(args, program, work)
        ours, theirs = image.read_bytes(), reference.read_bytes()
        if ours != theirs:
            at = next((i for i, (x, y) in enumerate(zip(ours, theirs)) if x != y),
                      min(len(ours), len(theirs)))
            print(f"{program}: bytes differ from llvm-mc's at {at + STUB:#x}")
            failed = True
        rtl = of_program(rtl_states(rtl_model, image))
        found = differences(rtl, of_program(bochs_states(bochs_model, image)), image)
        missed = not_run(args, elf, rtl)
        if missed:
            found.append("never run: " + ", ".join(map(hex, missed)))
        for line in found:
            print(f"{program}: {line}")
        failed = failed or bool(found)
        print(f"{program}: {len(rtl) - 1} instructions compared")
    for name, key in sorted(every - used):
        print(f"no program uses the form {name} '{key}'")
    print(f"{len(used)} of {len(every)} forms")
    return 1 if failed or every - used else 0


if __name__ == "__main__":
    sys.exit(main())

"""RV32I with the "c" model against llvm-mc (plan 0.3:E20.T106).

SPEC-MF-100 (compression), SPEC-DIR-49 (.option rvc and norvc).

riscv_c.py PTASM MACHINE LLVM_MC LLVM_OBJCOPY LLVM_READELF LD_LLD WORK [GNU_AS]
"""
import re
import subprocess
import sys
from pathlib import Path

PTASM, MACHINE, LLVM_MC, OBJCOPY, READELF, LLD, WORK = sys.argv[1:8]
GNU_AS = sys.argv[8] if len(sys.argv) > 8 else None
work = Path(WORK)
work.mkdir(parents=True, exist_ok=True)


def run(*command):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True)
    if done.returncode != 0:
        raise RuntimeError(done.stdout + done.stderr)
    return done.stdout


def assemble(name, source):
    """The two objects of one source: llvm-mc's and ptasm's."""
    path = work / f"{name}.s"
    path.write_text(source + "\n")
    llvm, ours = work / f"{name}.llvm.o", work / f"{name}.o"
    run(LLVM_MC, "-triple=riscv32", "-mattr=+c", "-filetype=obj", path, "-o", llvm)
    run(PTASM, "-m", MACHINE, "--model", "c", "-f", "elf", "-o", ours, path)
    return llvm, ours


def text(obj):
    """.text's bytes, and its relocations as (offset, type)."""
    raw = Path(f"{obj}.text")
    run(OBJCOPY, "-O", "binary", "--only-section=.text", obj, raw)
    relocations = re.findall(r"^([0-9a-f]{8})\s+\S+\s+(R_RISCV_\w+)", run(READELF, "-r", obj), re.M)
    return raw.read_bytes().hex(), relocations


# The Ticket's probed lines, then each C form's base instruction at and just
# past each of its limits.
LINES = [
    "addi a0, a0, 0", "addi sp, sp, 16", "addi sp, sp, 32", "addi a0, sp, 4", "add a0, a1, a0", "add a0, a0, a1",
    "and a0, a1, a0", "or a0, a1, a0", "xor a0, a1, a0", "sub a0, a0, a1", "sub a0, a1, a0", "and a0, a0, a1",
    "addi x0, x0, 1", "addi x0, x0, 0", "add x0, x0, a0", "slli a0, a0, 0", "lui a0, 0", "lui a0, %hi(ext)",
    "add a0, a1, x0", "mv a0, x0", "mv a0, a1", "jalr x0, 0(ra)", "jalr ra, 0(a0)", "ret", "jr a0", "jalr a0",
    "nop", "ebreak", "srli a0, a0, 0", "srai a0, a0, 0",
]
for n in (-33, -32, -1, 1, 31, 32):
    LINES += [f"addi a0, a0, {n}", f"li a0, {n}", f"andi a0, a0, {n}"]
for n in (-528, -512, -496, -16, 8, 480, 496, 512):
    LINES.append(f"addi sp, sp, {n}")
for n in (0, 2, 4, 1020, 1024):
    LINES.append(f"addi a0, sp, {n}")
for n in (1, 31, 32, 0xfffdf, 0xfffe0, 0xfffff):
    LINES += [f"lui a0, {n}", f"lui sp, {n}"]
for n in (1, 31):
    LINES += [f"slli a0, a0, {n}", f"srli a0, a0, {n}", f"srai a0, a0, {n}"]
for n in (-4, 0, 2, 4, 124, 128, 252, 256):
    for op in ("lw", "sw"):
        LINES += [f"{op} a0, {n}(a1)", f"{op} a0, {n}(sp)", f"{op} t0, {n}(a1)"]
LINES += ["lw x0, 0(sp)", "lw a0, (a1)", "sw a0, (sp)"]

# Each source gives llvm-mc's bytes and relocations.
SAME = {
    "lines": "\n".join(LINES),
    "call": "call ext",
    "tail": "tail ext",
    "beqz": "x: beqz a0, x\nbnez a5, x\nbeqz t0, x\nbnez t0, y\ny: nop",
    "written_far_jump": "c.j far\nc.jal far",
    "li_big": "li a0, 100000",
    "li_negative": "li a0, -100000\nli a1, -4096\nli a2, 0x12345\nli a3, 4096\nli a4, 0x1f000\nli a5, -1",
    "hi_written": "lui a0, %hi(4096)\naddi a0, a0, %lo(1)",
    "equ": ".equ K, 4\naddi a0, a0, K",
    "equ_load": ".equ K, 4\nlw a0, K(a1)",
    "lo_symbol": "addi a0, a0, %lo(ext)\nlw a0, %lo(ext)(a0)\nlui a0, %hi(ext)",
    "lo_label": "x: nop\naddi a0, a0, %lo(x)\nlui a0, %hi(x)",
    "beq_swapped": "x: beq x0, a0, x",
    "bne_swapped": "x: bne x0, a0, x",
    "swapped_far": "x: nop\n.space 256\nbeq x0, a0, x\nbne x0, a0, x",
    "dot_plus": "j .+4\nnop\nnop",
    "dot_beq": "beq a0, x0, .+4\nnop",
    "dot": "x: j .",
    "label_plus": "x: nop\nj x+2",
    "label_minus": "beqz_target: beq a0, x0, y-2\nnop\ny: nop",
}

# A numeric target is relocated, as without "c": ptasm's bytes without the model.
AS_WITHOUT_C = {
    "number_beq": "beq a0, x0, 8",
    "number_bne": "bne a0, x0, 8",
}

# Branches and jumps in a loop, at and just past each reach, both ways.
for name, op, reach in (("beqz", "beqz a0,", 256), ("bnez", "bnez a0,", 256), ("j", "j", 2048), ("jal", "jal ra,", 2048)):
    for past in (0, 2):
        SAME[f"{name}_forward_{past}"] = f"{op} x\n.space {reach - 4 + past}\nx: nop"
        SAME[f"{name}_back_{past}"] = f"x: nop\n.space {reach - 2 + past}\n{op} x"
# Two branches, the first pushed out of reach by the second's growth.
SAME["grows"] = "beqz a0, x\nbeqz a0, y\n.space 248\nx: nop\n.space 8\ny: nop"
SAME["rvc"] = ".option norvc\naddi a0, a0, 1\n.option rvc\naddi a0, a0, 1"
SAME["push"] = ".option push\n.option norvc\nx: addi a0, a0, 1\nj x\nbeqz a0, x\n.option pop\naddi a0, a0, 1\nj x"
SAME["align"] = "addi a0, a0, 1\n.p2align 3\nnop\n.p2align 4\nret"
SAME["norvc_align"] = "addi a0, a0, 1\n.option norvc\n.p2align 3\nnop"

# Another file's target, written compressed: the 32-bit form.
TWINS = {
    "written_beqz": ("c.beqz a0, far\nc.bnez a0, far", "beq a0, x0, far\nbne a0, x0, far"),
}

# Two objects linked give the same program.
LINKED = {
    "link_call": ("_start: call f\ntail f\n.extern f", ".globl f\nf: ret"),
}

failures = []
for name, source in SAME.items():
    try:
        llvm, ours = assemble(name, source)
        if text(llvm) != text(ours):
            failures.append(f"{name}: llvm-mc {text(llvm)}\n    ptasm {text(ours)}")
    except RuntimeError as error:
        failures.append(f"{name}: {error}")
for name, source in AS_WITHOUT_C.items():
    try:
        ours = assemble(name, source)[1]
        plain = work / f"{name}.plain.o"
        run(PTASM, "-m", MACHINE, "-f", "elf", "-o", plain, work / f"{name}.s")
        if text(ours) != text(plain):
            failures.append(f"{name}: without c {text(plain)}\n    with c {text(ours)}")
    except RuntimeError as error:
        failures.append(f"{name}: {error}")
for name, (source, twin) in TWINS.items():
    try:
        ours = assemble(name, source)[1]
        other, plain = work / f"{name}.plain.s", work / f"{name}.plain.o"
        other.write_text(twin + "\n")
        run(PTASM, "-m", MACHINE, "-f", "elf", "-o", plain, other)
        if text(ours) != text(plain):
            failures.append(f"{name}: as 32-bit {text(plain)}\n    written {text(ours)}")
    except RuntimeError as error:
        failures.append(f"{name}: {error}")
for name, sources in LINKED.items():
    try:
        objects = [assemble(f"{name}{i}", source) for i, source in enumerate(sources)]
        programs = []
        for side, tool in enumerate(("llvm", "ptasm")):
            program = work / f"{name}.{tool}.elf"
            run(LLD, "-Ttext=0x10000", "-e", "_start", "-o", program, *(pair[side] for pair in objects))
            programs.append(text(program)[0])
        if programs[0] != programs[1]:
            failures.append(f"{name}: llvm-mc {programs[0]}\n    ptasm {programs[1]}")
    except RuntimeError as error:
        failures.append(f"{name}: {error}")

# .option, against GNU as too (its bytes: it keeps relocations llvm-mc resolves).
for name in ("rvc", "push") if GNU_AS else ():
    try:
        ours = assemble(name, SAME[name])[1]
        gnu = work / f"{name}.gnu.o"
        run(GNU_AS, "-march=rv32ic", "-mabi=ilp32", "-mno-relax", "-o", gnu, work / f"{name}.s")
        run(LLD, "-Ttext=0x10000", "-e", "0", "-o", f"{gnu}.elf", gnu)
        run(LLD, "-Ttext=0x10000", "-e", "0", "-o", f"{ours}.elf", ours)
        if text(f"{gnu}.elf")[0] != text(f"{ours}.elf")[0]:
            failures.append(f"{name}: GNU as {text(f'{gnu}.elf')[0]}\n    ptasm {text(f'{ours}.elf')[0]}")
    except RuntimeError as error:
        failures.append(f"{name} (GNU as): {error}")

print(f"{len(SAME) + len(AS_WITHOUT_C) + len(TWINS) + len(LINKED)} cases, {len(failures)} failed")
print("\n".join(failures))
sys.exit(1 if failures else 0)

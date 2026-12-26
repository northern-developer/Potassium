#!/usr/bin/env python3
"""MSP430's semantics against openMSP430 and Renode (0.3:E20.T103).

Each program in tests/rtl/msp430/ is assembled by ptasm, linked at 0xF000
and run on the semantics tester, on openMSP430 under Verilator and on
Renode's CPU.MSP430X, until an instruction jumps to itself. After each
instruction the address, SP, SR's C, Z, N and V and R4 to R15 are compared,
and at the end the data memory. The tester must equal the RTL; Renode's
differences from the tester must be exactly those in renode-known.txt (TI's
SLAU144K decides which is right). Standard-library Python only.
"""
import argparse
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path[:0] = [HERE, os.path.join(HERE, "..", "semantics")]
import ptsem  # noqa: E402
from build_openmsp430 import build  # noqa: E402

CODE, DATA, DATA_WORDS, STEPS = 0xF000, 0x200, 512, 5000
BSS = 0x300
NAMES = ["address", "SP", "SR"] + ["R%d" % n for n in range(4, 16)]
FLAGS = 0x0107  # C, Z, N and V


def run(command, **options):
    result = subprocess.run(command, capture_output=True, text=True, timeout=300, **options)
    if result.returncode != 0:
        sys.exit("%s failed:\n%s%s" % (command[0], result.stdout[-2000:], result.stderr[-2000:]))
    return result.stdout


def load_elf(path):
    """An ELF32 little-endian executable's entry and loaded bytes."""
    with open(path, "rb") as handle:
        data = handle.read()
    entry, table = struct.unpack_from("<II", data, 24)
    size, count = struct.unpack_from("<HH", data, 42)
    memory = {}
    for i in range(count):
        kind, offset, _, address, length = struct.unpack_from("<IIIII", data, table + i * size)
        if kind == 1:
            for j, byte in enumerate(data[offset:offset + length]):
                memory[address + j] = byte
    return entry, memory


def assemble(options, machine_path, program, out):
    """The program's entry and bytes. One with its own .ORG at CODE is
    assembled to S-records; the others to ELF, linked by ld.lld."""
    command = [options.ptasm, program, "-m", machine_path]
    with open(program) as handle:
        absolute = ".ORG 0x%X\n" % CODE in handle.read()
    if absolute:
        run(command + ["-f", "srec", "-o", out + ".srec"])
        image = argparse.Namespace(memory={})
        ptsem.load_srec(out + ".srec", image)
        return CODE, image.memory
    run(command + ["-f", "elf", "-o", out + ".o"])
    run([options.ld, "--image-base=0", "-Ttext=0x%x" % CODE, "--section-start=.bss=0x%x" % BSS,
         "-o", out + ".elf", out + ".o"])
    return load_elf(out + ".elf")


def on_tester(ptasm, machine_path, program, entry, memory):
    machine = ptsem.Machine(ptsem.forms_of(ptasm, machine_path, program))
    machine.memory.update(memory)
    machine.pc = entry
    states = []
    for _ in range(STEPS):
        entries = machine.decode(machine.pc)
        step = ptsem.Step(machine, entries[0], machine.pc)
        ptsem.run_step(machine, step, entries)
        step.commit()
        after = step.pc if step.pc is not None else (machine.pc + entries[0]["size"]) & 0xFFFF
        sp, sr = (machine.read_register(machine.names[name]) for name in ("SP", "SR"))
        states.append([machine.pc, sp, sr & FLAGS] + [machine.read_register("R%d" % n) for n in range(4, 16)])
        if after == machine.pc:
            words = [machine.memory.get(a, 0) | machine.memory.get(a + 1, 0) << 8
                     for a in range(DATA, DATA + 2 * DATA_WORDS, 2)]
            return states, words
        machine.pc = after
    sys.exit("%s: still running after %d instructions" % (program, STEPS))


def on_rtl(bench, work, entry, memory):
    words = [memory.get(a, 0) | memory.get(a + 1, 0) << 8 for a in range(CODE, 0x10000, 2)]
    words[-1] = entry  # the reset vector
    image = os.path.join(work, "pmem.hex")
    with open(image, "w") as handle:
        handle.write("".join("%04x\n" % word for word in words))
    output = run([bench, "+pmem=" + image])
    states, data = [], []
    for line in output.splitlines():
        parts = line.split()
        if parts[:1] == ["I"]:
            state = [int(part, 16) for part in parts[1:]]
            state[2] &= FLAGS
            states.append(state)
        elif parts[:1] == ["M"]:
            data.append(int(parts[2], 16))
    if len(data) != DATA_WORDS:
        sys.exit("openMSP430 did not reach the end:\n" + output[-2000:])
    return states, data


def on_renode(renode, work, entry, memory, steps):
    platform = os.path.join(work, "msp430.repl")
    with open(platform, "w") as handle:
        handle.write('cpu: CPU.MSP430X @ sysbus\n    cpuType: "msp430x"\n\n'
                     "ram: Memory.ArrayMemory @ sysbus 0x%x\n    size: 0x%x\n\n"
                     "rom: Memory.ArrayMemory @ sysbus 0x%x\n    size: 0x1000\n" % (DATA, 2 * DATA_WORDS, CODE))
    lines = ["mach create", "machine LoadPlatformDescription @" + platform, *("sysbus WriteByte 0x%x 0x%x" % item for item in sorted(memory.items())),
             "cpu PC 0x%x" % entry, "cpu ExecutionMode SingleStep", "start"]
    for _ in range(steps):
        lines += ["cpu PC", "cpu Step"] + ["cpu " + name for name in NAMES[1:]]
    lines += ["sysbus ReadWord %d" % (DATA + 2 * i) for i in range(DATA_WORDS)] + ["quit"]
    script = os.path.join(work, "msp430.resc")
    with open(script, "w") as handle:
        handle.write("\n".join(lines) + "\n")
    output = run([renode, "--disable-xwt", "--console", "--plain", "-e", "include @" + script], cwd=work)
    values = [int(line, 16) for line in output.splitlines() if re.fullmatch(r"\s*0x[0-9A-Fa-f]+\s*", line)]
    each = len(NAMES) + 1  # PC, Step's own result, the registers
    if len(values) != each * steps + DATA_WORDS:
        sys.exit("Renode gave %d values, not %d:\n%s" % (len(values), each * steps + DATA_WORDS, output[-2000:]))
    states = []
    for n in range(steps):
        group = values[n * each:(n + 1) * each]
        states.append([group[0]] + group[2:])
        states[-1][2] &= FLAGS
    return states, values[each * steps:]


def differences(program, first, second, names):
    """"program step field tester=... <name>=..." for each difference."""
    found = []
    (states, data), (other_states, other_data) = first, second
    if len(states) != len(other_states):
        found.append("%s: %d instructions, %s %d" % (program, len(states), names, len(other_states)))
    for step, (mine, theirs) in enumerate(zip(states, other_states)):
        found += ["%s step %d at %04x: %s tester=%04x %s=%04x" % (program, step, mine[0], name, a, names, b)
                  for name, a, b in zip(NAMES, mine, theirs) if a != b]
    found += ["%s memory %04x: tester=%04x %s=%04x" % (program, DATA + 2 * i, a, names, b)
              for i, (a, b) in enumerate(zip(data, other_data)) if a != b]
    return found


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("ptasm", "machine", "verilator", "source", "renode", "work"):
        parser.add_argument("--" + name, required=True)
    parser.add_argument("--ld", default="ld.lld")
    options = parser.parse_args()
    work = os.path.abspath(options.work)
    os.makedirs(work, exist_ok=True)
    machine_path = os.path.abspath(options.machine)
    bench = build(options.verilator, options.source, os.path.join(work, "openmsp430"))
    folder = os.path.join(HERE, "msp430")
    wrong, renode_found, ran = [], [], set()
    for name in sorted(n for n in os.listdir(folder) if n.endswith(".asm")):
        program = os.path.join(folder, name)
        entry, memory = assemble(options, machine_path, program, os.path.join(work, name[:-4]))
        try:
            tester = on_tester(options.ptasm, machine_path, program, entry, memory)
        except ptsem.Failure as failure:
            sys.exit("%s: FAIL %s" % (name, failure))
        wrong += differences(name, tester, on_rtl(bench, work, entry, memory), "openMSP430")
        renode_found += differences(name, tester, on_renode(options.renode, work, entry, memory, len(tester[0])), "Renode")
        print("%s: %d instructions" % (name, len(tester[0])))
    with open(os.path.join(folder, "renode-known.txt")) as handle:
        known = [line.strip() for line in handle if line.strip() and not line.startswith("#")]
    with open(os.path.join(work, "renode-found.txt"), "w") as handle:
        handle.write("".join(line + "\n" for line in renode_found))
    wrong += ["not listed: " + line for line in renode_found if line not in known]
    wrong += ["listed, but gone: " + line for line in known if line not in renode_found]
    print("\n".join(wrong[:60]) if wrong else "openMSP430 agrees; Renode differs as listed (%d)" % len(known))
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()

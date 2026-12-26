#!/usr/bin/env python3
"""Cross-checks the semantics tester against Sail, RISC-V's formal
specification (plan 0.3:E20.T110).

Usage: sail_check.py PTASM RV32I.json SAIL_RISCV_SIM FOLDER... [--plant]

Each program in each FOLDER is assembled and run by the tester as for QEMU
(qemu_check.py), and run on Sail from the same bytes, through Sail's GDB
server, with a breakpoint at the tester's last PC: the 32 registers, the PC
and every byte the program stored must agree. Sail runs with its own default
RV32 configuration, changed only as sail-rv32.json says.

With --plant, the check checks itself: SLL's operands are swapped in a copy
of the machine file, the programs' "; expect:" lines are left out (the
tester would stop at them), and the exit status is 0 only if shifts.asm,
and no other program, differs. Standard-library Python only.
"""

import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)  # -I leaves it out
sys.dont_write_bytecode = True
from ptsem import model_of  # noqa: E402
from qemu_check import Gdb, free_port  # noqa: E402

RELEASE = "0.17.1"
ORG = 0x80000000  # main memory in Sail's default configuration
STOPS = 100


def without_comments(text):
    """Sail's configuration is JSON with // comments."""
    return re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*', lambda m: m.group(1) or "", text)


def apply(config, changes, path=""):
    for key, value in changes.items():
        if key not in config:
            raise SystemExit("sail-rv32.json: Sail's default configuration has no %s%s" % (path, key))
        if isinstance(value, dict) and isinstance(config[key], dict):
            apply(config[key], value, path + key + ".")
        else:
            config[key] = value


def configuration(sim, work):
    version = subprocess.run([sim, "--version"], capture_output=True, text=True, check=True).stdout.strip()
    if version != RELEASE:
        raise SystemExit("%s is Sail %s; this check is for Sail %s" % (sim, version, RELEASE))
    default = subprocess.run([sim, "--rv32", "--print-default-config"],
                             capture_output=True, text=True, check=True).stdout
    config = json.loads(without_comments(default))
    with open(os.path.join(HERE, "sail-rv32.json")) as handle:
        apply(config, json.load(handle))
    path = os.path.join(work, "config.json")
    with open(path, "w") as handle:
        json.dump(config, handle)
    return path


def executable(path, org, code):
    """ptasm's ELF is relocatable, which Sail doesn't place: the raw bytes
    in an executable ELF32 of one segment."""
    with open(path, "wb") as out:
        out.write(b"\x7fELF\x01\x01\x01" + bytes(9))
        out.write(struct.pack("<HHIIIIIHHHHHH", 2, 243, 1, org, 52, 0, 0, 52, 32, 1, 40, 0, 0))
        out.write(struct.pack("<IIIIIIII", 1, 84, org, org, len(code), len(code), 7, 4) + code)


def sail_state(sim, config, elf, log, stop, addresses):
    port = free_port()
    with open(log, "w") as out:
        process = subprocess.Popen([sim, "--config", config, "--gdb-server-port", str(port), elf],
                                   stdout=out, stderr=out)
    try:
        gdb = Gdb(port)
        gdb.send("?")
        if gdb.send("Z0,%x,4" % stop) != "OK":
            raise RuntimeError("no breakpoint at 0x%x" % stop)
        # Sail leaves its device tree's address in R11; the tester starts at 0.
        if gdb.send("Pb=00000000") != "OK":
            raise RuntimeError("R11 not cleared")
        # Sail's "c" may return before the breakpoint: go on until it is there.
        for _ in range(STOPS):
            gdb.send("c")
            raw = bytes.fromhex(gdb.send("g"))
            values = [int.from_bytes(raw[i * 4:i * 4 + 4], "little") for i in range(33)]
            if values[32] == stop:
                break
        else:
            raise RuntimeError("not at 0x%x after %d continues, but at 0x%x" % (stop, STOPS, values[32]))
        return values, {address: int(gdb.send("m%x,1" % address), 16) for address in addresses}
    finally:
        process.kill()
        process.wait()


def check(ptasm, machine, program, sim, config, work):
    with open(program) as handle:
        placed = re.search(r";\s*org:\s*(\S+)", handle.read())
    org = int(placed.group(1), 0) if placed else ORG
    at = [] if placed else ["--org", str(org)]
    state_path = os.path.join(work, "state.json")
    tester = subprocess.run([sys.executable, "-I", os.path.join(HERE, "ptsem.py"), ptasm, machine, program,
                             *at, "--state", state_path], capture_output=True, text=True)
    if tester.returncode != 0:
        raise RuntimeError("the tester: " + (tester.stdout + tester.stderr).strip())
    with open(state_path) as handle:
        state = json.load(handle)
    binary = os.path.join(work, "program.bin")
    subprocess.run([ptasm, program, "-m", machine, *model_of(program), "-f", "bin", *at, "-o", binary],
                   check=True)
    elf = os.path.join(work, "program.elf")
    with open(binary, "rb") as handle:
        executable(elf, org, handle.read())
    values, memory = sail_state(sim, config, elf, os.path.join(work, "sail.log"), state["pc"],
                                [int(address) for address in state["memory"]])
    problems = ["R%d: Sail 0x%x, the tester 0x%x" % (n, values[n], state["registers"]["R%d" % n])
                for n in range(32) if values[n] != state["registers"]["R%d" % n]]
    if values[32] != state["pc"]:
        problems.append("PC: Sail 0x%x, the tester 0x%x" % (values[32], state["pc"]))
    problems += ["mem8[0x%x]: Sail 0x%x, the tester 0x%x" % (int(address), memory[int(address)], byte)
                 for address, byte in state["memory"].items() if memory[int(address)] != byte]
    return problems


def plant(machine, programs, work):
    """The copies --plant runs: the machine file with SLL's operands swapped,
    and the programs without their expectations."""
    machines = os.path.join(work, "machines")
    shutil.copytree(os.path.dirname(os.path.abspath(machine)), machines)
    planted = os.path.join(machines, os.path.basename(machine))
    with open(planted) as handle:
        text = handle.read()
    right = "set(rd, shl(rs1, and(rs2, 31)))"
    if text.count(right) != 1:
        raise SystemExit("--plant: %s hasn't SLL's rule, %s, once" % (machine, right))
    with open(planted, "w") as handle:
        handle.write(text.replace(right, "set(rd, shl(rs2, and(rs1, 31)))"))
    copies = []
    for number, program in enumerate(programs):
        folder = os.path.join(work, str(number))
        os.mkdir(folder)
        copies.append(os.path.join(folder, os.path.basename(program)))
        with open(program) as source, open(copies[-1], "w") as copy:
            copy.write(re.sub(r";\s*expect:.*", "", source.read()))
    return planted, copies


def main():
    arguments = sys.argv[1:]
    planted = "--plant" in arguments
    if planted:
        arguments.remove("--plant")
    ptasm, machine, sim, *folders = arguments
    programs = [os.path.join(folder, name) for folder in folders
                for name in sorted(os.listdir(folder)) if name.endswith((".s", ".asm"))]
    if not programs:
        raise SystemExit("no programs in %s" % " ".join(folders))
    differing, failed = [], []
    with tempfile.TemporaryDirectory() as top:
        config = configuration(sim, top)
        if planted:
            machine, programs = plant(machine, programs, top)
        for program in programs:
            name = os.path.basename(program)
            with tempfile.TemporaryDirectory(dir=top) as work:
                try:
                    problems = check(ptasm, machine, program, sim, config, work)
                except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as error:
                    failed.append(name)
                    print("%s: FAILED %s" % (name, error))
                    continue
            if problems:
                differing.append(name)
                for problem in problems:
                    print("%s: DIFFERS %s" % (name, problem))
            else:
                print("%s: Sail agrees" % name)
    if planted:
        sys.exit(0 if differing == ["shifts.asm"] and not failed else 1)
    sys.exit(1 if differing or failed else 0)


if __name__ == "__main__":
    main()

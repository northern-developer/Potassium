#!/usr/bin/env python3
"""The three-way check (plans 0.3:E18.T60, T24): the same programs on the
semantics tester, QEMU's own target and the one ptsim writes, for OR1K
(`or1ka`, beside QEMU's `or1k`) and RV32I (`riscv32a`, beside `riscv32`).

Usage: qemu_model.py PTASM PTSIM SOURCE QEMU_SOURCE WORK [GCC [GDB [LLDB
                     [PTBSP OR1K_LD RISCV_LD [RISCV_GDB]]]]]

SOURCE is ptasm's source tree; QEMU_SOURCE a QEMU source tree at the
pinned commit, copied once into WORK/qemu (WORK/qemu is used as it is
after that: delete WORK for a new QEMU). ptsim writes each target with
its board; scripts/register_qemu.py adds it beside QEMU's own; one
build, WORK/build, holds all four system emulators. Its job count is
CMAKE_BUILD_PARALLEL_LEVEL's, and CMAKE_C_COMPILER_LAUNCHER, when set,
runs its compiler, as for ptasm's own build.

The programs: each CPU's semantics folder, and, with GCC (GCC for
OpenRISC 1000), a C program compiled at -O0 and -O2 for OR1K. Each runs
on the tester and on both QEMUs (tests/semantics/qemu_check.py), and each
QEMU's registers, flags and stores must equal the tester's, but for a
target's known differences, which must still differ. A CPU's `-known`
folder holds where QEMU's own target departs from the spec (plan
0.3:E18.T19): the generated target must agree with the tester on them,
and QEMU's must differ in exactly what its `departs` lists.

Then the debugger hooks (plan 0.3:E18.T18), for each CPU whose machine
file has `debug.gdb`: tests/ptsim/gdb_check.py on its two emulators,
through GDB's remote protocol; with GDB (GDB for OpenRISC 1000), a GDB
session on OR1K's; with RISCV_GDB (a GDB that takes RISC-V, such as
gdb-multiarch) and with LLDB, a session of each on RV32I's. Any of the
optional arguments may be "-", for none.

Then the interrupts (plan 0.3:E18.T63): each CPU's interrupt programs
(tests/ptbsp/programs), linked with ptbsp's start-up code and the CPU's
linker as ptbsp's run checks link them, on both emulators, each of which
must end the run with exit status 0. A program never taking its
interrupt runs until the timeout. Any of the optional arguments given as
`-` is none.
Standard-library Python only.
"""

import json
import os
import shutil
import subprocess
import sys

# Each CPU: its machine file, the target ptsim writes and its board; QEMU's
# own target beside it (its folder, its system emulator, its poison.h
# macro or "-"); its semantics folders; the generated target's known
# differences from the tester, each until the Ticket that removes it (a
# program that now agrees must leave the list); and where QEMU's own
# departs from the spec, each program of the -known folder with exactly
# what differs and why.
TARGETS = [
    {
        "cpu": "OR1K", "name": "or1ka", "board": "or1k-virt",
        "beside": "or1k", "emulator": "or1k", "poison": "OR1K", "stock": ["-M", "virt"],
        "folder": "or1k", "known": {},
        "interrupts": ["OR1K-timer.asm", "OR1K-uart.asm"], "linker": [],
        "departs": {
            "sub-overflow.asm": ({"R6", "R8", "R10"}, "l.sub never sets SR.OV on a signed overflow"),
            "refused-spr.asm": ({"R20", "R21"}, "an SPR access refused in user mode saves the next instruction's "
                                                "address in EPCR and EEAR, not its own"),
            "misaligned.asm": ({"R5", "R20", "R21", "R23", "mem8[0x100002]"},
                               "a misaligned load or store never raises alignment"),
        },
    },
    {
        "cpu": "RV32I", "name": "riscv32a", "board": "riscv-virt",
        "beside": "riscv", "emulator": "riscv32", "poison": "-",
        "folder": "rv32i", "known": {},
        "departs": {
            "warl-mtvec.asm": ({"R7"}, "a write to mtvec with a reserved MODE is dropped whole, its BASE too"),
        },
        "interrupts": ["RV32I-timer.asm", "RV32I-uart.asm", "RV32I-software.asm"], "linker": ["-melf32lriscv"],
        "stock": ["-M", "virt", "-bios", "none"],
    },
    # RV32I's ibex model (plan 0.3:E20.T30), beside the same QEMU target,
    # whose -cpu lowrisc-ibex qemu_check.py picks for its programs. Its
    # debugger and interrupts are RV32I's, checked above.
    {
        "cpu": "RV32I", "model": "ibex", "name": "riscv32ibex", "board": "riscv-virt",
        "beside": "riscv", "emulator": "riscv32", "poison": "-",
        "folder": "rv32i-ibex", "known": {}, "interrupts": [],
        "departs": {
            "ibex-csrs.asm": ({"R6", "R7", "R8", "R9", "R10", "R15", "R16", "R20", "R21", "R26"},
                              "lowrisc-ibex reads time, which Ibex hasn't, traps cpuctrlsts and mnval, which it "
                              "has, and resets misa, marchid, mstatus and mtvec to other values"),
        },
    },
]


def run(command, **options):
    print("+ " + " ".join(command), flush=True)
    subprocess.run(command, check=True, **options)


def build_qemu(qemu_source, work, here):
    """One build holding each target's two system emulators: their paths, by
    the target's name."""
    qemu = os.path.join(work, "qemu")
    if not os.path.isdir(qemu):
        def top_level(folder, names):  # the source's own history and build, not its files
            return [name for name in names if folder == qemu_source and name in (".git", "build")]

        shutil.copytree(qemu_source, qemu, symlinks=True, ignore=top_level)
    for target in TARGETS:
        run([sys.executable, "-I", os.path.normpath(os.path.join(here, "..", "..", "scripts", "register_qemu.py")), qemu, os.path.join(work, target["name"]),
             target["name"], target["beside"], target["emulator"], target["poison"]])
    emulators = list(dict.fromkeys(name for target in TARGETS for name in (target["emulator"], target["name"])))
    build = os.path.join(work, "build")
    # Configured again when the target list changed, so that an existing build gets a new target.
    targets = "--target-list=" + ",".join(name + "-softmmu" for name in emulators)
    configured = os.path.join(build, "target-list")
    before = None
    if os.path.exists(os.path.join(build, "build.ninja")) and os.path.exists(configured):
        with open(configured) as handle:
            before = handle.read()
    if before != targets:
        os.makedirs(build, exist_ok=True)
        configure = [os.path.join(qemu, "configure"),
                     targets,
                     "--disable-rust", "--disable-docs", "--disable-tools", "--disable-guest-agent"]
        launcher = os.environ.get("CMAKE_C_COMPILER_LAUNCHER")
        if launcher:
            configure.append("--cc=%s cc" % launcher)
        run(configure, cwd=build)
        with open(configured, "w") as handle:
            handle.write(targets)
    jobs = os.environ.get("CMAKE_BUILD_PARALLEL_LEVEL")
    run(["ninja"] + (["-j", jobs] if jobs else []) + ["qemu-system-" + name for name in emulators], cwd=build)
    return {target["name"]: (os.path.join(build, "qemu-system-" + target["emulator"]),
                             os.path.join(build, "qemu-system-" + target["name"])) for target in TARGETS}


def gcc_programs(gcc, work, here):
    folder = os.path.join(work, "gcc")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(here, "qemu-model", "start.s")) as handle:
        start = handle.read()
    for level in ("O0", "O2"):
        compiled = os.path.join(folder, "compiled.s")
        run([gcc, "-" + level, "-fno-jump-tables", "-fno-reorder-functions", "-S",
             os.path.join(here, "qemu-model", "program.c"), "-o", compiled])
        with open(compiled) as handle:
            text = handle.read()
        os.remove(compiled)
        with open(os.path.join(folder, "gcc-%s.s" % level), "w") as handle:
            handle.write(start + text)
    return folder


def compare(ptasm, source, target, folders, qemu, generated):
    """Each program's differences on one QEMU, by name: an empty list when it agrees."""
    results = {}
    machine = os.path.join(source, "machines", target["cpu"] + ".json")
    board = os.path.join(source, "machines", target["board"] + ".board.json")
    for folder in folders:
        command = [sys.executable, "-I", os.path.join(source, "tests", "semantics", "qemu_check.py"), ptasm, machine,
                   folder, qemu, board] + (["--generated"] if generated else [])
        done = subprocess.run(command, capture_output=True, text=True)
        for line in done.stdout.splitlines():
            name, _, verdict = line.partition(": ")
            results.setdefault(name, [])
            if verdict != "QEMU agrees":
                results[name].append(verdict.removeprefix("DIFFERS "))
    return results


def check_departures(ptasm, source, target, qemu, generated):
    """The -known folder's programs: the generated target agrees with the
    tester; QEMU's own departs in exactly what is listed. The failures."""
    folder = os.path.join(source, "tests", "semantics", target["folder"] + "-known")
    if not os.path.isdir(folder):
        return 0
    label, failures = os.path.basename(qemu), 0
    for name, problems in sorted(compare(ptasm, source, target, [folder], qemu, generated).items()):
        wanted, why = target["departs"].get(name, (set(), "not listed"))
        found = {problem.split(":")[0] for problem in problems}
        if generated and problems:
            print("%s on %s: DIFFERS %s" % (name, label, "; ".join(problems)))
            failures += 1
        elif generated:
            print("%s on %s: agrees" % (name, label))
        elif found == wanted:
            print("%s on %s: departs, as known: %s (%s)" % (name, label, why, ", ".join(sorted(found))))
        else:
            print("%s on %s: departs otherwise than listed: %s; listed %s (%s)" % (
                name, label, "; ".join(problems) or "agrees", ", ".join(sorted(wanted)), why))
            failures += 1
    return failures


def check_programs(ptasm, source, target, folders, qemu, generated):
    """The programs both QEMUs must run as the tester does. The failures."""
    label, failures = os.path.basename(qemu), 0
    for name, problems in sorted(compare(ptasm, source, target, folders, qemu, generated).items()):
        problem = "; ".join(problems) or None
        known = target["known"].get(name) if generated else None
        if problem is None and known:
            print("%s on %s: agrees, but is listed as a known difference (%s): take it off" % (name, label, known))
            failures += 1
        elif problem is None:
            print("%s on %s: agrees" % (name, label))
        elif known:
            print("%s on %s: differs, as known: %s" % (name, label, known))
        else:
            print("%s on %s: DIFFERS %s" % (name, label, problem))
            failures += 1
    return failures


def check_debugger(ptasm, source, target, emulators, gdbs, lldb):
    """The debugger hooks, when the machine file has `debug.gdb`. The failures."""
    with open(os.path.join(source, "machines", target["cpu"] + ".json")) as handle:
        if "debug" not in json.load(handle):
            return 0
    command = [sys.executable, "-I", os.path.join(source, "tests", "ptsim", "gdb_check.py"), ptasm, source,
               target["cpu"], target["board"], *emulators]
    if gdbs.get(target["cpu"]):
        command += ["--gdb", gdbs[target["cpu"]]]
    if lldb and target["cpu"] == "RV32I":
        command += ["--lldb", lldb]
    done = subprocess.run(command, capture_output=True, text=True)
    print((done.stdout + done.stderr).rstrip())
    return 0 if done.returncode == 0 else 1


def check_interrupts(ptasm, ptbsp, linker, source, work, target, emulators):
    """The interrupt programs on both emulators: the failures."""
    folder = os.path.join(work, "interrupts", target["cpu"])
    shutil.rmtree(folder, ignore_errors=True)
    os.makedirs(folder)
    run([ptbsp, "--board", target["board"], "-o", folder])
    run([ptasm, os.path.join(folder, "start.asm"), "-m", target["cpu"], "--include-dir", folder, "-f", "elf",
         "-o", os.path.join(folder, "start.o")])
    failures = 0
    for program in target["interrupts"]:
        stem = os.path.splitext(program)[0]
        main_o = os.path.join(folder, stem + ".o")
        elf = os.path.join(folder, stem + ".elf")
        run([ptasm, os.path.join(source, "tests", "ptbsp", "programs", program), "-m", target["cpu"],
             "--include-dir", folder, "-f", "elf", "-o", main_o])
        run([linker] + target["linker"] + ["-T", os.path.join(folder, "link.ld"), os.path.join(folder, "start.o"),
                                           main_o, "-o", elf])
        stock, generated = emulators
        for qemu, machine in ((stock, target["stock"]), (generated, ["-M", target["board"]])):
            loader = "loader,file=" + elf
            try:
                done = subprocess.run([qemu, *machine, "-nographic", "-monitor", "none", "-serial", "none",
                                       "-device", loader], capture_output=True, text=True, timeout=20)
                status = done.returncode
            except subprocess.TimeoutExpired:
                status = "timeout"
            name = os.path.basename(qemu)
            if status == 0:
                print("%s on %s: exit 0" % (program, name))
            else:
                print("FAIL %s on %s: exit %s, expected 0" % (program, name, status))
                failures += 1
    return failures


def main():
    if len(sys.argv) not in (6, 7, 8, 9, 12, 13):
        sys.exit(__doc__.split("\n\n")[1])
    ptasm, ptsim, source, qemu_source, work = (os.path.abspath(path) for path in sys.argv[1:6])
    gcc = sys.argv[6] if len(sys.argv) > 6 and sys.argv[6] != "-" else None
    gdbs = {"OR1K": sys.argv[7] if len(sys.argv) > 7 and sys.argv[7] != "-" else None,
            "RV32I": sys.argv[12] if len(sys.argv) > 12 and sys.argv[12] != "-" else None}
    lldb = sys.argv[8] if len(sys.argv) > 8 and sys.argv[8] != "-" else None
    ptbsp = sys.argv[9] if len(sys.argv) > 9 else None
    linkers = {"OR1K": sys.argv[10], "RV32I": sys.argv[11]} if len(sys.argv) > 9 else {}
    here = os.path.join(source, "tests", "ptsim")
    os.makedirs(work, exist_ok=True)
    for target in TARGETS:
        made = os.path.join(work, target["name"])
        shutil.rmtree(made, ignore_errors=True)
        # No -m: the board names its machine file and model, RV32I's with M.
        # A target of another model names both.
        model = ["-m", target["cpu"], "--model", target["model"]] if "model" in target else []
        run([ptsim, "qemu", *model, "--board", target["board"], "--name", target["name"], "-o", made])
    emulators = build_qemu(qemu_source, work, here)
    gcc_folder = gcc_programs(gcc, work, here) if gcc else None
    failures = 0
    for target in TARGETS:
        folders = [os.path.join(source, "tests", "semantics", target["folder"])]
        if os.path.isdir(folders[0] + "-c"):  # its 16-bit forms
            folders.append(folders[0] + "-c")
        if gcc_folder and target["cpu"] == "OR1K":
            folders.append(gcc_folder)
        stock, generated = emulators[target["name"]]
        for qemu, is_generated in ((stock, False), (generated, True)):
            failures += check_departures(ptasm, source, target, qemu, is_generated)
            failures += check_programs(ptasm, source, target, folders, qemu, is_generated)
        if "model" in target:
            continue
        failures += check_debugger(ptasm, source, target, emulators[target["name"]], gdbs, lldb)
        if ptbsp and linkers.get(target["cpu"], "-") != "-":
            failures += check_interrupts(ptasm, ptbsp, linkers[target["cpu"]], source, work, target,
                                         emulators[target["name"]])
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

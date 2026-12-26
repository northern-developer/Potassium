#!/usr/bin/env python3
"""The Renode model checked against the stock models (plan 0.3:E19.T87): every
RV32I program of QEMU's check (tests/semantics/rv32i, rv32i-c and rv32i-known, as
qemu_model.py runs them) on three emulators: ptsim's generated Renode CPU
(`riscva`), Renode's stock `RiscV32`, and ptsim's QEMU model (`riscv32a`). Each
ends where the tester ends, and the registers (r1 to r31, the PC) and the bytes
the program stored must be equal on the three. A split is a line
`SPLIT name: ...`; it fails the check unless SPLITS lists it (with its reason),
and a listed split that has gone must come off the list.

Usage: renode_model.py PTASM PTSIM SOURCE RENODE QEMU_GENERATED WORK
                       (--built BUILD | REGISTER RENODE_SOURCE DECODETREE) [--plant]

RENODE is a portable Renode's launcher, copied into WORK with the library;
QEMU_GENERATED is the `qemu-system-riscv32a` qemu_model.py builds. With --built,
BUILD is renode_build.py's output (its target/ and renode/platform-lib/), made with
the riscv-virt board's model; without
it, or with --plant, the library is built in WORK from REGISTER
(scripts/register_renode.py), RENODE_SOURCE and DECODETREE. With --plant, one
translator rule is changed in the machine file ptsim writes the Renode CPU from
(SLL reads its operands the other way round): the check must then fail, on the
programs that shift. Standard-library Python only.
"""

import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "semantics"))
sys.path.insert(0, os.path.join(HERE, "..", "debug"))
import debug_session  # noqa: E402  (AckProxy: Renode's GDB server for a client in ack mode)
import ptsem  # noqa: E402  (a program's `; model:`)
import qemu_check  # noqa: E402  (its GDB client and QEMU's end state)
import renode_build  # noqa: E402


def _quiet(arguments):
    """AckProxy's threads end with a reset when Renode is killed: not news."""
    if not issubclass(arguments.exc_type, (ConnectionError, OSError)):
        sys.__excepthook__(arguments.exc_type, arguments.exc_value, arguments.exc_traceback)


threading.excepthook = _quiet
RAM = 0x80000000
REGISTERS = 33  # x0 to x31, then the PC, as GDB numbers them on all three
TIMEOUT = 60.0
# The stock CPU the board programs run on, as ptbsp's platform names it (0.3:E19.T86),
# with the board model's M extension (0.3:E20.T28), and with the privileged spec RV32I.system.json describes (1.12: an MRET or SRET below
# machine mode clears MPRV), as QEMU's check gives QEMU's own CPU (Renode's default is 1.11).
STOCK_CPU = "rv32imc_zicsr_zifencei"
PLATFORM = """mem: Memory.MappedMemory @ sysbus 0x{ram:x}
    size: 0x100000

cpu: CPU.{cls} @ sysbus
    cpuType: "{cpu_type}"{extra}
"""

# Where the three emulators don't agree, each until the Ticket that removes it:
# the program, then the pairs that differ and why.
SPLITS = {
    "exceptions.asm": ({"riscva/RiscV32", "RiscV32/riscv32a"},
                       "on an ECALL from supervisor or user mode the stock RiscV32 leaves mtval as the illegal SRET "
                       "before it set it (0x10200073); riscva, the tester, QEMU's model and Sail's set it to 0, as the "
                       "spec says; on the illegal instruction itself all of them give its bits"),
    "misa.asm": ({"riscva/RiscV32", "RiscV32/riscv32a"},
                 "the stock RiscV32's misa can be written: a write of 0 clears I, M and C; riscva, the tester, QEMU's "
                 "and Sail's keep it, and the spec allows both"),
}


def renode_state(launcher, work, name, cls, cpu_type, include, binary, stop, addresses, order):
    """What one Renode ends with, through its GDB server: the registers (r0 to
    r31, the PC) and the stored bytes, by address; the machine runs from RAM's
    start to a breakpoint at `stop`."""
    os.makedirs(work, exist_ok=True)
    platform = os.path.join(work, name + ".repl")
    with open(platform, "w", encoding="utf-8") as handle:
        handle.write(PLATFORM.format(ram=RAM, cls=cls, cpu_type=cpu_type,
                                      extra="\n    privilegedArchitecture: PrivilegedArchitecture.Priv1_12" if cls == "RiscV32" else ""))
    port = qemu_check.free_port()
    script = os.path.join(work, name + ".resc")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write(("include @%s\n" % include if include else "") + 'mach create "run"\n'
                     "machine LoadPlatformDescription @%s\n" % platform
                     + "sysbus LoadBinary @%s 0x%x\n" % (binary, RAM) + "machine StartGdbServer %d true\n" % port)
    home = os.path.join(work, "home-" + name)
    shutil.rmtree(home, ignore_errors=True)
    os.makedirs(home)
    log_path = os.path.join(work, name + ".log")
    environment = dict(os.environ, HOME=home, TMPDIR=home)
    with open(log_path, "w", encoding="utf-8") as log:
        process = subprocess.Popen([launcher, "--disable-gui", "--plain", "--port", "-1", "--config",
                                    os.path.join(home, "renode.config"), script], env=environment, stdout=log,
                                   stderr=subprocess.STDOUT)

    def started():
        with open(log_path, encoding="utf-8", errors="replace") as handle:
            return process.poll() is not None or "GDB server with all CPUs started" in handle.read()

    try:
        deadline = time.time() + TIMEOUT
        while not started():
            if time.time() > deadline:
                raise RuntimeError("Renode's GDB server didn't start; see %s" % log_path)
            time.sleep(0.2)
        if process.poll() is not None:
            raise RuntimeError("Renode ended; see %s" % log_path)
        gdb = qemu_check.Gdb(debug_session.AckProxy(port).port)
        gdb.sock.settimeout(TIMEOUT)
        gdb.send("?")
        if gdb.send("P%x=%s" % (REGISTERS - 1, RAM.to_bytes(4, order).hex())) != "OK":
            raise RuntimeError("Renode didn't take the PC, 0x%x" % RAM)
        if gdb.send("Z0,%x,4" % stop) != "OK":
            raise RuntimeError("Renode didn't take a breakpoint at 0x%x" % stop)
        gdb.send("c")
        raw = bytes.fromhex(gdb.send("g"))
        values = [int.from_bytes(raw[i * 4:i * 4 + 4], order) for i in range(REGISTERS)]
        memory = {address: int(gdb.send("m%x,1" % address), 16) for address in addresses}
        return values, memory
    finally:
        process.kill()
        process.wait()


def end_states(ptasm, source, program, emulators, work):
    """The ends of one program, by emulator: (registers, memory), or a string
    saying why a run gave none."""
    machine = os.path.join(source, "machines", "RV32I.json")
    org = qemu_check.board_of(machine, os.path.join(source, "machines", "riscv-virt.board.json"), True)["org"]
    state_path = os.path.join(work, "state.json")
    tester = subprocess.run([sys.executable, "-I", os.path.join(source, "tests", "semantics", "ptsem.py"), ptasm,
                             machine, program, "--org", str(org), "--state", state_path],
                            capture_output=True, text=True, check=False)
    if tester.returncode != 0:
        sys.exit("the tester on %s: %s" % (program, (tester.stdout + tester.stderr).strip()))
    with open(state_path, encoding="utf-8") as handle:
        state = json.load(handle)
    binary = os.path.join(work, "program.bin")
    subprocess.run([ptasm, program, "-m", machine, *ptsem.model_of(program), "-f", "bin", "--org", str(org), "-o", binary], check=True)
    addresses = [int(address) for address in state["memory"]]
    results = {}
    for name, run in emulators.items():
        try:
            results[name] = run(binary, state["pc"], addresses, "little", os.path.join(work, name))
        except (OSError, RuntimeError, ValueError) as error:
            results[name] = "%s: %s" % (name, error)
    return results


def differences(one, other):
    """Where two ends differ: register and byte names, with both values."""
    found = []
    for number in range(1, REGISTERS):
        if one[0][number] != other[0][number]:
            found.append("%s %#x, %#x" % ("PC" if number == REGISTERS - 1 else "r%d" % number, one[0][number],
                                          other[0][number]))
    for address in sorted(one[1]):
        if one[1][address] != other[1][address]:
            found.append("mem8[%#x] %#x, %#x" % (address, one[1][address], other[1][address]))
    return found


def check_program(ptasm, source, program, emulators, work, known):
    """One program on the three: the failures (0 or 1)."""
    name = os.path.basename(program)
    results = end_states(ptasm, source, program, emulators, work)
    problems = [result for result in results.values() if isinstance(result, str)]
    if problems:
        print("FAIL %s: %s" % (name, "; ".join(problems)))
        return 1
    generated, stock, model = (results[label] for label in ("riscva", "RiscV32", "riscv32a"))
    split = {pair: found for pair, found in (("riscva/RiscV32", differences(generated, stock)),
                                             ("riscva/riscv32a", differences(generated, model)),
                                             ("RiscV32/riscv32a", differences(stock, model))) if found}
    listed = known.get(name)
    if not split and listed:
        print("FAIL %s: the three agree, but it is listed as a split (%s): take it off" % (name, listed[1]))
        return 1
    if not split:
        print("%s: the three agree" % name)
        return 0
    text = "; ".join("%s: %s" % (pair, ", ".join(found[:6]) + (" ..." if len(found) > 6 else ""))
                     for pair, found in split.items())
    if listed and set(split) == listed[0]:
        print("%s: split, as known (%s): %s" % (name, listed[1], text))
        return 0
    print("SPLIT %s: %s" % (name, text))
    return 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("ptasm")
    parser.add_argument("ptsim")
    parser.add_argument("source")
    parser.add_argument("renode")
    parser.add_argument("qemu_generated")
    parser.add_argument("work")
    parser.add_argument("build", nargs="*", help="REGISTER RENODE_SOURCE DECODETREE, without --built")
    parser.add_argument("--built")
    parser.add_argument("--plant", action="store_true")
    args = parser.parse_args()
    ptasm, ptsim, source, renode, qemu, work = (os.path.abspath(path) for path in (
        args.ptasm, args.ptsim, args.source, args.renode, args.qemu_generated, args.work))
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    machine = os.path.join(source, "machines", "RV32I.json")
    if args.plant:  # the CPU's own machine file, one rule changed
        with open(machine, encoding="utf-8") as handle:
            text = handle.read()
        planted = text.replace("set(rd, shl(rs1, and(rs2, 31)))", "set(rd, shl(rs2, and(rs1, 31)))")
        if planted == text:
            sys.exit("the planted rule is not in RV32I.json")
        shutil.copytree(os.path.join(source, "machines"), os.path.join(work, "machines"))  # its system file beside it
        machine = os.path.join(work, "machines", "RV32I.json")
        with open(machine, "w", encoding="utf-8") as handle:
            handle.write(planted)
    home = os.path.join(work, "renode")
    shutil.copytree(os.path.dirname(os.path.realpath(renode)), home, symlinks=True)
    if args.built and not args.plant:
        build = os.path.abspath(args.built)
        shutil.copytree(os.path.join(build, "renode", "platform-lib"), os.path.join(home, "platform-lib"),
                        symlinks=True, dirs_exist_ok=True)
        include = os.path.join(build, "target", "Riscva.cs")
    else:
        if len(args.build) != 3:
            sys.exit("without --built, or with --plant, give REGISTER RENODE_SOURCE DECODETREE")
        register, renode_source, decodetree = (os.path.abspath(path) for path in args.build)
        build_folder = os.path.join(work, "build")
        target, _ = renode_build.build(ptsim, register, renode_source, decodetree, machine, build_folder, home,
                                       model=renode_build.board_model(os.path.join(source, "machines",
                                                                                   "riscv-virt.board.json")))
        include = os.path.join(target, "Riscva.cs")
    launcher = os.path.join(home, os.path.basename(renode))

    def on_renode(name, cls, cpu_type, include_file):
        return lambda binary, stop, addresses, order, folder: renode_state(
            launcher, folder, name, cls, cpu_type, include_file, binary, stop, addresses, order)

    board = qemu_check.board_of(os.path.join(source, "machines", "RV32I.json"),
                                os.path.join(source, "machines", "riscv-virt.board.json"), generated=True)

    def on_qemu(binary, stop, addresses, order, folder):
        values, memory = qemu_check.qemu_state(qemu, board, board["org"], binary, stop, REGISTERS - 1, addresses)
        return values[:REGISTERS], {int(address): byte for address, byte in memory.items()}

    emulators = {"riscva": on_renode("riscva", "Riscva", "rv32imc", include),
                 "RiscV32": on_renode("RiscV32", "RiscV32", STOCK_CPU, None), "riscv32a": on_qemu}
    failures, names = 0, set()
    for folder in ("rv32i", "rv32i-c", "rv32i-known"):
        folder = os.path.join(source, "tests", "semantics", folder)
        for name in sorted(os.listdir(folder)):
            if name.endswith((".s", ".asm")):
                names.add(name)
                with tempfile.TemporaryDirectory(dir=work) as scratch:
                    failures += check_program(ptasm, source, os.path.join(folder, name), emulators, scratch, SPLITS)
    for name in sorted(set(SPLITS) - names):
        print("FAIL %s: listed as a split, but there is no such program" % name)
        failures += 1
    print("%d programs failed" % failures if failures else "all programs agree on the three")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

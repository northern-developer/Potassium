#!/usr/bin/env python3
"""Cross-checks the semantics tester against QEMU (plan 0.2:E5.T1).

Usage: qemu_check.py PTASM MACHINE.json FOLDER QEMU_SYSTEM BOARD.json [--generated]

BOARD.json is a board file (plan 0.3:E1.T3) of a board QEMU has: its
"load" region's base is where a program goes. Each program in FOLDER is
assembled at that address (ptasm --org), run by the tester to its breakpoint, and run
in QEMU's system emulator from the same bytes: loaded raw, the PC set to
the start through GDB (QEMU's loader can't start a CPU at address 0, where
OR1K's RAM is), a GDB breakpoint at the tester's last PC. A program that
places itself with .ORG, as one with exception handlers at their
vectors, says where its first byte is in a comment, `; org: 0x100`, and is
assembled without --org (which would override its .ORGs); one that needs
another model than the default says `; model: virt` (ptsem.py); one whose
model needs more of QEMU's CPU says which properties, `; cpu: c=true`. Then QEMU's
registers (read through its GDB server), the flags, and every byte the
program stored must equal the tester's. A tester that only checks the
machine file against itself can't find the file's errors; this can.
With --generated, QEMU_SYSTEM is a target ptsim wrote (plan 0.3:E18.T60):
its board is the board file's, by name, and GDB sends the general
registers, then the PC, then the flags register. Standard-library
Python only.
"""

import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # -I leaves it out
from ptsem import model_of  # noqa: E402

# QEMU's own names, which a board file doesn't hold: the machine each
# board is, by the board's name, and, by processor, how many registers
# GDB sends after the GPRs, which of them is the PC and which the flags
# register (RV32I: pc; OR1K: ppc, npc and sr, npc the PC).
# RISC-V's CPU is the bare RV32I with what RV32I.system.json describes:
# M and C (the board's model has them), Zicsr, Zifencei, supervisor and user modes, PMP, and the 1.12
# privileged spec (an MRET or SRET below machine mode clears MPRV).
QEMU_MACHINES = {
    "riscv-virt": ["-M", "virt", "-bios", "none",
                   "-cpu", "rv32i,m=true,c=true,zicsr=true,zifencei=true,s=true,u=true,pmp=true,priv_spec=v1.12.0"],
    "or1k-virt": ["-M", "virt"],
}
MODEL_CPUS = {("--model", "ibex"): "lowrisc-ibex"}
GDB_REGISTERS = {"RV32I": {"extra": 1, "pc": 0}, "OR1K": {"extra": 3, "pc": 1, "sr": 2}}
# A generated target's: the PC, then its flags register, if it has one.
GENERATED_REGISTERS = {"extra": 1, "pc": 0}
GENERATED_WITH_FLAGS = {"extra": 2, "pc": 0, "sr": 1}
TIMEOUT = 20.0


class Gdb:
    """Just enough of GDB's remote protocol."""

    def __init__(self, port):
        deadline = time.time() + TIMEOUT
        while True:
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=TIMEOUT)
                break
            except OSError:
                if time.time() > deadline:
                    raise
                time.sleep(0.1)
        self.buffer = b""

    def send(self, command):
        payload = command.encode()
        self.sock.sendall(b"$" + payload + b"#%02x" % (sum(payload) & 0xFF))
        return self.reply()

    def reply(self):
        while True:
            start = self.buffer.find(b"$")
            end = self.buffer.find(b"#", start + 1) if start >= 0 else -1
            if start >= 0 and end >= 0 and len(self.buffer) >= end + 3:
                packet = self.buffer[start + 1:end].decode()
                self.buffer = self.buffer[end + 3:]
                self.sock.sendall(b"+")
                return packet
            chunk = self.sock.recv(4096)
            if not chunk:
                raise RuntimeError("QEMU closed the connection")
            self.buffer += chunk


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def qemu_state(qemu, board, org, binary, stop, regcount, addresses):
    port = free_port()
    process = subprocess.Popen(
        [qemu, *board["machine"], "-nographic", "-monitor", "none", "-serial", "none",
         "-device", "loader,file=%s,addr=0x%x,force-raw=on" % (binary, org),
         "-S", "-gdb", "tcp:127.0.0.1:%d" % port],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        gdb = Gdb(port)
        gdb.send("?")
        pc = org.to_bytes(4, board["order"]).hex()
        if gdb.send("P%x=%s" % (regcount + board["pc"], pc)) != "OK":
            raise RuntimeError("QEMU didn't take the PC, 0x%x" % org)
        if gdb.send("Z0,%x,4" % stop) != "OK":
            raise RuntimeError("QEMU didn't take a breakpoint at 0x%x" % stop)
        gdb.sock.settimeout(TIMEOUT)
        gdb.send("c")
        raw = bytes.fromhex(gdb.send("g"))
        values = [int.from_bytes(raw[i * 4:i * 4 + 4], board["order"]) for i in range(regcount + board["extra"])]
        memory = {}
        for address in addresses:
            reply = gdb.send("m%x,1" % address)
            memory[str(address)] = int(reply, 16)
        return values, memory
    finally:
        process.kill()
        process.wait()


def board_of(machine_path, board_path, generated=False):
    """What the run needs of the board file and the machine file."""
    with open(board_path) as handle:
        board_file = json.load(handle)
    with open(machine_path) as handle:
        machine = json.load(handle)
    if "description" not in machine:  # a test's file on a shipped one
        with open(os.path.join(os.path.dirname(machine_path), machine["include"][0])) as handle:
            machine = json.load(handle)
    name = os.path.basename(board_path)[:-len(".board.json")]
    processor = board_file["machine"]
    machine_options = ["-M", name] if generated else QEMU_MACHINES[name]
    if not generated:
        registers = GDB_REGISTERS[processor]
    elif "debug" in machine:
        registers = gdb_layout(machine)
    else:
        has_flags = any(entry.get("role") == "flags" for entry in machine.get("registers", {}).values()
                        if isinstance(entry, dict))
        registers = GENERATED_WITH_FLAGS if has_flags else GENERATED_REGISTERS
    return {"machine": machine_options, "processor": processor, **registers,
            "org": int(str(board_file["memory"][board_file["load"]]["base"]), 0),
            "order": machine["description"]["byteOrder"]}


def gdb_layout(machine):
    """A generated target's GDB registers after the general ones, from the
    machine file's debug.gdb: how many, which is the PC and which the flags
    register (plan 0.3:E18.T18)."""
    regcount = machine["description"]["regCount"]
    flags = {name.lower() for name, entry in machine.get("registers", {}).items()
             if isinstance(entry, dict) and entry.get("role") == "flags"}
    layout = {"extra": len(machine["debug"]["gdb"]["registers"]) - regcount}
    for number, entry in enumerate(machine["debug"]["gdb"]["registers"]):
        reads = (entry["register"] if isinstance(entry, dict) else entry).lower()
        if reads == "pc":
            layout["pc"] = number - regcount
        elif reads in flags:
            layout["sr"] = number - regcount
    return layout


def check(ptasm, machine_path, program, qemu, board, work):
    with open(program) as handle:
        source = handle.read()
    placed = re.search(r";\s*org:\s*(\S+)", source)
    needs = re.search(r";\s*cpu:\s*(\S+)", source)
    # A model that is a CPU QEMU has: that CPU, not the board's.
    cpu = MODEL_CPUS.get(tuple(model_of(program)))
    if cpu and "-cpu" in board["machine"]:
        options = list(board["machine"])
        options[options.index("-cpu") + 1] = cpu
        board = {**board, "machine": options}
    if needs and "-cpu" in board["machine"]:
        options = list(board["machine"])
        options[options.index("-cpu") + 1] += "," + needs.group(1)
        board = {**board, "machine": options}
    org = int(placed.group(1), 0) if placed else board["org"]
    at = [] if placed else ["--org", str(org)]
    state_path = os.path.join(work, "state.json")
    here = os.path.dirname(os.path.abspath(__file__))
    tester = subprocess.run([sys.executable, "-I", os.path.join(here, "ptsem.py"), ptasm, machine_path, program,
                             *at, "--state", state_path], capture_output=True, text=True)
    if tester.returncode != 0:
        return ["the tester: " + (tester.stdout + tester.stderr).strip()]
    with open(state_path) as handle:
        state = json.load(handle)
    binary = os.path.join(work, "program.bin")
    built = subprocess.run([ptasm, program, "-m", machine_path, *model_of(program), "-f", "bin", *at,
                            "-o", binary], capture_output=True, text=True)
    if built.returncode != 0:
        return ["ptasm: " + built.stderr.strip()]
    regcount = len(state["registers"])
    values, memory = qemu_state(qemu, board, org, binary, state["pc"], regcount, [int(a) for a in state["memory"]])
    problems = []
    for n in range(1, regcount):
        if values[n] != state["registers"]["R%d" % n]:
            problems.append("R%d: QEMU 0x%x, the tester 0x%x" % (n, values[n], state["registers"]["R%d" % n]))
    if board["processor"] == "RV32I" and values[regcount] != state["pc"]:
        problems.append("PC: QEMU 0x%x, the tester 0x%x" % (values[regcount], state["pc"]))
    if board["processor"] == "OR1K":
        sr = values[regcount + board["sr"]]
        for flag, bit in (("F", 9), ("CY", 10), ("OV", 11)):
            if (sr >> bit) & 1 != state["flags"].get(flag, 0):
                problems.append("%s: QEMU %d, the tester %d" % (flag, (sr >> bit) & 1, state["flags"].get(flag, 0)))
    for address, byte in state["memory"].items():
        if memory[address] != byte:
            problems.append("mem8[0x%x]: QEMU 0x%x, the tester 0x%x" % (int(address), memory[address], byte))
    return problems


def main():
    generated = sys.argv[6:] == ["--generated"]
    ptasm, machine_path, folder, qemu, board_path = sys.argv[1:6]
    board = board_of(machine_path, board_path, generated)
    programs = sorted(name for name in os.listdir(folder) if name.endswith((".s", ".asm")))
    failed = 0
    for name in programs:
        with tempfile.TemporaryDirectory() as work:
            try:
                problems = check(ptasm, machine_path, os.path.join(folder, name), qemu, board, work)
            except (OSError, RuntimeError, ValueError) as error:
                problems = ["QEMU: %s" % error]
        if problems:
            failed += 1
            for problem in problems:
                print("%s: DIFFERS %s" % (name, problem))
        else:
            print("%s: QEMU agrees" % name)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()

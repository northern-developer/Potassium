#!/usr/bin/env python3
"""The debugger hooks' check (plan 0.3:E18.T18): a generated target's
registers as GDB sees them, beside QEMU's own target.

Usage: gdb_check.py PTASM SOURCE CPU BOARD STOCK GENERATED [--gdb GDB] [--lldb LLDB]

CPU is a machine file of SOURCE's machines/ with `debug.gdb`, BOARD its
board's name; STOCK and GENERATED are QEMU's own system emulator for it
and the one ptsim wrote. Through GDB's remote protocol, on each: the
target description (qXfer:features:read) holds debug.gdb's feature, and
the generated one's registers are debug.gdb's, in its order, as the stock
one's are; every register reads by its number, and a general register
written by its number reads back. With GDB, a GDB for the CPU, and with
LLDB, the same session runs on both (the PC and a register written, the
registers, a breakpoint, a step) and must print the same, but for KNOWN's
registers. Standard-library Python only.
"""

import json
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "semantics"))
import qemu_check  # noqa: E402  (its GDB client and the board's options)

# Registers the generated target reads otherwise than QEMU's own, each
# until the Ticket that changes it.
KNOWN = {}


def start(qemu, board, binary):
    port = qemu_check.free_port()
    command = [qemu, *board["machine"], "-nographic", "-monitor", "none", "-serial", "none",
               "-S", "-gdb", "tcp:127.0.0.1:%d" % port]
    if binary:
        command += ["-device", "loader,file=%s,addr=0x%x,force-raw=on" % (binary, board["org"])]
    process = subprocess.Popen(command, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return process, port


def read_annex(gdb, annex):
    """A qXfer:features:read annex, whole."""
    data, offset = "", 0
    while True:
        reply = gdb.send("qXfer:features:read:%s:%x,%x" % (annex, offset, 0x800))
        if not reply or reply[0] not in "ml":
            raise RuntimeError("QEMU gave no %s (%r)" % (annex, reply))
        data += reply[1:]
        offset += len(reply) - 1
        if reply[0] == "l":
            return data


def description(gdb, feature):
    """The registers of the target description's `feature`, in order; None without it."""
    target = read_annex(gdb, "target.xml")
    for annex in ["target.xml"] + re.findall(r'<xi:include href="([^"]+)"', target):
        text = target if annex == "target.xml" else read_annex(gdb, annex)
        found = re.search(r'<feature name="%s">(.*?)</feature>' % re.escape(feature), text, re.S)
        if found:
            return re.findall(r'<reg name="([^"]+)"', found.group(1))
    return None


def protocol(qemu, board, feature, regcount, expected):
    """What the remote protocol shows of one QEMU: the problems, and its registers."""
    process, port = start(qemu, board, None)
    problems = []
    try:
        gdb = qemu_check.Gdb(port)
        gdb.send("?")
        names = description(gdb, feature)
        if names is None:
            return ["no feature %s in its target description" % feature], None
        if expected is not None and names != expected:
            problems.append("its registers are %s, not %s" % (" ".join(names), " ".join(expected)))
        for number in range(len(names)):
            reply = gdb.send("p%x" % number)
            if not re.fullmatch(r"[0-9a-f]{8}", reply):
                problems.append("register %d (%s) reads %r" % (number, names[number], reply))
        value = (0x12345678).to_bytes(4, board["order"]).hex()
        general = regcount - 1
        if gdb.send("P%x=%s" % (general, value)) != "OK" or gdb.send("p%x" % general) != value:
            problems.append("register %d (%s) doesn't read back what was written" % (general, names[general]))
        return problems, names
    finally:
        process.kill()
        process.wait()


def run_session(command, process):
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=60)
    finally:
        process.kill()
        process.wait()
    return (done.stdout + done.stderr).splitlines()


def gdb_session(gdb_program, qemu, board, binary, names):
    """A GDB session on one QEMU: its output, without the lines that name the
    port, and without where it stopped on connecting: each QEMU's reset PC
    (QEMU's or1k-virt starts at its boot address, 0 without a kernel; or1ka
    at the system file's reset vector), set before anything is shown."""
    process, port = start(qemu, board, binary)
    org, pc, general = board["org"], names["pc"], names["general"]
    commands = ["target remote 127.0.0.1:%d" % port, "set $%s = 0x%x" % (pc, org), "info registers",
                "set $%s = 0x1234" % general, "p/x $%s" % general, "break *0x%x" % (org + 12), "continue",
                "info registers", "stepi", "p/x $%s" % pc]
    lines = run_session([gdb_program, "-nx", "-batch"] + [part for command in commands for part in ("-ex", command)],
                        process)
    lines = [line for line in lines if "127.0.0.1" not in line]
    connected = next((index for index, line in enumerate(lines) if re.fullmatch(r"0x[0-9a-f]+ in \?\? \(\)", line)),
                     None)
    return lines[:connected] + lines[connected + 1:] if connected is not None else lines


def lldb_session(lldb_program, qemu, board, binary, names):
    """The same session in LLDB, the registers named (QEMU's own target lists
    many more), without what it printed on connecting (the reset PC)."""
    process, port = start(qemu, board, binary)
    org, pc, general = board["org"], names["pc"], names["general"]
    listed = " ".join(names["all"])
    commands = ["gdb-remote 127.0.0.1:%d" % port, "register write %s 0x%x" % (pc, org), "register read " + listed,
                "register write %s 0x1234" % general, "register read " + general,
                "breakpoint set -a 0x%x" % (org + 12), "continue", "register read " + listed, "thread step-inst",
                "register read " + pc]
    lines = run_session([lldb_program, "--batch", "--no-lldbinit"] + [part for command in commands
                                                                       for part in ("-o", command)], process)
    kept, connecting = [], False
    for line in lines:
        if line.startswith("(lldb) "):
            connecting = line.startswith("(lldb) gdb-remote")
        if not connecting:
            kept.append(line)
    return kept


def compare(label, outputs):
    """Two sessions' outputs, line by line, KNOWN's registers apart. The failures."""
    differ = [(a, b) for a, b in zip(*outputs) if a != b]
    if len(outputs[0]) != len(outputs[1]):
        differ.append(("%d lines" % len(outputs[0]), "%d lines" % len(outputs[1])))
    unknown = [(a, b) for a, b in differ
               if a.split()[:1] != b.split()[:1] or not a.split() or a.split()[0] not in KNOWN]
    for a, b in differ:
        if (a, b) not in unknown:
            print("%s: %s differs, as known (%s): %s | %s" % (label, a.split()[0], KNOWN[a.split()[0]], a, b))
    for a, b in unknown:
        print("%s: DIFFERS %s | %s" % (label, a, b))
    if not unknown:
        print("%s: the same session on both (%d lines)" % (label, len(outputs[0])))
    return len(unknown)


def main():
    arguments = sys.argv[1:]
    debuggers = {}
    while len(arguments) >= 2 and arguments[-2] in ("--gdb", "--lldb"):
        debuggers[arguments[-2]] = arguments[-1]
        arguments = arguments[:-2]
    if len(arguments) != 6:
        sys.exit(__doc__.split("\n\n")[1])
    ptasm, source, cpu, board_name, stock, generated = arguments
    machine_path = os.path.join(source, "machines", cpu + ".json")
    board_path = os.path.join(source, "machines", board_name + ".board.json")
    with open(machine_path) as handle:
        machine = json.load(handle)
    layout = machine["debug"]["gdb"]
    feature = layout["feature"]
    entries = [entry if isinstance(entry, dict) else {"name": entry, "register": entry}
               for entry in layout["registers"]]
    regcount = machine["description"]["regCount"]
    failures = 0
    stock_names = None
    for qemu, is_generated in ((stock, False), (generated, True)):
        board = qemu_check.board_of(machine_path, board_path, is_generated)
        problems, found = protocol(qemu, board, feature, regcount,
                                   [entry["name"] for entry in entries] if is_generated else stock_names)
        stock_names = found if not is_generated else stock_names
        label = os.path.basename(qemu)
        if problems:
            failures += 1
            print("%s, the remote protocol: %s" % (label, "; ".join(problems)))
        else:
            print("%s, the remote protocol: %s, %d registers, each read; a write read back" % (label, feature,
                                                                                            len(found)))
    names = {"pc": next(entry["name"] for entry in entries if entry["register"].lower() == "pc"),
             "general": entries[5]["name"], "all": [entry["name"] for entry in entries]}
    sessions = (("--gdb", "GDB", gdb_session), ("--lldb", "LLDB", lldb_session))
    with tempfile.TemporaryDirectory() as work:
        binary = os.path.join(work, "program.bin")
        program = os.path.join(source, "tests", "semantics", cpu.lower(), "alu.asm")
        org = qemu_check.board_of(machine_path, board_path)["org"]
        subprocess.run([ptasm, program, "-m", machine_path, "-f", "bin", "--org", str(org), "-o", binary], check=True)
        for option, label, session in sessions:
            if option in debuggers:
                outputs = [session(debuggers[option], qemu, qemu_check.board_of(machine_path, board_path, is_generated),
                                   binary, names) for qemu, is_generated in ((stock, False), (generated, True))]
                failures += compare(label, outputs)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()

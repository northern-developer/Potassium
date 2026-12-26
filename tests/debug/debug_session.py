#!/usr/bin/env python3
"""A ptasm program debugged under QEMU or Renode (0.2:E11.T1): assemble
it with -g, link it at the board's RAM, start the emulator's GDB server,
run an LLDB session, and check what it shows. Scenario "count"
(count.asm, session.lldb): it broke on a source line, read the
registers and stepped to the next line. Scenario "backtrace" (calls.asm,
backtrace.lldb, plan 0.2:E2.T2): stopped in inner, it backtraced
through outer to _start by ptasm's .eh_frame. With --gdb instead of
--lldb, the same session in GDB (session.gdb, backtrace.gdb; plan
0.3:E18.T62's F13).

Usage: debug_session.py --ptasm P --ld LD (--lldb LLDB | --gdb GDB) --work DIR
       (--qemu QEMU_SYSTEM_RISCV32 | --renode RENODE [--renode-cpu BUILD]) [--scenario count|backtrace]

With --renode-cpu, Renode (a portable one's launcher) runs ptsim's generated
`riscva` CPU instead of the stock board (plan 0.3:E19.T26): BUILD is what
tests/ptsim/renode_build.py left, the target's Riscva.cs and the built
library. The registers are then read by their ABI names (a0, not x10).
"""

import argparse
import os
import re
import select
import socket
import subprocess
import sys
import shutil
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
RAM = 0x80000000  # both boards' RAM: QEMU's virt, Renode's riscv_virt.repl

# What session.lldb must show, in order: the breakpoint's first and
# second hits on line 11, with r10 counting, then a step to line 12. QEMU
# names r10 a0, Renode x10.
COUNT = [
    r"Breakpoint 1: where = count\.elf`loop, address = 0x80000008",
    r"frame #0: 0x80000008 count\.elf`loop at count\.asm:11",
    r"(a0|x10) = 0x00000000",
    r"frame #0: 0x80000008 count\.elf`loop at count\.asm:11",
    r"(a0|x10) = 0x00000001",
    r"frame #0: 0x8000000c count\.elf`loop at count\.asm:12",
    r"(a0|x10) = 0x00000002",
]
# The backtrace from inner: each caller found through its .eh_frame rules.
BACKTRACE = [
    r"frame #0: 0x[0-9a-f]+ calls\.elf`inner",
    r"frame #1: 0x[0-9a-f]+ calls\.elf`outer",
    r"frame #2: 0x[0-9a-f]+ calls\.elf`_start",
]
# The same in GDB's words. QEMU names r10 a0; Renode, by its own target
# description, x10.
GDB_COUNT = [
    r"Breakpoint 1 at 0x80000008: file \S*count\.asm, line 11\.",
    r"Breakpoint 1, loop \(\) at \S*count\.asm:11",
    r"pc +0x80000008",
    r"(a0|x10) +0x0\b",
    r"Breakpoint 1, loop \(\) at \S*count\.asm:11",
    r"(a0|x10) +0x1\b",
    r"\n12\t",
    r"(a0|x10) +0x2\b",
]
GDB_BACKTRACE = [
    r"#0 +inner \(\) at \S*calls\.asm:\d+",
    r"#1 +0x[0-9a-f]+ in outer \(\) at \S*calls\.asm:\d+",
    r"#2 +0x[0-9a-f]+ in _start \(\) at \S*calls\.asm:\d+",
]
SCENARIOS = {
    "count": ("count", "session", {"lldb": COUNT, "gdb": GDB_COUNT},
              "broke on count.asm:11, stepped to :12, r10 counted 0, 1, 2"),
    "backtrace": ("calls", "backtrace", {"lldb": BACKTRACE, "gdb": GDB_BACKTRACE},
                  "backtraced from inner through outer to _start"),
}
DEBUGGER_SECONDS = 30  # the session takes about a second on either emulator, in either debugger


def run(command):
    result = subprocess.run(command, capture_output=True, text=True, check=False)
    if result.returncode != 0:
        sys.exit(f"{command[0]} failed ({result.returncode}):\n{result.stdout}{result.stderr}")


def free_port():
    with socket.socket() as probe:
        probe.bind(("127.0.0.1", 0))
        return probe.getsockname()[1]


def wait_for(ready, what, seconds=60):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if ready():
            return
        time.sleep(0.2)
    sys.exit(f"timed out waiting for {what}")


def accepts(port):
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=1):
            return True
    except OSError:
        return False


class AckProxy:
    """Between LLDB and Renode's GDB server. Renode sends stop replies no
    one asked for (on connecting, after `monitor start`, a second one
    after each stop), and has no QStartNoAckMode, so LLDB stays in ack
    mode, where a real reply always follows the server's "+" for the
    request. A packet from Renode without that "+" before it is dropped
    here, and acknowledged to Renode; everything else passes through."""

    def __init__(self, upstream_port):
        self.upstream_port = upstream_port
        self.listener = socket.create_server(("127.0.0.1", 0))
        self.port = self.listener.getsockname()[1]
        threading.Thread(target=self.serve, daemon=True).start()

    def serve(self):
        client, _ = self.listener.accept()
        server = socket.create_connection(("127.0.0.1", self.upstream_port))
        pending = acked = False  # LLDB's request: sent; and acknowledged by Renode
        from_server = b""
        while True:
            readable, _, _ = select.select([client, server], [], [])
            if client in readable:
                data = client.recv(65536)
                if not data:
                    break
                server.sendall(data)
                if b"$" in data:
                    pending, acked = True, False
                elif b"\x03" in data:  # an interrupt: its reply is a stop, with no "+"
                    pending, acked = True, True
            if server in readable:
                data = server.recv(65536)
                if not data:
                    break
                from_server += data
                from_server, pending, acked = self.relay(from_server, client, server, pending, acked)
        client.close()
        server.close()

    @staticmethod
    def relay(data, client, server, pending, acked):
        while data:
            if data[:1] in (b"+", b"-"):
                if pending and not acked:
                    acked = True
                client.sendall(data[:1])
                data = data[1:]
                continue
            start = data.find(b"$")
            if start != 0:
                client.sendall(data[: start if start > 0 else len(data)])
                data = data[start:] if start > 0 else b""
                continue
            end = data.find(b"#")
            if end < 0 or len(data) < end + 3:
                break  # the rest of the packet hasn't come yet
            packet, data = data[: end + 3], data[end + 3 :]
            if pending and acked:
                client.sendall(packet)
                body = packet[1:end]
                console = body.startswith(b"O") and body != b"OK"
                if not console:
                    pending = False
            else:
                server.sendall(b"+")
        return data, pending, acked


def start_qemu(qemu, elf, work):
    port = free_port()
    log = open(os.path.join(work, "qemu.log"), "w", encoding="utf-8")
    process = subprocess.Popen(
        [qemu, "-M", "virt", "-nographic", "-bios", "none", "-kernel", elf, "-S", "-gdb", f"tcp:127.0.0.1:{port}",
         "-monitor", "none", "-serial", "none"],
        stdout=log, stderr=subprocess.STDOUT)
    wait_for(lambda: process.poll() is not None or accepts(port), "QEMU's GDB server")
    return process, port


def start_renode(renode, elf, work, include="", platform="@platforms/cpus/riscv_virt.repl"):
    port = free_port()
    script = os.path.join(work, "board.resc")
    with open(script, "w", encoding="utf-8") as file:
        # The machine starts when the debugger connects, halted at the entry.
        file.write(include + 'mach create "ptasm"\n'
                   f"machine LoadPlatformDescription {platform}\n"
                   f"sysbus LoadELF @{elf}\n"
                   f"machine StartGdbServer {port} true\n")
    log_path = os.path.join(work, "renode.log")
    log = open(log_path, "w", encoding="utf-8")
    process = subprocess.Popen(
        [renode, "--disable-gui", "--plain", "--port", "-1", "--config", os.path.join(work, "renode.config"), script],
        stdout=log, stderr=subprocess.STDOUT)

    def started():
        with open(log_path, encoding="utf-8", errors="replace") as file:
            return process.poll() is not None or "GDB server with all CPUs started" in file.read()

    wait_for(started, "Renode's GDB server")
    return process, AckProxy(port).port


def start_generated_renode(renode, build, elf, work):
    """Renode with ptsim's generated CPU on RAM, in a copy holding its library."""
    home = os.path.join(work, "renode")
    shutil.rmtree(home, ignore_errors=True)
    shutil.copytree(os.path.dirname(os.path.realpath(renode)), home, symlinks=True)
    shutil.copytree(os.path.join(build, "renode", "platform-lib"), os.path.join(home, "platform-lib"), symlinks=True,
                    dirs_exist_ok=True)
    platform = os.path.join(work, "generated.repl")
    with open(platform, "w", encoding="utf-8") as file:
        file.write(f"mem: Memory.MappedMemory @ sysbus 0x{RAM:x}\n    size: 0x10000\n\n"
                   'cpu: CPU.Riscva @ sysbus\n    cpuType: "rv32i"\n')
    return start_renode(os.path.join(home, os.path.basename(renode)), elf, work,
                        f"include @{os.path.join(build, 'target', 'Riscva.cs')}\n", "@" + platform)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ptasm", required=True)
    parser.add_argument("--ld", required=True)
    debugger = parser.add_mutually_exclusive_group(required=True)
    debugger.add_argument("--lldb")
    debugger.add_argument("--gdb")
    parser.add_argument("--work", required=True)
    emulator = parser.add_mutually_exclusive_group(required=True)
    emulator.add_argument("--qemu")
    emulator.add_argument("--renode")
    parser.add_argument("--renode-cpu", help="the build of ptsim's generated CPU, run in --renode")
    parser.add_argument("--scenario", choices=sorted(SCENARIOS), default="count")
    args = parser.parse_args()
    stem, session_stem, patterns, summary = SCENARIOS[args.scenario]
    kind = "gdb" if args.gdb else "lldb"
    session_file, expected = f"{session_stem}.{kind}", patterns[kind]
    work = os.path.abspath(args.work)
    os.makedirs(work, exist_ok=True)

    obj, elf = os.path.join(work, stem + ".o"), os.path.join(work, stem + ".elf")
    run([args.ptasm, os.path.join(HERE, stem + ".asm"), "-m", "RV32I", "-f", "elf", "-g", "-o", obj])
    # -N: one segment, so no ELF header is loaded below RAM.
    run([args.ld, "-m", "elf32lriscv", "-N", "--no-warn-rwx-segments", f"-Ttext=0x{RAM:x}", "-e", "_start", obj,
         "-o", elf])

    if args.qemu:
        process, port = start_qemu(args.qemu, elf, work)
    elif args.renode_cpu:
        process, port = start_generated_renode(args.renode, os.path.abspath(args.renode_cpu), elf, work)
    else:
        process, port = start_renode(args.renode, elf, work)
    try:
        if process.poll() is not None:
            sys.exit(f"the emulator exited ({process.returncode}); see {work}")
        session = os.path.join(work, "session." + kind)
        with open(os.path.join(HERE, session_file), encoding="utf-8") as file, \
                open(session, "w", encoding="utf-8") as out:
            text = file.read().replace("PORT", str(port))
            out.write(text.replace("x10", "a0") if args.renode_cpu else text)
        # No debuginfod: these objects are on no server, and the lookup
        # can take longer than the whole session.
        debugger_env = {key: value for key, value in os.environ.items() if key != "DEBUGINFOD_URLS"}
        if args.gdb:
            command = [args.gdb, "-nx", "-batch", "-ex", f"file {elf}", "-x", session]
        else:
            command = [args.lldb, "--batch", "--no-lldbinit", "-o", f"target create {elf}", "-s", session]
        try:
            result = subprocess.run(command, capture_output=True, text=True, timeout=DEBUGGER_SECONDS, check=False,
                                    env=debugger_env)
            transcript = result.stdout + result.stderr
        except subprocess.TimeoutExpired as expired:
            # A continue that never stops: the breakpoint found no address.
            transcript = (expired.stdout or b"").decode(errors="replace") + \
                f"\n({kind.upper()} still running after {DEBUGGER_SECONDS} s; stopped)\n"
    finally:
        process.kill()
        process.wait()
    with open(os.path.join(work, kind + ".log"), "w", encoding="utf-8") as file:
        file.write(transcript)
    position = 0
    for pattern in expected:
        if args.renode_cpu:
            pattern = pattern.replace("(a0|x10)", "a0")
        found = re.compile(pattern).search(transcript, position)
        if not found:
            sys.exit(f"{kind.upper()}'s session lacks /{pattern}/ (after offset {position}):\n{transcript}")
        position = found.end()
    emulator = "QEMU" if args.qemu else "Renode's generated CPU" if args.renode_cpu else "Renode"
    print(f"{emulator}, {kind.upper()}: {summary}")


if __name__ == "__main__":
    main()

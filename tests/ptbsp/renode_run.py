#!/usr/bin/env python3
"""ptbsp's Renode platform runs the board programs as QEMU does (plan
0.3:E19.T86): for each RV32I program of the `ptbsp-run-*` checks, `ptbsp
--board riscv-virt` writes the start-up code, linker script and board.repl,
the program is built with ptasm and the linker, and Renode, headless, loads
the platform and the ELF and runs it. The program must end with the exit
status its QEMU check expects, which the platform's exit device logs in a
fixed line (`ptbsp exit status N`); RV32I-hello must also print its line
through the UART (the UART's file backend).

Usage: renode_run.py PTBSP PTASM LD RENODE WORK PROGRAMS [BUILD]

PROGRAMS is tests/ptbsp/programs; RENODE is a portable Renode's launcher.
With BUILD, tests/ptsim/renode_build.py's output, the CPU is ptsim's generated
`Riscva` (`ptbsp --renode-cpu Riscva`), in a copy of that Renode with its
library, and the programs are those that need no interrupts or traps.
"""

import os
import re
import shutil
import subprocess
import sys

TIMEOUT = 120

# (program, linker flags, the exit status the QEMU check expects).
PROGRAMS = [
    ("RV32I-main.asm", ["--defsym=__data_source=source"], 0),
    ("RV32I-exit3.asm", [], 3),
    ("RV32I-exit256.asm", [], 255),
    ("RV32I-exit4608.asm", [], 255),
    ("RV32I-timer.asm", [], 0),
    ("RV32I-illegal.asm", [], 130),
    ("RV32I-syscall.asm", [], 0),
    ("RV32I-uart.asm", [], 0),
    ("RV32I-software.asm", [], 0),
    ("RV32I-hello.asm", [], 0),
]

# Those that run on the generated CPU, which has no interrupts yet.
WITHOUT_INTERRUPTS = ("RV32I-exit3.asm", "RV32I-hello.asm")

SCRIPT = """mach create "run"
{include}machine LoadPlatformDescription @{platform}
sysbus LoadELF @{elf}
sysbus.uart0 CreateFileBackend @{uart} true
emulation RunFor "{seconds}"
quit
"""

EXIT_LINE = re.compile(r"ptbsp exit status (\d+)")


def run(command, **options):
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False, **options)
    if done.returncode != 0:
        sys.exit("%s: exit %d:\n%s" % (" ".join(command), done.returncode, done.stdout))
    return done.stdout


def build(ptbsp, ptasm, ld, programs, work, name, flags, cpu, model):
    out = os.path.join(work, model or "default", name)
    applied = ["--model", model] if model else []
    os.makedirs(out)
    run([ptbsp, "--board", "riscv-virt", "-o", out] + (["--renode-cpu", cpu] if cpu else []))
    run([ptasm, os.path.join(out, "start.asm"), "-m", "RV32I", *applied, "--include-dir", out, "-f", "elf", "-o", out + "/start.o"])
    run([ptasm, os.path.join(programs, name + ".asm"), "-m", "RV32I", *applied, "--include-dir", out, "-f", "elf",
         "-o", out + "/main.o"])
    elf = os.path.join(out, "program.elf")
    run([ld, "-melf32lriscv"] + flags + ["-T", out + "/link.ld", out + "/start.o", out + "/main.o", "-o", elf])
    return out, elf


def renode(launcher, out, elf, seconds, include):
    uart = os.path.join(out, "uart.txt")
    script = os.path.join(out, "run.resc")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write(SCRIPT.format(include=include, platform=os.path.join(out, "board.repl"), elf=elf, uart=uart, seconds=seconds))
    home = os.path.join(out, "home")
    os.makedirs(home)
    environment = dict(os.environ, HOME=home, TMPDIR=home)
    done = subprocess.run([launcher, "--console", "--disable-gui", "--plain", "--port", "-1", script], env=environment,
                          stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                          timeout=TIMEOUT, check=False)
    with open(os.path.join(out, "renode.log"), "w", encoding="utf-8") as handle:
        handle.write(done.stdout)
    text = ""
    if os.path.exists(uart):
        with open(uart, encoding="utf-8") as handle:
            text = handle.read()
    return done, text


def main(ptbsp, ptasm, ld, launcher, work, programs, generated=None):
    work = os.path.abspath(work)
    shutil.rmtree(work, ignore_errors=True)
    failures = []
    include, cpu = "", None
    if generated:
        home = os.path.join(work, "renode")
        shutil.copytree(os.path.dirname(os.path.realpath(launcher)), home, symlinks=True)
        shutil.copytree(os.path.join(generated, "renode"), home, dirs_exist_ok=True)
        launcher = os.path.join(home, os.path.basename(launcher))
        include, cpu = "include @%s\n" % os.path.join(generated, "target", "Riscva.cs"), "Riscva"
    # Every program as the board's own model has it, compressed; two as the
    # machine file's default. The generated CPU has the default's instructions.
    runs = [] if generated else [("virt", program) for program in PROGRAMS]
    runs += [(None, program) for program in PROGRAMS if program[0] in WITHOUT_INTERRUPTS]
    for model, (program, flags, status) in runs:
        name = program[:-4]
        out, elf = build(ptbsp, ptasm, ld, programs, work, name, flags, cpu, model)
        done, text = renode(launcher, out, elf, "0.5", include)
        found = EXIT_LINE.findall(done.stdout)
        if done.returncode != 0 or found != [str(status)]:
            failures.append("%s: exit status lines %s, expected %d (Renode exit %d); see %s/renode.log" %
                            (program, found, status, done.returncode, out))
            continue
        if name == "RV32I-hello":
            with open(os.path.join(programs, name + ".txt"), encoding="utf-8") as handle:
                expected = handle.read()
            if text != expected:
                failures.append("%s: printed %r, expected %r" % (program, text, expected))
                continue
        print("%s (%s): exit status %d" % (program, model or "the default model", status))
    if failures:
        sys.exit("\n".join(failures))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))

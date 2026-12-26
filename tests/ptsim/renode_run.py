#!/usr/bin/env python3
"""ptsim's Renode CPU runs a program as Renode's own does (plan
0.3:E19.T25): `ptsim renode` writes RV32I's target and class, the library
is built and put in a copy of Renode, and tests/debug/count.asm, assembled
and linked by this build's ptasm, runs on the generated `riscva` and on the
stock `RiscV32` (rv32i), each on the same memory. The PC and the 32
registers must be equal, and must be where the program ends: r10 counted to
5, the PC at `done`.

Usage: renode_run.py PTSIM REGISTER RENODE_SOURCE DECODETREE MACHINE RENODE PTASM LD PROGRAM WORK

RENODE is Renode's launcher; its folder is copied into WORK.
"""

import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import renode_build  # noqa: E402

RAM = 0x80000000
REGISTERS = 33  # x0 to x31, then the PC
TIMEOUT = 300

PLATFORM = """mem: Memory.MappedMemory @ sysbus 0x{ram:x}
    size: 0x10000

cpu: CPU.{cls} @ sysbus
    cpuType: "rv32i"
"""

SCRIPT = """{include}mach create "run"
machine LoadPlatformDescription @{platform}
sysbus LoadELF @{elf}
emulation RunFor "0.001"
{reads}quit
"""


def reads(count):
    return "".join('echo "REG %d"\nsysbus.cpu GetRegister %d\n' % (number, number) for number in range(count))


def run_renode(launcher, work, name, cls, include, elf):
    platform = os.path.join(work, name + ".repl")
    with open(platform, "w", encoding="utf-8") as handle:
        handle.write(PLATFORM.format(ram=RAM, cls=cls))
    script = os.path.join(work, name + ".resc")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write(SCRIPT.format(include="include @%s\n" % include if include else "", platform=platform, elf=elf,
                                   reads=reads(REGISTERS)))
    home = os.path.join(work, "home-" + name)
    os.makedirs(home)
    environment = dict(os.environ, HOME=home, TMPDIR=home)
    done = subprocess.run([launcher, "--console", "--disable-gui", "--plain", "--port", "-1", script], env=environment,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=TIMEOUT, check=False)
    with open(os.path.join(work, name + ".log"), "w", encoding="utf-8") as handle:
        handle.write(done.stdout)
    values = re.findall(r"^REG (\d+)\s+(0x[0-9A-Fa-f]+)\s*$", done.stdout, re.MULTILINE)
    if done.returncode != 0 or len(values) != REGISTERS:
        sys.exit("%s: Renode gave %d of %d registers (exit %d); see %s.log" %
                 (name, len(values), REGISTERS, done.returncode, os.path.join(work, name)))
    return [int(value, 16) for _, value in values]


def main(ptsim, register, renode_source, decodetree, machine, renode, ptasm, ld, program, work):
    work = os.path.abspath(work)
    target, _ = renode_build.build(ptsim, register, renode_source, decodetree, machine, work)
    home = os.path.join(work, "renode")
    shutil.copytree(os.path.dirname(os.path.realpath(renode)), home, symlinks=True, dirs_exist_ok=True)
    launcher = os.path.join(home, os.path.basename(renode))

    obj, elf = os.path.join(work, "count.o"), os.path.join(work, "count.elf")
    subprocess.run([ptasm, program, "-m", "RV32I", "-f", "elf", "-o", obj], check=True)
    subprocess.run([ld, "-m", "elf32lriscv", "-N", "--no-warn-rwx-segments", "-Ttext=0x%x" % RAM, "-e", "_start", obj,
                    "-o", elf], check=True)
    done = RAM + 4 * 4  # _start's two instructions, then the loop's two

    generated = run_renode(launcher, work, "generated", "Riscva", os.path.join(target, "Riscva.cs"), elf)
    stock = run_renode(launcher, work, "stock", "RiscV32", None, elf)
    print("generated: PC 0x%x, r10 %d" % (generated[32], generated[10]))
    print("stock:     PC 0x%x, r10 %d" % (stock[32], stock[10]))
    if generated != stock:
        different = ["%s: %#x, stock %#x" % ("PC" if number == 32 else "r%d" % number, generated[number], stock[number])
                     for number in range(REGISTERS) if generated[number] != stock[number]]
        sys.exit("riscva and the stock RiscV32 end differently: " + "; ".join(different))
    if generated[10] != 5 or generated[32] != done:
        sys.exit("count.asm ended with r10 %d, PC %#x; it should be 5 at %#x" % (generated[10], generated[32], done))
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))

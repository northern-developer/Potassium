#!/usr/bin/env python3
"""Registers a target ptsim wrote in a QEMU source tree (plan 0.3:E18.T60).

Usage: register_qemu.py QEMU_SOURCE PTSIM_DIR NAME BESIDE [EMULATOR [POISON]]

PTSIM_DIR is what `ptsim qemu --board ... -o PTSIM_DIR` wrote. Its files go
where QEMU keeps a target's: the target's own as target/NAME/, board/ as
hw/NAME/, configs/ as configs/targets/NAME-softmmu.mak and
configs/devices/NAME-softmmu/default.mak, and each gdb-xml/ file into
gdbstub/gdb-xml/. Then NAME is added to each of
QEMU's lists, beside the reference target's, on the line after its or in
its line: no QEMU text is copied. BESIDE is the reference's folder
(`or1k`, `riscv`); EMULATOR its system emulator's name in qapi's list
(default BESIDE; `riscv32`); POISON the TARGET_ macro poison.h holds
for it (default BESIDE in capitals), or `-` where poison.h has none, as
for RISC-V. A second run
changes nothing. A list that no longer holds BESIDE's entry as expected
stops the run, naming the file, so a QEMU that moved on is found, not
guessed at. A NAME of QEMU's own (`riscv`, `riscv64`) stops it too, before
anything is written. Standard-library Python only.
"""

import os
import re
import shutil
import sys

HEADER_BYTES = 1000  # ptsim's header is in a file's first lines


class Changed(Exception):
    """A list of QEMU's isn't as this script expects."""


def written_by_ptsim(folder):
    if not os.path.isdir(folder):
        return False
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isfile(path):
            with open(path, "rb") as handle:
                if b"written by ptsim" in handle.read(HEADER_BYTES):
                    return True
    return False


def refuse_others(folder, files=()):
    """Stops when the target's folder, or a file elsewhere that NAME gives
    its name to, is there and ptsim didn't write the folder: they are someone
    else's, and a copy would write over them. A CPU may have the files without
    a folder of its name, as riscv64's is riscv."""
    if written_by_ptsim(folder):
        return
    for path in (folder, *files):
        if os.path.isfile(path) or (os.path.isdir(path) and os.listdir(path)):
            raise Changed("%s is there already, and ptsim didn't write it: give the target another name" % path)


def refuse_listed(path, emulator, name):
    """Stops when NAME is in qapi's list of system emulators, the one that
    holds `emulator`."""
    with open(path) as handle:
        found = re.search(r"\[[^\]]*'%s'[^\]]*\]" % re.escape(emulator), handle.read())
    if found and "'%s'" % name in found.group(0):
        raise Changed("%s lists '%s' already, and ptsim didn't add it: give the target another name" % (path, name))


def copy_folder(source, destination, skip=()):
    """destination made a copy of source's files, their times kept, so a
    rebuild compiles only what changed."""
    os.makedirs(destination, exist_ok=True)
    wanted = set()
    for name in sorted(os.listdir(source)):
        path = os.path.join(source, name)
        if name in skip or not os.path.isfile(path):
            continue
        wanted.add(name)
        target = os.path.join(destination, name)
        with open(path, "rb") as handle:
            data = handle.read()
        if os.path.exists(target):
            with open(target, "rb") as handle:
                if handle.read() == data:
                    continue
        with open(target, "wb") as handle:
            handle.write(data)
    for name in os.listdir(destination):
        if name not in wanted and os.path.isfile(os.path.join(destination, name)):
            os.remove(os.path.join(destination, name))


def copy_file(source, destination):
    os.makedirs(os.path.dirname(destination), exist_ok=True)
    with open(source, "rb") as handle:
        data = handle.read()
    if os.path.exists(destination):
        with open(destination, "rb") as handle:
            if handle.read() == data:
                return
    with open(destination, "wb") as handle:
        handle.write(data)


def add_line_after(path, reference, added):
    """`added` on the line after the one line equal to `reference`."""
    with open(path) as handle:
        lines = handle.read().split("\n")
    if lines.count(reference) != 1:
        raise Changed("%s: no single line '%s' to add '%s' after" % (path, reference, added))
    if added in lines:
        return
    at = lines.index(reference)
    lines.insert(at + 1, added)
    with open(path, "w") as handle:
        handle.write("\n".join(lines))


def add_to_line(path, pattern, reference, added):
    """`added` after `reference` in the one line matching `pattern`."""
    with open(path) as handle:
        text = handle.read()
    lines = text.split("\n")
    found = [n for n, line in enumerate(lines) if re.search(pattern, line)]
    if len(found) != 1:
        raise Changed("%s: no single line matching %s to add %s to" % (path, pattern, added))
    line = lines[found[0]]
    if added in line:
        return
    lines[found[0]] = line.replace(reference, reference + " " + added, 1)
    with open(path, "w") as handle:
        handle.write("\n".join(lines))


def register(qemu, made, name, beside, emulator, poison):
    target = os.path.join(qemu, "target", name)
    configs = os.path.join(qemu, "configs")
    descriptions = os.path.join(made, "gdb-xml")
    named = [os.path.join(configs, "targets", name + kind) for kind in ("-softmmu.mak", "-linux-user.mak")]
    named.append(os.path.join(configs, "devices", name + "-softmmu"))
    if os.path.isdir(descriptions):
        named += [os.path.join(qemu, "gdbstub", "gdb-xml", file) for file in sorted(os.listdir(descriptions))]
    refuse_others(target, named)
    refuse_others(os.path.join(qemu, "hw", name))
    if not written_by_ptsim(target):
        refuse_listed(os.path.join(qemu, "qapi", "machine.json"), emulator, name)
    copy_folder(made, os.path.join(qemu, "target", name), skip=("board", "configs", "gdb-xml"))
    if os.path.isdir(os.path.join(made, "board")):
        copy_folder(os.path.join(made, "board"), os.path.join(qemu, "hw", name))
    copy_file(os.path.join(made, "configs", "target.mak"),
              os.path.join(qemu, "configs", "targets", name + "-softmmu.mak"))
    copy_file(os.path.join(made, "configs", "devices.mak"),
              os.path.join(qemu, "configs", "devices", name + "-softmmu", "default.mak"))
    xml = os.path.join(made, "gdb-xml")
    for description in sorted(os.listdir(xml)) if os.path.isdir(xml) else []:
        copy_file(os.path.join(xml, description), os.path.join(qemu, "gdbstub", "gdb-xml", description))
    add_line_after(os.path.join(qemu, "target", "meson.build"), "subdir('%s')" % beside, "subdir('%s')" % name)
    add_line_after(os.path.join(qemu, "target", "Kconfig"), "source %s/Kconfig" % beside, "source %s/Kconfig" % name)
    if os.path.isdir(os.path.join(made, "board")):
        add_line_after(os.path.join(qemu, "hw", "meson.build"), "subdir('%s')" % beside, "subdir('%s')" % name)
        add_line_after(os.path.join(qemu, "hw", "Kconfig"), "source %s/Kconfig" % beside,
                       "source %s/Kconfig" % name)
    if poison != "-":
        add_line_after(os.path.join(qemu, "include", "exec", "poison.h"), "#pragma GCC poison TARGET_%s" % poison,
                       "#pragma GCC poison TARGET_%s" % name.upper())
    # The system emulators' names, SysEmuTarget: one line of the enum holds
    # the reference's.
    add_to_line(os.path.join(qemu, "qapi", "machine.json"), r"^\s+(?:'[^']*',\s*)*'%s'," % re.escape(emulator),
                "'%s'," % emulator, "'%s'," % name)


def main():
    if len(sys.argv) not in (5, 6, 7):
        sys.exit(__doc__.split("\n\n")[1])
    qemu, made, name, beside = sys.argv[1:5]
    emulator = sys.argv[5] if len(sys.argv) > 5 else beside
    poison = sys.argv[6] if len(sys.argv) > 6 else beside.upper()
    try:
        register(qemu, made, name, beside, emulator, poison)
    except (Changed, OSError) as error:
        sys.exit("register_qemu: %s" % error)


if __name__ == "__main__":
    main()

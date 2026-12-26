#!/usr/bin/env python3
"""Registers a target ptsim wrote in a Renode source tree and builds its
translation library (plan 0.3:E19.T25).

Usage: register_renode.py [--jobs N] [--decodetree PATH] RENODE_SOURCE PTSIM_DIR NAME RENODE

PTSIM_DIR is what `ptsim renode -o PTSIM_DIR --name NAME` wrote. Its files
go where tlib (Renode's translation library) keeps a target's, as
Cores/tlib/arch/NAME/ in RENODE_SOURCE, with the decoder made from
insns.decode by QEMU's decodetree script (`--decodetree`, else the
PTASM_QEMU_SOURCE environment variable's scripts/decodetree.py). NAME is
added to tlib's list of targets. The library, translate-NAME-le.so, is
built as Renode's own build does, in RENODE_SOURCE/ptsim-build/NAME, and
copied into RENODE's platform-lib/linux-x64/, where Renode finds the
library of a CPU whose Architecture is NAME. A second run changes nothing
but the library, if its sources did. A list that is no longer as this script
expects stops the run, naming the file, and so does a NAME of Renode's own
(`riscv`, `riscv64`): an arch/NAME that ptsim didn't write, or without one, a
NAME in the list or a library of that name. Standard-library Python only.
"""

import argparse
import os
import re
import shutil
import subprocess
import sys

CORES = os.path.join("src", "Infrastructure", "src", "Emulator", "Cores")
PLATFORM_LIB = os.path.join("platform-lib", "linux-x64")
HEADER_BYTES = 1000  # ptsim's header is in a file's first lines


class Changed(Exception):
    """A file of Renode's isn't as this script expects."""


def write_if_changed(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if os.path.exists(path):
        with open(path, "rb") as handle:
            if handle.read() == data:
                return
    with open(path, "wb") as handle:
        handle.write(data)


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


def copy_folder(source, destination):
    """destination made a copy of source's files (not the C# class, which
    Renode loads at run time), their times kept when a file is the same, so
    a rebuild compiles only what changed. A folder ptsim didn't write is
    refused."""
    refuse_others(destination)
    wanted = set()
    for name in sorted(os.listdir(source)):
        path = os.path.join(source, name)
        if os.path.isfile(path) and not name.endswith(".cs"):
            wanted.add(name)
            with open(path, "rb") as handle:
                write_if_changed(os.path.join(destination, name), handle.read())
    for name in os.listdir(destination):
        if name not in wanted and not name.startswith("decode-"):
            os.remove(os.path.join(destination, name))


def target_list(cmake):
    """tlib's CMakeLists.txt, and the match of its list of targets."""
    with open(cmake) as handle:
        text = handle.read()
    found = re.search(r"(set_property \(CACHE TARGET_ARCH PROPERTY STRINGS [^)]*?)(\))", text)
    if found is None:
        raise Changed("%s: no list of targets (set_property (CACHE TARGET_ARCH PROPERTY STRINGS ...))" % cmake)
    return text, found


def add_to_target_list(cmake, name):
    """NAME in tlib's list of targets, after the last one."""
    text, found = target_list(cmake)
    if name in found.group(1).split():
        return
    write_if_changed(cmake, (text[:found.end(1)] + " " + name + text[found.end(1):]).encode())


def decode(decodetree, source, destination, *options):
    if decodetree is None:
        base = os.environ.get("PTASM_QEMU_SOURCE")
        if not base:
            raise Changed("no decodetree: give --decodetree PATH, or set PTASM_QEMU_SOURCE to a QEMU source tree")
        decodetree = os.path.join(base, "scripts", "decodetree.py")
    produced = destination + ".new"
    subprocess.run([sys.executable, decodetree, *options, "-o", produced, source], check=True)
    with open(produced, "rb") as handle:
        data = handle.read()
    os.remove(produced)
    write_if_changed(destination, data)


def build(cores, name, jobs):
    folder = os.path.join(cores, "..", "..", "..", "..", "..", "ptsim-build", name)
    folder = os.path.normpath(folder)
    os.makedirs(folder, exist_ok=True)
    subprocess.run(["cmake", "-S", cores, "-B", folder, "-DTARGET_ARCH=" + name, "-DTARGET_WORD_SIZE=32",
                    "-DCMAKE_BUILD_TYPE=Release", "-DHOST_ARCH=i386", "-DTLIB_COMMIT_SHA=ptsim"], check=True)
    subprocess.run(["cmake", "--build", folder, "-j", str(jobs)], check=True)
    library = os.path.join(folder, "tlib", "translate-%s-le.so" % name)
    if not os.path.exists(library):
        raise Changed("the build made no %s" % library)
    return library


def two_widths(folder):
    """Whether the target decodes 16-bit instructions too: its translator says
    so, as an insns16.decode may be left from an earlier run of another model."""
    with open(os.path.join(folder, "translate.c"), encoding="utf-8") as handle:
        return "decode_insn16(" in handle.read()


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--decodetree")
    parser.add_argument("source")
    parser.add_argument("ptsim")
    parser.add_argument("name")
    parser.add_argument("renode")
    args = parser.parse_args(argv)

    cores = os.path.join(args.source, CORES)
    tlib = os.path.join(cores, "tlib")
    for needed in (os.path.join(tlib, "CMakeLists.txt"), os.path.join(args.ptsim, "insns.decode")):
        if not os.path.exists(needed):
            raise Changed("no %s" % needed)
    arch = os.path.join(tlib, "arch", args.name)
    cmake = os.path.join(tlib, "CMakeLists.txt")
    destination = os.path.join(args.renode, PLATFORM_LIB)
    libraries = ["translate-%s-%s.so" % (args.name, order) for order in ("le", "be")]
    refuse_others(arch, [os.path.join(destination, library) for library in libraries])
    if not written_by_ptsim(arch) and args.name in target_list(cmake)[1].group(1).split():
        raise Changed("%s lists '%s' already, and ptsim didn't add it: give the target another name"
                      % (cmake, args.name))
    copy_folder(args.ptsim, arch)
    # A CPU with two instruction widths has a decoder for each.
    short = os.path.join(args.ptsim, "insns16.decode")
    wide = []
    if two_widths(args.ptsim):
        wide = ["--static-decode=decode_insn32"]
        decode(args.decodetree, short, os.path.join(arch, "decode-insns16.c.inc"),
               "--static-decode=decode_insn16", "--insnwidth=16")
    decode(args.decodetree, os.path.join(args.ptsim, "insns.decode"), os.path.join(arch, "decode-insns.c.inc"), *wide)
    add_to_target_list(cmake, args.name)
    library = build(cores, args.name, args.jobs)
    os.makedirs(destination, exist_ok=True)
    shutil.copyfile(library, os.path.join(destination, os.path.basename(library)))
    print("registered %s: %s" % (args.name, os.path.join(destination, os.path.basename(library))))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except (Changed, subprocess.CalledProcessError) as problem:
        print("register_renode.py: %s" % problem, file=sys.stderr)
        sys.exit(1)

#!/usr/bin/env python3
"""ptsim's Renode target builds (plan 0.3:E19.T25): `ptsim renode` writes
RV32I's tlib target, scripts/register_renode.py puts it in a copy of
Renode's source and builds the translation library, which lands in the
copy of a Renode's platform-lib/, named as Renode looks for it.

Usage: renode_build.py PTSIM REGISTER RENODE_SOURCE DECODETREE MACHINE WORK [BOARD]

With BOARD, a board file, the CPU is written with the model the board names.
"""

import json
import os
import shutil
import subprocess
import sys

CORES = os.path.join("src", "Infrastructure", "src", "Emulator", "Cores")
NAME = "riscva"


def board_model(board):
    """The machine file's model the board file names, or None."""
    with open(board, encoding="utf-8") as handle:
        return json.load(handle).get("model")


def build(ptsim, register, renode_source, decodetree, machine, work, home=None, model=None):
    """The target written and its library built in a copy of the Renode
    source: the target's folder, and the folder holding platform-lib/ (a
    new one in `work` unless `home` is given); with `model`, the machine
    file's model applied."""
    shutil.rmtree(work, ignore_errors=True)
    source = os.path.join(work, "renode-source")
    shutil.copytree(os.path.join(renode_source, CORES), os.path.join(source, CORES), symlinks=True)
    target = os.path.join(work, "target")
    subprocess.run([ptsim, "renode", "-m", machine, "--name", NAME, "-o", target]
                   + (["--model", model] if model else []), check=True)
    home = home or os.path.join(work, "renode")
    subprocess.run([sys.executable, "-I", register, "--decodetree", decodetree, source, target, NAME, home], check=True)
    return target, os.path.join(home, "platform-lib", "linux-x64", "translate-%s-le.so" % NAME)


def main(ptsim, register, renode_source, decodetree, machine, work, board=None):
    _, library = build(ptsim, register, renode_source, decodetree, machine, work,
                       model=board_model(board) if board else None)
    if not os.path.exists(library):
        print("no %s" % library, file=sys.stderr)
        return 1
    with open(library, "rb") as handle:
        data = handle.read()
    for exported in (b"tlib_set_entry_point", b"tlib_get_register_value_32", b"translate_init"):
        if exported not in data:
            print("%s doesn't hold %s" % (library, exported.decode()), file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))

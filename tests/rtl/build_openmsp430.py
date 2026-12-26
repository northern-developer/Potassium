#!/usr/bin/env python3
"""Builds tests/rtl/msp430_tb.v with openMSP430 under Verilator 5 (0.3:E20.T103).

Usage: build_openmsp430.py VERILATOR SOURCE FOLDER

SOURCE is a clone of https://github.com/olgirard/openmsp430 at COMMIT.
Writes FOLDER/msp430_tb. Standard-library Python only.
"""
import glob
import os
import subprocess
import sys

COMMIT = "92c883a"


def build(verilator, source, folder):
    head = subprocess.run(["git", "-C", source, "rev-parse", "HEAD"], capture_output=True, text=True)
    if head.returncode != 0 or not head.stdout.startswith(COMMIT):
        sys.exit("%s: not openMSP430 at %s" % (source, COMMIT))
    rtl = os.path.join(os.path.abspath(source), "core", "rtl", "verilog")
    defines = os.path.join(rtl, "openMSP430_defines.v")
    files = [defines] + sorted(f for f in glob.glob(os.path.join(rtl, "*.v")) if f != defines)
    bench = os.path.join(os.path.dirname(os.path.abspath(__file__)), "msp430_tb.v")
    environment = dict(os.environ)
    # A Verilator unpacked outside /usr finds its files beside itself.
    share = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(verilator))), "share", "verilator")
    if os.path.isdir(share):
        environment.setdefault("VERILATOR_ROOT", share)
    command = [verilator, "--binary", "--timing", "-Wno-fatal", "-j", "2", "--top-module", "tb",
               "-I" + rtl, *files, bench, "--Mdir", os.path.abspath(folder), "-o", "msp430_tb"]
    result = subprocess.run(command, capture_output=True, text=True, env=environment)
    if result.returncode != 0:
        sys.exit("verilator failed:\n" + result.stdout[-2000:] + result.stderr[-4000:])
    return os.path.join(os.path.abspath(folder), "msp430_tb")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    build(*sys.argv[1:])

#!/usr/bin/env python3
"""Build the two models of rtl-i386 (plan 0.3:E20.T104) into a work folder:
ao486's core under Verilator and Bochs's bochs486. Both sources' commits are
checked; neither is copied into ptasm.

    build.py VERILATOR AO486_SOURCE BOCHS486_SOURCE WORK
"""
import pathlib
import shutil
import subprocess
import sys

AO486_COMMIT = "7619c26e306fc575dddeaf9fa69ffb8fe151f230"  # MiSTer-devel/ao486_MiSTer
BOCHS_COMMIT = "df6eba123654fdf3e3058c6129d605ce1393e0db"  # alfikpl/ao486
HERE = pathlib.Path(__file__).resolve().parent


def check_commit(source, commit):
    head = subprocess.run(["git", "-C", str(source), "rev-parse", "HEAD"],
                          capture_output=True, text=True, check=True).stdout.strip()
    changed = subprocess.run(["git", "-C", str(source), "status", "--porcelain", "-uno"],
                             capture_output=True, text=True, check=True).stdout
    if head != commit or changed:
        sys.exit(f"{source}: wants an unchanged clone at {commit}, found {head}"
                 + (" with changes" if changed else ""))


def build(verilator, ao486, bochs, work):
    ao486, bochs, work = (pathlib.Path(p).resolve() for p in (ao486, bochs, work))
    check_commit(ao486, AO486_COMMIT)
    check_commit(bochs, BOCHS_COMMIT)
    work.mkdir(parents=True, exist_ok=True)
    rtl = ao486 / "rtl"
    # autogen/ holds include fragments, some named as a module is: searched last.
    folders = [rtl / name for name in ("ao486", "ao486/memory", "ao486/pipeline", "cache",
                                       "common", "ao486/autogen")]
    model = work / "verilated"
    subprocess.run([verilator, "--cc", "--exe", "--build", "-j", "2", "-O3", "-Wno-fatal",
                    "--top-module", "ao486", "--Mdir", str(model)]
                   + [f"-I{f}" for f in folders]
                   + [str(rtl / "ao486/ao486.v"), str(HERE / "stubs.v"), str(HERE / "tb.cpp")],
                   check=True, stdout=subprocess.DEVNULL)
    copy = work / "bochs486"
    shutil.rmtree(copy, ignore_errors=True)
    shutil.copytree(bochs / "bochs486", copy)
    subprocess.run(["make", "-C", str(copy), "bochs486"], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return model / "Vao486", copy / "bochs486"


if __name__ == "__main__":
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    print(*build(*sys.argv[1:]))

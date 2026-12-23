#!/usr/bin/env python3
"""scripts/validate.py's own tests (plan 0.2:E13.T3): the requirements
from a made-up ctest result, and the checks of a program. The IDs here
are built from parts, so this file cites none itself.

Usage: test_validate.py PTASM [LLVM_MC [BUILD PTBSP]]"""

import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "scripts" / "validate.py"
JUNIT = """<?xml version="1.0" encoding="UTF-8"?>
<testsuite name="made-up" tests="2">
  <testcase name="test_cli" classname="test_cli" status="run"/>
  <testcase name="cli-options" classname="cli-options" status="fail"><failure message="Failed"/></testcase>
</testsuite>
"""
failures = []


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


def validate(folder, *args):
    out = pathlib.Path(folder) / "report.md"
    result = subprocess.run([sys.executable, "-I", str(SCRIPT), "--ptasm", sys.argv[1], "--out", str(out),
                             "--work", str(pathlib.Path(folder) / "work"), *args],
                            capture_output=True, text=True, check=False)
    return result.returncode, out.read_text(encoding="utf-8") if out.exists() else result.stderr


def ident(area, number):
    return "SPEC" + f"-{area}-{number}"


def row(report, wanted):
    return next((line for line in report.splitlines() if line.startswith(f"| {wanted} |")), "")


with tempfile.TemporaryDirectory() as folder:
    results = pathlib.Path(folder) / "ctest.xml"
    results.write_text(JUNIT, encoding="utf-8")
    code, report = validate(folder, "--results", str(results))
    expect("a failing test fails the run", code == 1, report)
    expect("a passing test's requirement passes", "| pass | test_cli |" in row(report, ident("CLI", 1)), row(report, ident("CLI", 1)))
    expect("a failing test's requirement fails", "| FAIL | cli-options |" in row(report, ident("CLI", 29)),
           row(report, ident("CLI", 29)))
    expect("a requirement whose tests didn't run", "| not run |" in row(report, ident("ELF", 2)), row(report, ident("ELF", 2)))
    expect("inspection stays inspection", "| inspection |" in row(report, ident("MF", 17)), row(report, ident("MF", 17)))
    expect("the versions", "| ptasm | ptasm " in report, report[:400])
    # S-CORE's Tool Verification Report shape (plan 0.2:E14.A8).
    for section in ("# Tool Verification Report: ptasm", "## Introduction", "## Installation and integration",
                    "## Safety evaluation", "## Security evaluation", "## Result",
                    "## Tool qualification: validation of the software tool", "### Requirements and tests",
                    "### Unresolved tool bugs"):
        expect(f"the section {section!r}", f"\n{section}\n" in f"\n{report}", section)
    expect("the integrator's fields", "| Tool confidence level | `[integrator]`" in report, report[:1500])
    expect("this version's defects", "None known for this version" in report, report[-600:])

with tempfile.TemporaryDirectory() as folder:
    code, report = validate(folder, "--program", f"{ROOT}/examples/SAP-1.asm,SAP-1")
    expect("a program with nothing failed", code == 0, report)
    expect("determinism", "| determinism | pass |" in report, report)
    expect("no disassembler for SAP-1", "| round trip | not available |" in report, report)
    expect("no reference for SAP-1", "| reference | not available |" in report, report)

llvm_mc = sys.argv[2] if len(sys.argv) > 2 and sys.argv[2] and not sys.argv[2].endswith("NOTFOUND") else shutil.which("llvm-mc")
if llvm_mc:
    with tempfile.TemporaryDirectory() as folder:
        code, report = validate(folder, "--program", f"{ROOT}/tests/compiler/directives.s,AMD64")
        expect("AMD64 against llvm-mc", code == 0 and "| reference | pass | llvm-mc: match" in report, report)

# A board (plan 0.3:E6.T4): ptbsp's files written twice and compared, linked
# with the kit's own program and laid out as the board says, and run on
# QEMU's model of the board, with tools from the build's cache.
build = sys.argv[3] if len(sys.argv) > 4 else None
ptbsp = sys.argv[4] if len(sys.argv) > 4 else None
if build and ptbsp:
    with tempfile.TemporaryDirectory() as folder:
        results = pathlib.Path(folder) / "ctest.xml"
        results.write_text(JUNIT, encoding="utf-8")
        code, report = validate(folder, "--build", build, "--results", str(results), "--ptbsp", ptbsp,
                                "--board", "riscv-virt", "--board", "or1k-virt")
        for board in ("riscv-virt", "or1k-virt"):
            expect(f"{board}: determinism", f"| `{board}` | determinism | pass |" in report, report[-3000:])
            expect(f"{board}: layout", f"| `{board}` | layout | pass |" in report
                   or f"| `{board}` | layout | not available |" in report, report[-3000:])
            expect(f"{board}: UC5 pre-filled", "| UC5: ptbsp's files in the item |" in report, "")
            expect(f"{board}: run", f"| `{board}` | run | pass |" in report
                   or f"| `{board}` | run | not available |" in report, report[-3000:])
    with tempfile.TemporaryDirectory() as folder:
        # A board QEMU doesn't model: its own name, so no run, but determinism still.
        board = pathlib.Path(folder) / "board"
        board.mkdir()
        for name in ("RV32I.json", "RV32I.system.json", "RV32I.start.asm", "RV32I.trap.asm", "devices.json"):
            shutil.copy(ROOT / "machines" / name, board / name)
        shutil.copy(ROOT / "machines" / "riscv-virt.board.json", board / "mine.board.json")
        code, report = validate(folder, "--ptbsp", ptbsp, "--board", str(board / "mine.board.json"))
        expect("a user's board: determinism", "| `mine` | determinism | pass |" in report, report[-2000:])
        expect("a user's board: no run", "| `mine` | run | not available |" in report, report[-2000:])
    with tempfile.TemporaryDirectory() as folder:
        code, report = validate(folder, "--ptbsp", ptbsp, "--board", "no-such-board")
        expect("a missing board fails", code == 1 and "| `no-such-board` | ptbsp | FAIL |" in report, report[-2000:])

# Which known defects a version still has: KD-12 (0.2.3 - 0.2.4, fixed in 0.2.5).
spec = __import__("importlib.util").util.spec_from_file_location("validate", ROOT / "scripts" / "validate.py")
validate_module = __import__("importlib.util").util.module_from_spec(spec)
spec.loader.exec_module(validate_module)
older = [row[0] for row in validate_module.unresolved_defects((0, 2, 4))]
expect("0.2.4 still has KD-12", "KD-" + "12" in older, older)
newest = [row[0] for row in validate_module.unresolved_defects((0, 2, 5))]
expect("0.2.5 has only KD-13", newest == ["KD-" + "13"], newest)
expect("0.3.1 has none of them", validate_module.unresolved_defects((0, 3, 1)) == [],
       validate_module.unresolved_defects((0, 3, 1)))

# A cached tool that is a file, not a program (QEMU's decodetree.py and an
# insns.decode, which the tests read), is named, not run: its path, and an
# error naming it, would otherwise reach the published report.
with tempfile.TemporaryDirectory() as folder:
    data = pathlib.Path(folder) / "insns.decode"
    data.write_text("# a decode file\n", encoding="utf-8")
    found = validate_module.versions(sys.argv[1], {"PTASM_QEMU_OR1K_DECODE": str(data)})
    entry = found.get("PTASM_QEMU_OR1K_DECODE", "")
    expect("a file that isn't a program is named, not run",
           entry.startswith("insns.decode: ") and folder not in entry and "Errno" not in entry, entry)

# The layout check finds _start at the board's reset address, where the board
# gives one (plan 0.3:E18.T64), else at the load region's base.
validate_module.read_elf = lambda elf: ([], {"_start": 0x80000000}, b"")
register_vectors = {"exceptions": {"ecall": {"vector": "mtvec.BASE"}}}
memory = {"ram": {"base": "0x80000000", "size": "128M", "kind": "ram"}}
for reset, verdict in ((None, "pass"), ("ram", "pass"), ("0x80000000", "pass"), ("0x80001000", "FAIL")):
    board_json = {"memory": memory, "load": "ram", **({"reset": reset} if reset else {})}
    found = validate_module.check_layout("program.elf", board_json, register_vectors)
    expect(f"layout with reset {reset}: {verdict}", found[0] == verdict, found)

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)

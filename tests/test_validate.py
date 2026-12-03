#!/usr/bin/env python3
"""scripts/validate.py's own tests (plan 0.2:E13.T3): the requirements
from a made-up ctest result, and the checks of a program. The IDs here
are built from parts, so this file cites none itself.

Usage: test_validate.py PTASM [LLVM_MC]"""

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

llvm_mc = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].endswith("NOTFOUND") else shutil.which("llvm-mc")
if llvm_mc:
    with tempfile.TemporaryDirectory() as folder:
        code, report = validate(folder, "--program", f"{ROOT}/tests/compiler/directives.s,AMD64")
        expect("AMD64 against llvm-mc", code == 0 and "| reference | pass | llvm-mc: match" in report, report)

# Which known defects a version still has: KD-12 (0.2.3 - 0.2.4, fixed in 0.2.5).
spec = __import__("importlib.util").util.spec_from_file_location("validate", ROOT / "scripts" / "validate.py")
validate_module = __import__("importlib.util").util.module_from_spec(spec)
spec.loader.exec_module(validate_module)
older = [row[0] for row in validate_module.unresolved_defects((0, 2, 4))]
expect("0.2.4 still has KD-12", "KD-" + "12" in older, older)
expect("0.2.5 has none of them", validate_module.unresolved_defects((0, 2, 5)) == [],
       validate_module.unresolved_defects((0, 2, 5)))

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)

#!/usr/bin/env python3
"""scripts/verification-report.py's own tests (plan 0.2:E14.T3), on a
made-up build folder: each preset's ctest results, a coverage report and a
release build's cache, with the real ptasm.

Usage: test_verification_report.py PTASM"""

import pathlib
import subprocess
import sys
import tempfile

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "scripts" / "verification-report.py"
failures = []


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


def junit(cases):
    rows = []
    for name, status in cases.items():
        inner = {"pass": "", "fail": "<failure message=\"x\"/>", "skip": "<skipped/>"}[status]
        rows.append(f'<testcase name="{name}" status="{"run" if status != "skip" else "notrun"}">{inner}</testcase>')
    return f'<?xml version="1.0"?><testsuite>{"".join(rows)}</testsuite>'


def main():
    ptasm = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as folder:
        build = pathlib.Path(folder) / "build"
        for preset, cases in {"test": {"test_cli": "pass", "spec-trace": "pass", "link-rv32i": "skip"},
                              "asan": {"test_cli": "pass", "spec-trace": "pass"},
                              "release": {"test_cli": "pass", "example-checks-all": "pass"}}.items():
            (build / preset).mkdir(parents=True)
            (build / preset / "verify-junit.xml").write_text(junit(cases), encoding="utf-8")
        (build / "release" / "ptasm").symlink_to(ptasm)
        (build / "release" / "CMakeCache.txt").write_text(f"CMAKE_COMMAND:INTERNAL={sys.executable}\n",
                                                          encoding="utf-8")
        (build / "coverage").mkdir()
        (build / "coverage" / "report.txt").write_text(
            "Filename Regions Missed Cover Functions Missed Executed Lines Missed Cover Branches Missed Cover\n"
            "TOTAL 100 10 90.00% 50 5 90.00% 1000 50 95.00% 400 80 80.00%\n", encoding="utf-8")
        out = pathlib.Path(folder) / "REPORT.md"
        result = subprocess.run([sys.executable, "-I", str(SCRIPT), "--out", str(out), "--build", str(build),
                                 "--fuzz-seconds", "7", "--commit", "abc123", "--date", "2026-12-02"],
                                capture_output=True, text=True, check=False)
        expect("it runs", result.returncode == 0, result.stderr)
        text = out.read_text(encoding="utf-8") if out.exists() else ""
        version = subprocess.run([str(ptasm), "--version"], capture_output=True, text=True, check=False).stdout
        expect("the version and commit", f"{version.strip()}, from source commit `abc123`, verified 2026-12-02."
               in text, text)
        expect("a build's counts, a skipped test not counted", "| `test` | 2 | 2 | 0 |" in text, text)
        expect("each build", "| `asan` | 2 | 2 | 0 |" in text and "| `release` | 2 | 2 | 0 |" in text, text)
        expect("coverage", "| 90.00% | 90.00% | 95.00% | 80.00% |" in text, text)
        expect("fuzzing's time", "7 s each" in text, text)
        expect("the requirements", "- **SPEC's requirements:**" in text and "not run" in text, text)
        expect("the tools", "| ptasm |" in text and "| CMAKE_COMMAND |" in text, text)
    for failure in failures:
        print(failure)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())

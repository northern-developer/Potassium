#!/usr/bin/env python3
"""The verification report of a release (plan 0.2:E14.T3).

`scripts/verify.sh --release` runs this last, once every check has passed,
and the report goes into the release's commit: docs/qualification/
VERIFICATION-REPORT.md. It reads what the run left in build/: each
preset's ctest results (verify-junit.xml), the coverage report, the
release build's CMake cache and ptasm; and the requirements' trace.

Usage: verification-report.py --out FILE [--build DIR] [--fuzz-seconds N]
                              [--commit ID] [--date YYYY-MM-DD]
"""

import argparse
import datetime
import importlib.util
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PRESETS = ["test", "asan", "release"]
COVERAGE_COLUMNS = ["regions", "functions", "lines", "branches"]


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / "scripts" / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def results_by_preset(validate, build):
    """Each preset's ctest results, by test name: True passed, False failed."""
    found = {}
    for preset in PRESETS:
        junit = build / preset / "verify-junit.xml"
        if junit.is_file():
            found[preset] = validate.ctest_results(build / preset, junit, build)
    return found


def combined(results):
    """A test passed if it passed in some preset and failed in none."""
    outcome = {}
    for by_name in results.values():
        for name, passed in by_name.items():
            outcome[name] = outcome.get(name, True) and passed
    return outcome


def coverage(report):
    """The TOTAL row of llvm-cov's report: each kind's percentage covered."""
    if not report.is_file():
        return None
    for line in report.read_text(encoding="utf-8").splitlines():
        if line.startswith("TOTAL"):
            percents = re.findall(r"([0-9.]+)%", line)
            if len(percents) == len(COVERAGE_COLUMNS):
                return dict(zip(COVERAGE_COLUMNS, percents))
    return None


def tidy_warnings(baseline):
    if not baseline.is_file():
        return None
    return sum(int(line.split()[1]) for line in baseline.read_text(encoding="utf-8").splitlines() if line.strip())


def source_commit(root):
    result = subprocess.run(["git", "-C", str(root), "rev-parse", "--short=12", "HEAD"], capture_output=True,
                            text=True, check=False)
    return result.stdout.strip() or "unknown"


def report(args, validate, trace):
    build = pathlib.Path(args.build)
    results = results_by_preset(validate, build)
    outcome = combined(results)
    requirements, tools, architecture, _ = trace.trace(ROOT)
    rows = validate.requirement_results(trace, outcome)
    verdicts = {}
    for _, verdict, _, _ in rows:
        verdicts[verdict] = verdicts.get(verdict, 0) + 1
    ptasm = build / "release" / "ptasm"
    cache = validate.read_cache(build / "release")
    version = validate.version_of(str(ptasm)) if ptasm.is_file() else "(no release build)"

    out = [
        "# Verification report",
        "",
        f"{version}, from source commit `{args.commit or source_commit(ROOT)}`, verified {args.date}.",
        "",
        "Written by `scripts/verify.sh --release` (`scripts/verification-report.py`)",
        "only once every check below has passed; `docs/VERIFICATION.md` says what",
        "each one is. Don't edit it by hand.",
        "",
        "## Tests, by build",
        "",
        "| Build | Tests run | Passed | Failed |",
        "|---|---|---|---|",
    ]
    for preset, by_name in results.items():
        passed = sum(1 for ok in by_name.values() if ok)
        out.append(f"| `{preset}` | {len(by_name)} | {passed} | {len(by_name) - passed} |")
    out += ["", "## Requirements", ""]
    if tools:
        out.append(f"- **Tool requirements:** {len(tools)} (`docs/REQUIREMENTS.md`), each refined by SPEC's areas.")
    if architecture:
        elements = sum(1 for part in architecture.values() if not part.interface)
        out.append(f"- **Architecture:** {elements} elements, {len(architecture) - elements} interfaces "
                   "(`docs/ARCHITECTURE.md` §10), every source file one element's.")
    order = ["pass", "FAIL", "inspection", "not run"]
    counted = ", ".join(f"{verdicts[verdict]} {verdict}" for verdict in order if verdict in verdicts)
    out.append(f"- **SPEC's requirements:** {len(requirements)}: {counted}.")
    not_run = [ident for ident, verdict, _, _ in rows if verdict == "not run"]
    if not_run:
        out.append(f"  Not run here (their tests need a tool this machine lacks): {', '.join(not_run)}.")
    out += ["", "## Coverage", ""]
    found = coverage(build / "coverage" / "report.txt")
    if found:
        out.append("The test suite's coverage of `src/` (clang's source-based coverage; no gate):")
        out.append("")
        out.append("| " + " | ".join(COVERAGE_COLUMNS) + " |")
        out.append("|" + "---|" * len(COVERAGE_COLUMNS))
        out.append("| " + " | ".join(found[column] + "%" for column in COVERAGE_COLUMNS) + " |")
    else:
        out.append("No coverage report found.")
    warnings = tidy_warnings(ROOT / "scripts" / "clang-tidy-baseline.txt")
    out += [
        "",
        "## Analysis",
        "",
        f"- **clang-tidy:** {'no' if not warnings else warnings} warnings, the baseline's "
        "(`scripts/clang-tidy-baseline.txt`), which may only go down.",
        "- **Static analysis** (clang's analyzer on `src/`): no findings.",
        f"- **Fuzzing:** both harnesses (`tests/fuzz/`), {args.fuzz_seconds} s each, after replaying every "
        "kept input: no findings.",
        "- **Golden files:** unchanged.",
        "",
        "## Tools",
        "",
        "| Tool | Version |",
        "|---|---|",
    ]
    for name, value in validate.versions(str(ptasm), cache).items():
        if name == "ptasm" and not ptasm.is_file():
            continue
        out.append(f"| {name} | {validate.cell(value)} |")
    return "\n".join(out) + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", required=True)
    parser.add_argument("--build", default=str(ROOT / "build"))
    parser.add_argument("--fuzz-seconds", default="60")
    parser.add_argument("--commit")
    parser.add_argument("--date", default=datetime.date.today().isoformat())
    args = parser.parse_args()
    text = report(args, load("validate"), load("trace"))
    pathlib.Path(args.out).write_text(text, encoding="utf-8")
    print(f"wrote {args.out}")


if __name__ == "__main__":
    sys.exit(main())

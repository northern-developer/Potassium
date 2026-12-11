#!/usr/bin/env python3
"""scripts/records.py's own tests (plan 0.2:E14.T5), on small made-up
projects in a temporary folder. The requirement IDs here are built from
parts, so this file cites none itself (scripts/trace.py reads tests'
citations)."""

import pathlib
import subprocess
import sys
import tempfile

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "scripts" / "records.py"
failures = []
DIR1, DIR9 = "SPEC" + "-DIR-1", "SPEC" + "-DIR-9"
# A Ticket's file and an issue log, as the plan names them; built from parts,
# since the release's export keeps such paths out of the published files.
TICKET_FILE = "plan/0.2/E01" + "/T01-directives.md"
ISSUE_LOG = "plan/0.2/ISSUES" + ".md"


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


def fields(kind, requirements, tests, released):
    return (f"- **Type:** {kind}\n- **Requirements:** {requirements}\n- **Verified by:** {tests}\n"
            f"- **Released in:** {released}\n")


TICKET = ("# 0.2:E1.T1: Directives\n\n**Status:** Completed (0.2.5), 2026-12-02\n\n"
          + fields("change", f"{DIR1} (added)", "test_x; dir-check", "0.2.5") + "\nThe write-up.\n")
EPIC = ("# 0.2:E1: Source\n\n**Status:** Assigned\n\n## Addenda\n\n### A1: An old fix\n\n"
        "**Status:** Completed (0.2.3), 2026-11-20\n\n"
        + fields("problem", "not recorded (closed before requirement IDs, 0.2.5)", "not recorded", "0.2.3")
        + "\n### A2: Open work\n\n**Status:** Assigned\n")
OLD_EPIC = "# 0.1:E1: Old\n\n**Status:** Completed (0.1.1)\n\n## Addenda\n\n### A1: Old\n\n**Status:** Completed (0.1.1)\n"
ISSUES = "# issues\n\n## 7. A crash -- RESOLVED\n\n- **Fix**: checked.\n- **Released in**: 0.2.5\n"
CHANGELOG = ("# Changelog\n\n## [0.2.5] -- unreleased\n\n### Output changes\n- `.x` writes y. (0.2:E1.T1)\n\n"
             "### Added\n- z\n\n## [0.2.3] -- 2026-11-24\n\n### Output changes\n- None.\n")
SPEC = f"# SPEC\n\n- [{DIR1}] `.x` writes y.\n"
CMAKE = "add_test(NAME dir-check COMMAND x)\n"


def project(folder, files):
    root = pathlib.Path(folder)
    base = {TICKET_FILE: TICKET, "plan/0.2/E01-source.md": EPIC,
            ISSUE_LOG: ISSUES, "plan/0.1/E01-old.md": OLD_EPIC, "CHANGELOG.md": CHANGELOG,
            "docs/SPEC.md": SPEC, "CMakeLists.txt": CMAKE, "tests/test_x.cpp": "", "docs/qualification/.keep": ""}
    base.update(files)
    for name, text in base.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text, encoding="utf-8")
    return root


def run(root, *flags):
    result = subprocess.run([sys.executable, "-I", str(SCRIPT), "--root", str(root), *flags],
                            capture_output=True, text=True, check=False)
    return result.returncode, result.stderr


with tempfile.TemporaryDirectory() as folder:
    root = project(folder, {})
    code, errors = run(root)
    expect("a good project writes its record", code == 0, errors)
    record = (root / "docs" / "qualification" / "CHANGES.md").read_text(encoding="utf-8")
    expect("a row, marked as an output change",
           f"| 0.2:E1.T1 | Directives | change | {DIR1} (added) | test_x; dir-check | yes |" in record, record)
    expect("an Addendum's row, by its release", "## 0.2.3" in record and "| 0.2:E1.A1 | An old fix | problem |" in record,
           record)
    expect("an issue's row", "| issue 7 | A crash | problem |" in record, record)
    expect("open work and 0.1 left out", "Open work" not in record and "0.1:" not in record, record)
    code, errors = run(root, "--check")
    expect("--check passes when current", code == 0, errors)
    (root / TICKET_FILE).write_text(TICKET.replace("Directives", "Renamed"), encoding="utf-8")
    code, errors = run(root, "--check")
    expect("--check finds a stale record", code == 1 and "out of date" in errors, errors)

with tempfile.TemporaryDirectory() as folder:
    # A renumbered Ticket keeps its old ID in a Was line, which the changelog may still cite.
    moved = TICKET.replace("# 0.2:E1.T1:", "# 0.2:E5.T9:").replace(
        "\n\n- **Type:**", "\n\n**Was:** 0.2:E1.T1\n\n- **Type:**", 1)
    root = project(folder, {TICKET_FILE: moved})
    code, errors = run(root)
    expect("an old ID in the changelog resolves through Was", code == 0, errors)
    record = (root / "docs" / "qualification" / "CHANGES.md").read_text(encoding="utf-8")
    expect("the row names the new ID, as an output change",
           f"| 0.2:E5.T9 | Directives | change | {DIR1} (added) | test_x; dir-check | yes |" in record, record)

cases = {
    "a completed item without fields": ({"plan/0.2/E01-source.md": EPIC.replace(
        fields("problem", "not recorded (closed before requirement IDs, 0.2.5)", "not recorded", "0.2.3"), "")},
        "0.2:E1.A1 is completed but has no Type"),
    "an unknown requirement": ({TICKET_FILE: TICKET.replace(f"{DIR1} (added)",
                                                                                 f"{DIR9} (added)")},
                               f"names {DIR9}, which no document defines"),
    "requirements neither named nor none": ({TICKET_FILE: TICKET.replace(
        f"{DIR1} (added)", "some")}, "Requirements must name IDs"),
    "an unknown test": ({TICKET_FILE: TICKET.replace("dir-check", "no-such-test")},
                        "names the test 'no-such-test'"),
    "a bad type": ({TICKET_FILE: TICKET.replace("**Type:** change", "**Type:** feature")},
                   "Type must be change or problem"),
    "an issue without its release": ({ISSUE_LOG: ISSUES.replace("- **Released in**: 0.2.5\n", "")},
                                     "issue 7 has no Released in"),
    "an output change naming an item of another release": (
        {"CHANGELOG.md": CHANGELOG.replace("- None.", "- `.y`. (0.2:E1.T1)")},
        "0.2.3's output changes name 0.2:E1.T1, which isn't released in 0.2.3"),
}
for name, (files, message) in cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, files))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)

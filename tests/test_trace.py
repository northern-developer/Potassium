#!/usr/bin/env python3
"""scripts/trace.py's own tests (plan 0.2:E13.T2), on small made-up
projects in a temporary folder. The IDs here are built from parts, so this
file cites none itself."""

import pathlib
import subprocess
import sys
import tempfile

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "scripts" / "trace.py"


def ident(area, number):
    return "SPEC" + f"-{area}-{number}"


def project(folder, spec, files, tools=None, architecture=None, sources=(), extra=None):
    root = pathlib.Path(folder)
    (root / "docs").mkdir()
    for name, text in (extra or {}).items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text, encoding="utf-8")
    if tools is not None:
        (root / "docs" / "REQUIREMENTS.md").write_text(tools, encoding="utf-8")
    if architecture is not None:
        (root / "docs" / "ARCHITECTURE.md").write_text(architecture, encoding="utf-8")
    for source in sources:
        (root / source).parent.mkdir(parents=True, exist_ok=True)
        (root / source).write_text("", encoding="utf-8")
    (root / "tests").mkdir()
    (root / "docs" / "SPEC.md").write_text(spec, encoding="utf-8")
    (root / "CMakeLists.txt").write_text(files.pop("CMakeLists.txt", ""), encoding="utf-8")
    for name, text in files.items():
        (root / "tests" / name).write_text(text, encoding="utf-8")
    return root


def run(root, *flags):
    result = subprocess.run([sys.executable, "-I", str(SCRIPT), "--root", str(root), *flags],
                            capture_output=True, text=True, check=False)
    return result.returncode, result.stderr


failures = []


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


A, B, C = ident("DIR", 1), ident("DIR", 2), ident("CLI", 1)
GOOD_SPEC = (f"# SPEC\n\n- [{A}] `.ALIGN n` pads.\n- [{B}; inspection] The man page is generated.\n"
             f"| [{C}] `-o` | the output |\n\n## 13. Retired requirement IDs\n\n- {ident('DIR', 3)}: merged into {A}.\n")
GOOD_FILES = {
    "test_x.cpp": f'// {A}\nTEST_CASE("align pads") {{\n}}\n',
    "CMakeLists.txt": f"# {C}\nadd_test(NAME cli-output COMMAND x)\n",
    "old.py": f"# {ident('DIR', 3)} (retired: still found)\n",
}

with tempfile.TemporaryDirectory() as folder:
    root = project(folder, GOOD_SPEC, dict(GOOD_FILES))
    code, errors = run(root)
    expect("a good project writes its table", code == 0, errors)
    table = (root / "docs" / "qualification" / "TRACE.md").read_text(encoding="utf-8")
    expect("the table names the test", "`tests/test_x.cpp`: align pads" in table, table)
    expect("the table names the add_test", "`CMakeLists.txt`: cli-output" in table, table)
    expect("inspection is shown", f"| {B} | The man page is generated. | inspection |" in table, table)
    expect("counts", "3 requirements: 2 tested, 1 by inspection." in table, table)
    code, errors = run(root, "--check")
    expect("--check passes when current", code == 0, errors)
    (root / "tests" / "test_x.cpp").write_text(f'// {A}\nTEST_CASE("renamed") {{\n}}\n', encoding="utf-8")
    code, errors = run(root, "--check")
    expect("--check finds a stale table", code == 1 and "out of date" in errors, errors)

cases = {
    "a duplicate ID": (GOOD_SPEC.replace("\n## 13.", f"- [{A}] again\n\n## 13."), GOOD_FILES,
                       f"{A} is also at SPEC.md line"),
    "an untested ID": (GOOD_SPEC.replace(f"- [{A}]", f"- [{ident('DIR', 9)}] x\n- [{A}]"), GOOD_FILES,
                       f"{ident('DIR', 9)} has no test"),
    "an unknown citation": (GOOD_SPEC, {**GOOD_FILES, "y.py": f"# {ident('DIR', 7)}\n"},
                            f"cites {ident('DIR', 7)}, which SPEC doesn't have"),
    "an unknown area": (GOOD_SPEC.replace("\n## 13.", f"- [{ident('FOO', 1)}; inspection] x\n\n## 13."), GOOD_FILES,
                        "area isn't one of"),
    "an ID both live and retired": (GOOD_SPEC.replace(f"- {ident('DIR', 3)}:", f"- {A}:"), GOOD_FILES,
                                    f"{A} is both a requirement and retired"),
}
# Another tool's specification, docs/SPEC-<tool>.md, shares SPEC's ID space
# (plan 0.3:E6.T1).
BSP = ident("BSP", 1)
with tempfile.TemporaryDirectory() as folder:
    root = project(folder, GOOD_SPEC, {**GOOD_FILES, "test_b.py": f"# {BSP}\n"},
                   extra={"docs/SPEC-ptbsp.md": f"# ptbsp\n\n- [{BSP}] It writes a linker script.\n"})
    code, errors = run(root)
    table = (root / "docs" / "qualification" / "TRACE.md").read_text(encoding="utf-8")
    expect("another tool's SPEC is traced", code == 0 and f"| {BSP} | It writes a linker script." in table,
           errors + table)
with tempfile.TemporaryDirectory() as folder:
    code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES),
                               extra={"docs/SPEC-ptbsp.md": f"# ptbsp\n\n- [{A}] Again.\n"}))
    expect("an ID in two SPEC files", code == 1 and f"SPEC-ptbsp.md:3: {A} is also at SPEC.md line" in errors,
           f"exit {code}: {errors}")

for name, (spec, files, message) in cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, spec, dict(files)))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

# The tool requirements above SPEC (plan 0.2:E14.T2).
R1, R2 = "REQ" + "-1", "REQ" + "-2"
GOOD_TOOLS = (f"# Tool requirements\n\n### {R1}: Directives\n\n[{R1}] Directives work.\n\n"
              f"- **Refined by:** `DIR`\n\n### {R2}: Options\n\n[{R2}] Options work.\n\n- **Refined by:** `CLI`, `DIR`\n\n"
              f"## Retired requirement IDs\n\nNone yet.\n")

with tempfile.TemporaryDirectory() as folder:
    root = project(folder, GOOD_SPEC, dict(GOOD_FILES), GOOD_TOOLS)
    code, errors = run(root)
    expect("tool requirements: a good project writes its table", code == 0, errors)
    table = (root / "docs" / "qualification" / "TRACE.md").read_text(encoding="utf-8")
    expect("tool requirements: the row", f"| {R1} | Directives | DIR | 2: 1 tested, 1 by inspection |" in table,
           table)
    expect("tool requirements: two areas", f"| {R2} | Options | CLI, DIR | 3: 2 tested, 1 by inspection |" in table,
           table)
    code, errors = run(root, "--check")
    expect("tool requirements: --check passes when current", code == 0, errors)

tool_cases = {
    "an area under no tool requirement": (GOOD_TOOLS.replace("`CLI`, `DIR`", "`DIR`"),
                                          "SPEC's CLI is under no tool requirement"),
    "a tool requirement with no area": (GOOD_TOOLS.replace("- **Refined by:** `DIR`\n\n### ", "### "),
                                        f"{R1} is refined by no SPEC area"),
    "an unknown area": (GOOD_TOOLS.replace("`CLI`, `DIR`", "`CLI`, `DIR`, `FOO`"), "names FOO"),
    "a marker under another heading": (GOOD_TOOLS.replace(f"[{R2}] Options", f"[{R1}] Options"),
                                       f"[{R1}] isn't under its own heading"),
    "a duplicate tool requirement": (GOOD_TOOLS.replace(f"### {R2}: Options", f"### {R1}: Options"),
                                     f"{R1} is also at line"),
}
for name, (tools, message) in tool_cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES), tools))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

# A tool requirement may be refined by single SPEC requirements as well as
# areas (plan 0.3:E6.T4): an area is then covered when each of its IDs is
# under some tool requirement.
BY_IDS = (f"# Tool requirements\n\n### {R1}: Directives\n\n[{R1}] Directives work.\n\n"
          f"- **Refined by:** `{A}`\n\n### {R2}: Options\n\n[{R2}] Options work.\n\n"
          f"- **Refined by:** `CLI`, `{B}`\n\n## Retired requirement IDs\n\nNone yet.\n")
with tempfile.TemporaryDirectory() as folder:
    root = project(folder, GOOD_SPEC, dict(GOOD_FILES), BY_IDS)
    code, errors = run(root)
    expect("tool requirements by ID: a good project writes its table", code == 0, errors)
    table = (root / "docs" / "qualification" / "TRACE.md").read_text(encoding="utf-8")
    expect("tool requirements by ID: one ID", f"| {R1} | Directives | {A} | 1: 1 tested |" in table, table)
    expect("tool requirements by ID: an area and an ID",
           f"| {R2} | Options | CLI, {B} | 2: 1 tested, 1 by inspection |" in table, table)
id_cases = {
    "an ID under no tool requirement": (BY_IDS.replace(f"`CLI`, `{B}`", "`CLI`"),
                                        f"{B} is under no tool requirement"),
    "an unknown ID": (BY_IDS.replace(f"`{A}`", f"`{A}`, `{ident('DIR', 9)}`"),
                      f"names {ident('DIR', 9)}, which SPEC doesn't have"),
}
for name, (tools, message) in id_cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES), tools))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

# The architecture's elements and interfaces (plan 0.2:E14.A1).
E1, E2, I1 = "ARCH" + "-1", "ARCH" + "-2", "ARCH" + "-3"
SOURCES = ["src/a/x.cpp", "src/a/y.cpp", "src/b/z.cpp", "include/ptasm/b/z.h", "src/grammar/generated/p.cpp"]
GOOD_ARCH = (f"# Architecture\n\n## 10. Elements and interfaces\n\n### Elements\n\n#### {E1}: Directives\n\n"
             f"[{E1}] Reads directives.\n\n- **Implements:** `DIR`\n- **Source:** `src/a/`\n\n"
             f"#### {E2}: Options\n\n[{E2}] Reads options.\n\n- **Implements:** `CLI`\n- **Source:** `src/b/z.cpp`\n\n"
             f"### Interfaces\n\n#### {I1}: Settings\n\n[{I1}] What options decide.\n\n- **Between:** {E2}; {E1}\n"
             f"- **Defined in:** `include/ptasm/b/z.h`\n\n### Retired architecture IDs\n\nNone yet.\n")

with tempfile.TemporaryDirectory() as folder:
    root = project(folder, GOOD_SPEC, dict(GOOD_FILES), architecture=GOOD_ARCH, sources=SOURCES)
    code, errors = run(root)
    expect("architecture: a good project writes its table", code == 0, errors)
    table = (root / "docs" / "qualification" / "TRACE.md").read_text(encoding="utf-8")
    expect("architecture: an element's row", f"| {E1} | Directives | DIR | `src/a/` |" in table, table)
    expect("architecture: an interface's row", f"| {I1} | Settings | {E2}, {E1} | `include/ptasm/b/z.h` |" in table,
           table)

arch_cases = {
    "an area no element implements": (GOOD_ARCH.replace("`CLI`", "`DIR`"), SOURCES,
                                      "SPEC's CLI is implemented by no element"),
    "a source file no element has": (GOOD_ARCH, [*SOURCES, "src/c/w.cpp"], "src/c/w.cpp is no element's source"),
    "a source file two elements have": (GOOD_ARCH.replace("`src/b/z.cpp`", "`src/b/z.cpp`, `src/a/x.cpp`"), SOURCES,
                                        f"src/a/x.cpp is the source of {E1}, {E2}"),
    "a path that doesn't exist": (GOOD_ARCH.replace("`src/b/z.cpp`", "`src/b/z.cpp`, `src/b/gone.cpp`"), SOURCES,
                                  "names src/b/gone.cpp, which doesn't exist"),
    "an interface between nothing known": (GOOD_ARCH.replace(f"{E2}; {E1}", f"{E2}; ARCH-9"), SOURCES,
                                           "is between ARCH-9, which isn't"),
    "an element with no area": (GOOD_ARCH.replace("- **Implements:** `DIR`\n", ""), SOURCES,
                                f"{E1} implements no SPEC area"),
}
for name, (architecture, sources, message) in arch_cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES), architecture=architecture, sources=sources))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

# The safety manual's and the known defects' IDs (plan 0.2:E14.A7).
MANUAL = ("# Safety manual\n\n- **AoU-1: Recorded.** Text.\n- **AoU-3: Checked.** Text.\n\n"
          "## Retired assumptions\n\n- AoU-2: merged into AoU-1.\n")
DEFECTS = "# Known defects\n\n### KD-1: A wrong byte\n\nText.\n"
GOOD_DOCS = {"docs/SAFETY_MANUAL.md": MANUAL, "docs/KNOWN_DEFECTS.md": DEFECTS,
             "docs/OTHER.md": "See AoU-1, AoU-3 and KD-1; AoU-2 is retired.\n"}

with tempfile.TemporaryDirectory() as folder:
    code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES), extra=GOOD_DOCS))
    expect("families: defined and cited", code == 0, errors)

family_cases = {
    "an assumption cited but not defined": ({"docs/OTHER.md": "See AoU-7.\n"}, "cites AoU-7, which isn't defined"),
    "a defect cited but not defined": ({"CHANGELOG.md": "Fixed (KD-4).\n"}, "cites KD-4, which isn't defined"),
    "a defect defined twice": ({"docs/KNOWN_DEFECTS.md": DEFECTS + "### KD-1: Again\n"}, "KD-1 is also defined"),
    "an assumption both defined and retired": (
        {"docs/SAFETY_MANUAL.md": MANUAL.replace("- AoU-2: merged", "- AoU-3: merged")},
        "AoU-3 is both defined and retired"),
}
for name, (changes, message) in family_cases.items():
    with tempfile.TemporaryDirectory() as folder:
        code, errors = run(project(folder, GOOD_SPEC, dict(GOOD_FILES), extra={**GOOD_DOCS, **changes}))
        expect(name, code == 1 and message in errors, f"exit {code}: {errors}")

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)

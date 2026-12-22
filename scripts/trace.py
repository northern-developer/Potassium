#!/usr/bin/env python3
"""The trace from the tool requirements to SPEC's, and from SPEC's to the
tests (plan 0.2:E13.T2, E14.T2).

docs/REQUIREMENTS.md, where it exists, names each tool requirement in a
heading `### REQ-<n>: <title>`, opens its statement with `[REQ-<n>]`, and
lists what refines it on a line `- **Refined by:** `CLI`, ...`: SPEC areas,
or single SPEC requirements (`SPEC-BSP-3`). Every SPEC requirement must be
under at least one: by its area, or by its own ID.

docs/ARCHITECTURE.md, where it has them, names each element and interface
in a heading `#### ARCH-<n>: <title>` under `### Elements` or
`### Interfaces`, opens its text with `[ARCH-<n>]`, and lists an element's
SPEC areas (`- **Implements:**`) and source (`- **Source:**`, files or
folders ending in `/`), an interface's elements (`- **Between:**`) and
where it is defined (`- **Defined in:**`). Every SPEC area holding a
requirement must be implemented by an element, and every file under src/
(but the generated parsers) and include/ptasm/ must be the source of
exactly one element or where an interface is defined.

The safety manual's assumptions of use (`- **AoU-<n>: ...**`, retired ones
listed as `- AoU-<n>:` under "Retired assumptions") and the known defects
(`### KD-<n>: ...`) are checked as IDs too: each defined once, and every
`AoU-<n>` or `KD-<n>` cited in the documents, scripts, CHANGELOG or plan
defined (plan 0.2:E14.A7).

SPEC (docs/SPEC.md) names each requirement `[SPEC-<AREA>-<n>]` at the
start of its statement, or `[SPEC-<AREA>-<n>; inspection]` where it is
checked by reading, not by a test. A test cites the IDs it checks in a
comment (`// SPEC-DIR-12`, `# SPEC-DIR-12`) on or above its TEST_CASE or
add_test. A retired ID stays listed in SPEC's "Retired requirement IDs"
section as `- SPEC-<AREA>-<n>: ...`.

This writes docs/qualification/TRACE.md: each tool requirement with its
SPEC areas and how many of their requirements are tested; then every SPEC
ID, the start of its statement, and the tests that cite it.

Usage: trace.py [--root DIR]            write the trace table
       trace.py [--root DIR] --check    exit 1 if a duplicate ID, an ID with
                                        no test and not marked inspection,
                                        a citation of an unknown ID, a tool
                                        requirement refined by nothing or by an
                                        unknown area or ID, a SPEC requirement
                                        under no tool requirement, or an
                                        out-of-date table
                                        is found
"""

import argparse
import pathlib
import re
import sys

ID = r"SPEC-[A-Z]+-[0-9]+"
MARKER = re.compile(r"\[(" + ID + r")(; inspection)?\]")
CITATION = re.compile(r"\b(" + ID + r")\b")
RETIRED_HEADING = re.compile(r"^#+ .*Retired requirement IDs", re.M)
RETIRED_ENTRY = re.compile(r"^- (" + ID + r"):", re.M)
TEST_NAME = [
    re.compile(r'TEST_CASE\("((?:[^"\\]|\\.)*)"'),
    re.compile(r"add_test\(NAME ([\w.${}-]+)"),
    re.compile(r"ptasm_link_check\(([\w.${}-]+)"),  # CMakeLists.txt's helper around add_test
]
SCANNED = {".cpp", ".h", ".py", ".cmake", ".txt"}
# SPEC's areas, in its order (the design in plan 0.2:E13.T2).
# SPEC's areas, then those of the other tools' specifications
# (docs/SPEC-<tool>.md), which share one ID space.
AREAS = ["CLI", "SRC", "EXPR", "DIR", "SEC", "MF", "SEM", "SYS", "BRD", "ENC", "OUT", "ELF", "LST", "DIAG", "LIM", "BSP", "SIM"]
EXCERPT = 90
TOOL_ID = r"REQ-[0-9]+"
TOOL_HEADING = re.compile(r"^### (" + TOOL_ID + r"): (.+)$")
TOOL_MARKER = re.compile(r"^\[(" + TOOL_ID + r")\]")
TOOL_REFINED = re.compile(r"^- \*\*Refined by:\*\* (.+)$")
TOOL_RETIRED = re.compile(r"^- (" + TOOL_ID + r"):", re.M)
ARCH_ID = r"ARCH-[0-9]+"
ARCH_HEADING = re.compile(r"^#### (" + ARCH_ID + r"): (.+)$")
ARCH_MARKER = re.compile(r"^\[(" + ARCH_ID + r")\]")
ARCH_GROUP = re.compile(r"^### (Elements|Interfaces)\s*$")
ARCH_FIELD = re.compile(r"^- \*\*(Implements|Source|Between|Defined in):\*\* (.+)$")
ARCH_RETIRED_HEADING = re.compile(r"^#+ .*Retired architecture IDs", re.M)
ARCH_RETIRED = re.compile(r"^- (" + ARCH_ID + r"):", re.M)
SOURCE_ROOTS = ["src", "include/ptasm"]
# ID families defined in a document of their own: the family, its file, how
# a definition is written, and the heading of its retired list (none: never retired).
FAMILIES = [
    ("AoU", "docs/SAFETY_MANUAL.md", re.compile(r"^- \*\*(AoU-[0-9]+):", re.M), "Retired assumptions"),
    ("KD", "docs/KNOWN_DEFECTS.md", re.compile(r"^### (KD-[0-9]+):", re.M), None),
]
FAMILY_CITATION = re.compile(r"\b((?:AoU|KD)-[0-9]+)\b")
CITED_IN = ["*.md", "docs/**/*.md", "scripts/*.py", "plan/**/*.md", "CMakeLists.txt"]
GENERATED = "src/grammar/generated/"


class ArchPart:
    def __init__(self, ident, title, group, line):
        self.ident = ident
        self.title = title
        self.interface = group == "Interfaces"
        self.line = line
        self.marked = False
        self.areas = []
        self.paths = []
        self.between = []


class ToolRequirement:
    def __init__(self, ident, title, line):
        self.ident = ident
        self.title = title
        self.line = line
        self.marked = False
        self.areas = []
        self.ids = []  # single SPEC requirements, beside its areas


class Requirement:
    def __init__(self, ident, inspection, statement, line, file="SPEC.md"):
        self.ident = ident
        self.inspection = inspection
        self.statement = statement
        self.line = line
        self.file = file
        self.tests = []


def excerpt(text):
    text = re.sub(r"\s+", " ", text).strip().replace("|", "\\|")
    return text if len(text) <= EXCERPT else text[: EXCERPT - 3].rstrip() + "..."


def statement(lines, index, start):
    """The text a marker opens: the rest of its line, and, outside a table,
    the lines after it up to the next marker, bullet, heading or blank line."""
    text = lines[index][start:]
    if not lines[index].lstrip().startswith("|"):
        for line in lines[index + 1:]:
            if not line.strip() or line.lstrip().startswith(("- ", "|", "#")) or MARKER.search(line):
                break
            text += " " + line
    following = MARKER.search(text)
    return text[: following.start()] if following else text


def read_spec(path, problems, requirements, retired):
    name = path.name
    text = path.read_text(encoding="utf-8")
    retired_at = RETIRED_HEADING.search(text)
    body, retired_text = (text[: retired_at.start()], text[retired_at.start():]) if retired_at else (text, "")
    lines = body.splitlines()
    for number, line in enumerate(lines, 1):
        for found in MARKER.finditer(line):
            ident = found[1]
            if ident in requirements:
                earlier = requirements[ident]
                problems.append(f"{name}:{number}: {ident} is also at {earlier.file} line {earlier.line}")
                continue
            if ident.split("-")[1] not in AREAS:
                problems.append(f"{name}:{number}: {ident}'s area isn't one of {', '.join(AREAS)}")
            requirements[ident] = Requirement(ident, bool(found[2]), excerpt(statement(lines, number - 1, found.end())),
                                              number, name)
    retired |= set(RETIRED_ENTRY.findall(retired_text))


def read_specs(root, problems):
    """SPEC.md, then each other tool's docs/SPEC-<tool>.md: one ID space."""
    requirements, retired = {}, set()
    for path in [root / "docs" / "SPEC.md", *sorted((root / "docs").glob("SPEC-*.md"))]:
        read_spec(path, problems, requirements, retired)
    for ident in sorted(retired & requirements.keys()):
        problems.append(f"{requirements[ident].file}: {ident} is both a requirement and retired")
    return requirements, retired


def read_tool_requirements(path, problems):
    """REQUIREMENTS.md's tool requirements, by ID, in order; none if the file
    doesn't exist."""
    if not path.exists():
        return {}
    text = path.read_text(encoding="utf-8")
    retired_at = RETIRED_HEADING.search(text)
    body, retired_text = (text[: retired_at.start()], text[retired_at.start():]) if retired_at else (text, "")
    found = {}
    current = None
    for number, line in enumerate(body.splitlines(), 1):
        if heading := TOOL_HEADING.match(line):
            ident = heading[1]
            if ident in found:
                problems.append(f"REQUIREMENTS.md:{number}: {ident} is also at line {found[ident].line}")
                current = None
                continue
            current = found[ident] = ToolRequirement(ident, heading[2].strip(), number)
        elif marker := TOOL_MARKER.match(line):
            if current is None or marker[1] != current.ident:
                problems.append(f"REQUIREMENTS.md:{number}: [{marker[1]}] isn't under its own heading")
            else:
                current.marked = True
        elif (refined := TOOL_REFINED.match(line)) and current is not None:
            current.areas = re.findall(r"`([A-Z]+)`", refined[1])
            current.ids = re.findall(r"`(SPEC-[A-Z]+-[0-9]+)`", refined[1])
            for area in current.areas:
                if area not in AREAS:
                    problems.append(f"REQUIREMENTS.md:{number}: {current.ident} names {area}, "
                                    f"which isn't one of SPEC's areas ({', '.join(AREAS)})")
    for requirement in found.values():
        if not requirement.marked:
            problems.append(f"REQUIREMENTS.md:{requirement.line}: {requirement.ident}'s statement "
                            f"doesn't open with [{requirement.ident}]")
        if not requirement.areas and not requirement.ids:
            problems.append(f"REQUIREMENTS.md:{requirement.line}: {requirement.ident} is refined by no SPEC area")
    for ident in sorted(set(TOOL_RETIRED.findall(retired_text)) & found.keys()):
        problems.append(f"REQUIREMENTS.md: {ident} is both a requirement and retired")
    return found


def read_architecture(root, problems):
    """ARCHITECTURE.md's elements and interfaces, by ID, in order; none if it
    has none."""
    path = root / "docs" / "ARCHITECTURE.md"
    if not path.exists():
        return {}
    text = path.read_text(encoding="utf-8")
    retired_at = ARCH_RETIRED_HEADING.search(text)
    body, retired_text = (text[: retired_at.start()], text[retired_at.start():]) if retired_at else (text, "")
    found = {}
    group = None
    current = None
    for number, line in enumerate(body.splitlines(), 1):
        if heading := ARCH_GROUP.match(line):
            group = heading[1]
        elif heading := ARCH_HEADING.match(line):
            ident = heading[1]
            if ident in found:
                problems.append(f"ARCHITECTURE.md:{number}: {ident} is also at line {found[ident].line}")
                current = None
            elif group is None:
                problems.append(f"ARCHITECTURE.md:{number}: {ident} isn't under ### Elements or ### Interfaces")
                current = None
            else:
                current = found[ident] = ArchPart(ident, heading[2].strip(), group, number)
        elif marker := ARCH_MARKER.match(line):
            if current is None or marker[1] != current.ident:
                problems.append(f"ARCHITECTURE.md:{number}: [{marker[1]}] isn't under its own heading")
            else:
                current.marked = True
        elif (field := ARCH_FIELD.match(line)) and current is not None:
            name, value = field[1], field[2]
            if name == "Implements":
                current.areas = re.findall(r"`([A-Z]+)`", value)
            elif name in ("Source", "Defined in"):
                current.paths = re.findall(r"`([^`]+)`", value)
            else:
                current.between = re.findall(ARCH_ID, value)
    for part in found.values():
        where = f"ARCHITECTURE.md:{part.line}: {part.ident}"
        if not part.marked:
            problems.append(f"{where}'s text doesn't open with [{part.ident}]")
        if not part.paths:
            problems.append(f"{where} names no {'definition' if part.interface else 'source'}")
        for named in part.paths:
            if not (root / named).exists():
                problems.append(f"{where} names {named}, which doesn't exist")
        if part.interface:
            for other in part.between:
                if other not in found:
                    problems.append(f"{where} is between {other}, which isn't an element or interface")
        else:
            if not part.areas:
                problems.append(f"{where} implements no SPEC area")
            for area in part.areas:
                if area not in AREAS:
                    problems.append(f"{where} names {area}, which isn't one of SPEC's areas ({', '.join(AREAS)})")
    for ident in sorted(set(ARCH_RETIRED.findall(retired_text)) & found.keys()):
        problems.append(f"ARCHITECTURE.md: {ident} is both an element or interface and retired")
    if found:
        check_sources(root, found, problems)
    return found


def check_sources(root, parts, problems):
    """Every source file is one element's, or where an interface is defined."""
    def covers(named, relative):
        return relative == named or (named.endswith("/") and relative.startswith(named))

    for top in SOURCE_ROOTS:
        for path in sorted((root / top).rglob("*")):
            relative = path.relative_to(root).as_posix()
            if not path.is_file() or relative.startswith(GENERATED):
                continue
            owners = [part.ident for part in parts.values()
                      if not part.interface and any(covers(named, relative) for named in part.paths)]
            defined = any(part.interface and any(covers(named, relative) for named in part.paths)
                          for part in parts.values())
            if len(owners) > 1:
                problems.append(f"{relative} is the source of {', '.join(owners)}: one element only")
            elif not owners and not defined:
                problems.append(f"{relative} is no element's source in ARCHITECTURE.md")


def check_families(root, problems):
    """AoU-n and KD-n: each defined once in its own document; every citation
    of one defined (or, for AoU, retired)."""
    known = set()
    present = False
    for family, document, definition, retired_heading in FAMILIES:
        path = root / document
        if not path.exists():
            continue
        present = True
        text = path.read_text(encoding="utf-8")
        retired_at = text.find(f"## {retired_heading}") if retired_heading else -1
        body, retired_text = (text[:retired_at], text[retired_at:]) if retired_at >= 0 else (text, "")
        seen = {}
        for match in definition.finditer(body):
            ident = match[1]
            line = body.count("\n", 0, match.start()) + 1
            if ident in seen:
                problems.append(f"{document}:{line}: {ident} is also defined at line {seen[ident]}")
            seen[ident] = line
        retired = set(re.findall(rf"^- ({family}-[0-9]+):", retired_text, re.M))
        for ident in sorted(retired & seen.keys()):
            problems.append(f"{document}: {ident} is both defined and retired")
        known |= seen.keys() | retired
    if not present:
        return
    files = sorted({path for pattern in CITED_IN for path in root.glob(pattern) if path.is_file()})
    for path in files:
        relative = path.relative_to(root).as_posix()
        for number, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            for ident in FAMILY_CITATION.findall(line):
                family = ident.split("-")[0]
                if not (root / dict((f, d) for f, d, _, _ in FAMILIES)[family]).exists():
                    continue
                if ident not in known:
                    problems.append(f"{relative}:{number}: cites {ident}, which isn't defined")


def test_name(lines, index):
    """The test a citation on line `index` belongs to: the next TEST_CASE or
    add_test within a few lines, else the one it sits inside."""
    for look in range(index, min(index + 8, len(lines))):
        for pattern in TEST_NAME:
            if found := pattern.search(lines[look]):
                return found[1]
    for look in range(index, -1, -1):
        for pattern in TEST_NAME:
            if found := pattern.search(lines[look]):
                return found[1]
    return None


def read_citations(root):
    citations = []
    files = [root / "CMakeLists.txt", *sorted((root / "tests").rglob("*"))]
    for path in files:
        if not path.is_file() or path.suffix not in SCANNED or "fixtures" in path.parts:
            continue
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        relative = path.relative_to(root).as_posix()
        for index, line in enumerate(lines):
            for found in CITATION.finditer(line):
                name = test_name(lines, index)
                where = f"`{relative}`" + (f": {name}" if name else "")
                citations.append((found[1], where, f"{relative}:{index + 1}"))
    return citations


def trace(root):
    problems = []
    requirements, retired = read_specs(root, problems)
    tools = read_tool_requirements(root / "docs" / "REQUIREMENTS.md", problems)
    architecture = read_architecture(root, problems)
    check_families(root, problems)
    if tools:
        covered = {area for tool in tools.values() for area in tool.areas}
        named = {ident for tool in tools.values() for ident in tool.ids}
        for tool in tools.values():
            for ident in tool.ids:
                if ident not in requirements:
                    problems.append(f"REQUIREMENTS.md:{tool.line}: {tool.ident} names {ident}, which SPEC doesn't have")
        used = {requirement.ident.split("-")[1] for requirement in requirements.values()}
        for area in AREAS:
            if area not in used or area in covered:
                continue
            inside = [ident for ident in requirements if ident.split("-")[1] == area]
            missing = [ident for ident in inside if ident not in named]
            if len(missing) == len(inside):
                problems.append(f"REQUIREMENTS.md: SPEC's {area} is under no tool requirement")
            else:
                problems += [f"REQUIREMENTS.md: {ident} is under no tool requirement" for ident in missing]
    if architecture:
        implemented = {area for part in architecture.values() if not part.interface for area in part.areas}
        used = {requirement.ident.split("-")[1] for requirement in requirements.values()}
        for area in AREAS:
            if area in used and area not in implemented:
                problems.append(f"ARCHITECTURE.md: SPEC's {area} is implemented by no element")
    for ident, where, place in read_citations(root):
        if ident in requirements:
            if where not in requirements[ident].tests:
                requirements[ident].tests.append(where)
        elif ident not in retired:
            problems.append(f"{place}: cites {ident}, which SPEC doesn't have")
    for requirement in requirements.values():
        if not requirement.tests and not requirement.inspection:
            problems.append(f"{requirement.file}:{requirement.line}: {requirement.ident} has no test and isn't "
                            "marked inspection")
    return requirements, tools, architecture, problems


def area_summary(requirements, areas, ids=()):
    """How many of the SPEC requirements in `areas`, or named in `ids`, are
    tested, by inspection or neither."""
    listed = [requirement for requirement in requirements.values()
              if requirement.ident.split("-")[1] in areas or requirement.ident in ids]
    tested = sum(1 for requirement in listed if requirement.tests)
    inspected = sum(1 for requirement in listed if requirement.inspection and not requirement.tests)
    parts = [f"{tested} tested"] + ([f"{inspected} by inspection"] if inspected else [])
    untested = len(listed) - tested - inspected
    parts += [f"{untested} neither"] if untested else []
    return f"{len(listed)}: " + ", ".join(parts)


def table(requirements, tools, architecture):
    out = [
        "# Requirements trace",
        "",
        "Generated by `scripts/trace.py` from `docs/REQUIREMENTS.md`,",
        "`docs/ARCHITECTURE.md`, `docs/SPEC*.md` and the tests; don't edit it by",
        "hand. Each tool requirement, the SPEC areas that refine it and how many",
        "of their requirements are tested; the architecture's elements, the SPEC",
        "areas each implements and its source, and its interfaces; then",
        "each requirement of SPEC, the start of its statement, and the tests that",
        "check it, or \"inspection\" where it is checked by reading. `ctest`",
        "checks that it is current (`spec-trace`).",
        "",
    ]
    if tools:
        out += ["## Tool requirements", "", f"{len(tools)} tool requirements, each refined by SPEC's areas or requirements.", "",
                "| ID | Requirement | Refined by | SPEC requirements |", "|---|---|---|---|"]
        for tool in tools.values():
            out.append(f"| {tool.ident} | {excerpt(tool.title)} | {', '.join(tool.areas + tool.ids)} | "
                       f"{area_summary(requirements, tool.areas, tool.ids)} |")
        out += [""]
    if architecture:
        elements = [part for part in architecture.values() if not part.interface]
        interfaces = [part for part in architecture.values() if part.interface]
        out += ["## Architecture", "", f"{len(elements)} elements, {len(interfaces)} interfaces "
                "(`docs/ARCHITECTURE.md` §10).", "",
                "| ID | Element | Implements | Source |", "|---|---|---|---|"]
        for part in elements:
            out.append(f"| {part.ident} | {excerpt(part.title)} | {', '.join(part.areas)} | "
                       f"{', '.join('`' + named + '`' for named in part.paths)} |")
        out += ["", "| ID | Interface | Between | Defined in |", "|---|---|---|---|"]
        for part in interfaces:
            out.append(f"| {part.ident} | {excerpt(part.title)} | {', '.join(part.between) or 'outside ptasm'} | "
                       f"{', '.join('`' + named + '`' for named in part.paths)} |")
        out += [""]
    if tools or architecture:
        out += ["## SPEC's requirements", ""]
    by_area = {area: [] for area in AREAS}
    for requirement in requirements.values():
        by_area.setdefault(requirement.ident.split("-")[1], []).append(requirement)
    tested = sum(1 for requirement in requirements.values() if requirement.tests)
    inspected = sum(1 for requirement in requirements.values() if requirement.inspection and not requirement.tests)
    out += [f"{len(requirements)} requirements: {tested} tested, {inspected} by inspection.", ""]
    for area in AREAS:
        listed = sorted(by_area[area], key=lambda requirement: int(requirement.ident.rsplit("-", 1)[1]))
        if not listed:
            continue
        out += [f"## {area}", "", "| ID | Statement | Checked by |", "|---|---|---|"]
        for requirement in listed:
            checked = "; ".join(requirement.tests) if requirement.tests else "inspection"
            if requirement.tests and requirement.inspection:
                checked += "; inspection"
            out.append(f"| {requirement.ident} | {requirement.statement} | {checked} |")
        out.append("")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=str(pathlib.Path(__file__).resolve().parent.parent))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root = pathlib.Path(args.root)
    requirements, tools, architecture, problems = trace(root)
    out_path = root / "docs" / "qualification" / "TRACE.md"
    text = table(requirements, tools, architecture)
    if args.check:
        if not out_path.exists() or out_path.read_text(encoding="utf-8") != text:
            problems.append("docs/qualification/TRACE.md is out of date: run scripts/trace.py")
        for problem in problems:
            print(problem, file=sys.stderr)
        sys.exit(1 if problems else 0)
    for problem in problems:
        print(problem, file=sys.stderr)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(text, encoding="utf-8")
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""The change record (plan 0.2:E14.T5): every plan item and logged problem,
by the release that shipped it.

Each closed Ticket (plan/<V.R>/E<nn>/T<mm>-*.md) and Addendum (`### A<k>:`
in an Epic's or a Ticket's file) lists, after its status:

    - **Type:** change | problem
    - **Requirements:** SPEC-ELF-4 (changed), REQ-3 (added) | none: <why>
    - **Verified by:** test_elf; ident-rv32i | inspection
    - **Released in:** 0.2.5

and each entry of a release's issue log (plan/<V.R>/ISSUES*.md) its
`- **Released in**:`. The record starts with 0.2 (FIRST): earlier plans
and issue logs are left as they are. An item done outside any release
(research before the plan) says `- **Released in:** not released: <why>`. An item whose release's "Output changes" in
CHANGELOG.md names it is marked as changing output. A renumbered item keeps
its old ID in a `**Was:**` line, so the CHANGELOG may still cite the old one.

This writes docs/qualification/CHANGES.md. With --check it also fails if a
completed item lacks the fields, or one released in 0.2.5 or later names a
requirement (SPEC-, REQ-, ARCH-) or a test that doesn't exist; items
released before 0.2.5 were back-filled and may say "not recorded".

Usage: records.py [--root DIR] [--check]
"""

import argparse
import pathlib
import re
import sys

FIELDS = ["Type", "Requirements", "Verified by", "Released in"]
FIELD = re.compile(r"^- \*\*(" + "|".join(FIELDS) + r"):\*\* (.+)$", re.M)
STATUS = re.compile(r"^\*\*Status:\*\* (.+)$", re.M)
WAS = re.compile(r"^\*\*Was:\*\* (.+)$", re.M)
ADDENDUM = re.compile(r"^### (A\d+): (.+)$", re.M)
ISSUE = re.compile(r"^## (\d+)\. (.+?)(?: -- [A-Z]+)?$", re.M)
ISSUE_RELEASED = re.compile(r"^- \*\*Released in\*\*: (\S+)$", re.M)
ITEM_ID = re.compile(r"\b(\d+\.\d+):(E\d+(?:\.[TA]\d+)*)\b")
REQUIREMENT_ID = re.compile(r"\b(?:SPEC-[A-Z]+|REQ|ARCH)-\d+\b")
CHECKED_FROM = (0, 2, 5)
FIRST = (0, 2)


def version(text):
    return tuple(int(part) for part in text.split("."))


class Item:
    def __init__(self, ident, title, status, body, where):
        self.ident = ident
        self.title = title
        self.status = status
        self.fields = dict(FIELD.findall(body))
        was = WAS.search(body)
        self.was = {f"{vr}:{ident}" for vr, ident in ITEM_ID.findall(was[1])} if was else set()
        self.where = where


def sections(text, heading):
    """Each match of `heading`, with the text up to the next heading of the same level or above."""
    found = list(heading.finditer(text))
    for index, match in enumerate(found):
        end = found[index + 1].start() if index + 1 < len(found) else len(text)
        following = re.search(r"^#{1,3} ", text[match.end():end], re.M)
        yield match, text[match.end(): match.end() + following.start()] if following else text[match.end():end]


def read_items(root):
    items = []
    for release in sorted((root / "plan").glob("[0-9]*.[0-9]*")):
        if version(release.name) < FIRST:
            continue
        for path in sorted(release.rglob("*.md")):
            text = path.read_text(encoding="utf-8")
            heading = re.match(r"# (\d+\.\d+):(E\d+(?:\.T\d+)?): (.+)", text)
            if not heading:
                continue
            owner = f"{heading[1]}:{heading[2]}"
            where = path.relative_to(root).as_posix()
            if ".T" in heading[2]:
                first_addendum = ADDENDUM.search(text)
                body = text[: first_addendum.start()] if first_addendum else text
                status = STATUS.search(body)
                items.append(Item(owner, heading[3].strip(), status[1] if status else "", body, where))
            for match, body in sections(text, ADDENDUM):
                status = STATUS.search(body)
                items.append(Item(f"{owner}.{match[1]}", match[2].strip(), status[1] if status else "", body, where))
    return items


def read_issues(root):
    issues = []
    for path in sorted((root / "plan").glob("[0-9]*.[0-9]*/ISSUES*.md")):
        if version(path.parent.name) < FIRST:
            continue
        text = path.read_text(encoding="utf-8")
        for match, body in sections(text, ISSUE):
            released = ISSUE_RELEASED.search(body)
            issues.append((f"issue {match[1]}", match[2].strip(), released[1] if released else None,
                           path.relative_to(root).as_posix()))
    return issues


def output_changes(root):
    """Each release's plan items named under its "Output changes"."""
    found = {}
    text = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    for match in re.finditer(r"^## \[(\d+\.\d+\.\d+)\][^\n]*\n(.*?)(?=^## \[|\Z)", text, re.M | re.S):
        part = re.search(r"^### Output changes\n(.*?)(?=^### |\Z)", match[2], re.M | re.S)
        if part:
            found[match[1]] = {f"{vr}:{ident}" for vr, ident in ITEM_ID.findall(part[1])}
    return found


def known_requirements(root):
    known = set()
    docs = root / "docs"
    for path in [docs / "SPEC.md", *sorted(docs.glob("SPEC-*.md")), docs / "REQUIREMENTS.md", docs / "ARCHITECTURE.md"]:
        if path.exists():
            known |= set(REQUIREMENT_ID.findall(path.read_text(encoding="utf-8")))
    return known


def test_patterns(root):
    """Every test a record may name: an add_test's name (its ${...} parts
    matching anything), a doctest suite (tests/test_*.cpp), or inspection."""
    cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
    names = re.findall(r"(?:add_test\(NAME|ptasm_link_check\() ?([\w.${}-]+)", cmake)
    patterns = ["".join(".+" if part.startswith("${") else re.escape(part)
                        for part in re.split(r"(\$\{[^}]*\})", name)) for name in names]
    patterns += [re.escape(path.stem) for path in (root / "tests").glob("test_*.cpp")]
    return re.compile("(" + "|".join(patterns) + "|inspection)$")


def check(root, items, issues, changes, problems):
    known = known_requirements(root)
    tests = test_patterns(root)
    for item in items:
        place = f"{item.where}: {item.ident}"
        if item.status.startswith("Completed"):
            missing = [field for field in FIELDS if field not in item.fields]
            if missing:
                problems.append(f"{place} is completed but has no {', '.join(missing)}")
                continue
        if not item.fields:
            continue
        if item.fields.get("Type") not in ("change", "problem"):
            problems.append(f"{place}: Type must be change or problem")
        released = item.fields.get("Released in", "")
        if released.startswith("not released: "):
            continue
        if not re.fullmatch(r"\d+\.\d+\.\d+", released):
            problems.append(f"{place}: Released in must be a release, V.R.m, or \"not released:\" and why")
            continue
        if version(released) < CHECKED_FROM:
            continue
        requirements = item.fields.get("Requirements", "")
        named = REQUIREMENT_ID.findall(requirements)
        if not named and not requirements.startswith("none:"):
            problems.append(f"{place}: Requirements must name IDs, or say \"none:\" and why")
        for ident in named:
            if ident not in known:
                problems.append(f"{place}: names {ident}, which no document defines")
        for test in (name.strip() for name in item.fields.get("Verified by", "").split(";")):
            if not tests.match(test):
                problems.append(f"{place}: names the test {test!r}, which isn't one")
    for ident, _, released, where in issues:
        if released is None:
            problems.append(f"{where}: {ident} has no Released in")
    released_items = {item.ident: item.fields.get("Released in") for item in items}
    for release, idents in changes.items():
        for ident in idents:
            if released_items.get(ident) != release:
                problems.append(f"CHANGELOG.md: {release}'s output changes name {ident}, "
                                f"which isn't released in {release}")


def cell(text):
    return text.replace("|", "\\|")


def table(items, issues, changes):
    by_release = {}
    for item in items:
        if re.fullmatch(r"\d+\.\d+\.\d+", item.fields.get("Released in", "")):
            by_release.setdefault(item.fields["Released in"], []).append(
                (item.ident, item.title, item.fields.get("Type", ""), item.fields.get("Requirements", ""),
                 item.fields.get("Verified by", ""), item.ident in changes.get(item.fields["Released in"], set())))
    for ident, title, released, _ in issues:
        if released:
            by_release.setdefault(released, []).append((ident, title, "problem", "--", "--", False))
    out = [
        "# Change record",
        "",
        "Every change and logged problem, by the release that shipped it: Automotive",
        "SPICE's SUP.9 and SUP.10 evidence (`docs/PROCESS.md`). Generated by",
        "`scripts/records.py` from the plan and the CHANGELOG; don't edit it by hand.",
        "An ID is a plan item (`ROADMAP.md`, \"Numbering\") or an entry of the",
        "release's issue log. **Output** marks an item the release's \"Output",
        "changes\" names. Items released before 0.2.5 were back-filled: their",
        "requirements predate requirement IDs.",
        "",
    ]
    for release in sorted(by_release, key=version, reverse=True):
        rows = sorted(by_release[release], key=lambda row: [int(n) if n.isdigit() else n
                                                            for n in re.split(r"(\d+)", row[0])])
        out += [f"## {release}", "", "| ID | Title | Type | Requirements | Verified by | Output |",
                "|---|---|---|---|---|---|"]
        for ident, title, kind, requirements, verified, changed in rows:
            out.append(f"| {ident} | {cell(title)} | {kind} | {cell(requirements)} | {cell(verified)} | "
                       f"{'yes' if changed else ''} |")
        out.append("")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=str(pathlib.Path(__file__).resolve().parent.parent))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    root = pathlib.Path(args.root)
    items, issues, changes = read_items(root), read_issues(root), output_changes(root)
    current = {old: item.ident for item in items for old in item.was}
    changes = {release: {current.get(ident, ident) for ident in idents} for release, idents in changes.items()}
    problems = []
    check(root, items, issues, changes, problems)
    text = table(items, issues, changes)
    out = root / "docs" / "qualification" / "CHANGES.md"
    if args.check:
        if not out.exists() or out.read_text(encoding="utf-8") != text:
            problems.append("docs/qualification/CHANGES.md is out of date: run scripts/records.py")
    else:
        out.write_text(text, encoding="utf-8")
    for problem in problems:
        print(problem, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

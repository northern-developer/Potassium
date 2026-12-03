#!/usr/bin/env python3
"""Checks the compliance map, docs/qualification/COMPLIANCE.md (plan
0.2:E14.T4): every clause and practice in scope appears exactly once,
none outside it, and every path it names exists. The scope is the IDs
below, from the standards' public structure; the map's titles and
judgements are its own.

Usage: compliance.py [--root DIR]
"""

import argparse
import pathlib
import re
import sys

ASPICE_PROCESSES = {"SWE.1": 6, "SWE.2": 5, "SWE.3": 5, "SWE.4": 5, "SWE.5": 7, "SWE.6": 5,
                    "SUP.1": 7, "SUP.8": 8, "SUP.9": 7, "SUP.10": 6, "MAN.3": 10}
SCOPE = (
    [f"11.4.{n}" for n in range(1, 10)] + ["11.5.1", "11.5.2"]
    + [f"7.4.4.{n}" for n in range(1, 20)]
    + [f"{process}.BP{n}" for process, count in ASPICE_PROCESSES.items() for n in range(1, count + 1)]
    + [f"GP2.1.{n}" for n in range(1, 7)] + [f"GP2.2.{n}" for n in range(1, 5)]
    + ["7", "8.3", "8.4", "8.5", "8.6", "13.3", "13.4"]
)
ROW = re.compile(r"^\| ([^|]+?) \|", re.M)
RANGE = re.compile(r"^(\d+(?:\.\d+)*)\.(\d+)-\1\.(\d+)$")
PATH = re.compile(r"`((?:docs|scripts|tests|include|src)/[^`]*|[A-Z_]+\.md)`")


def ids_of(cell):
    """A row's IDs: one, or a range "7.4.4.1-7.4.4.6"."""
    found = RANGE.match(cell)
    if found:
        return [f"{found[1]}.{n}" for n in range(int(found[2]), int(found[3]) + 1)]
    return [cell]


def check(root):
    problems = []
    text = (root / "docs" / "qualification" / "COMPLIANCE.md").read_text(encoding="utf-8")
    seen = {}
    for match in ROW.finditer(text):
        cell = match[1].strip()
        if cell in ("ID", "---") or cell.startswith("-"):
            continue
        for ident in ids_of(cell):
            if ident not in SCOPE:
                problems.append(f"COMPLIANCE.md: {ident} isn't a clause or practice in scope")
            elif ident in seen:
                problems.append(f"COMPLIANCE.md: {ident} appears twice")
            seen[ident] = True
    for ident in SCOPE:
        if ident not in seen:
            problems.append(f"COMPLIANCE.md: {ident} is in scope but not mapped")
    for named in sorted(set(PATH.findall(text))):
        path = named.split()[0]  # a command's arguments aside
        places = [root / path] + ([root / "docs" / "qualification" / path] if "/" not in path else [])
        if not any(list(root.glob(path)) if "*" in path else place.exists() for place in places):
            problems.append(f"COMPLIANCE.md: names {named}, which doesn't exist")
    return problems


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=str(pathlib.Path(__file__).resolve().parent.parent))
    problems = check(pathlib.Path(parser.parse_args().root))
    for problem in problems:
        print(problem, file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

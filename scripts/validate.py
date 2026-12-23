#!/usr/bin/env python3
"""ptasm's validation kit (plan 0.2:E13.T3): checks the ptasm a user built,
in their own setup, and writes a report for a tool qualification
(docs/SAFETY_MANUAL.md, AoU-2 and AoU-8).

1. The versions of ptasm and of every tool its build found.
2. With --build: ptasm's tests, run there (ctest), each SPEC requirement
   (docs/qualification/TRACE.md) passed or failed by the tests that cite
   it. A C++ test file's requirements take its whole binary's result.
3. For each --program, the user's own source:
   - determinism: assembled twice, the objects compared byte for byte;
   - reference: the object compared with the CPU's reference assembler's
     (llvm-mc for AMD64, GNU as for RV32I and OR1K): sections, bytes,
     relocations and symbols (tests/compiler/compare_elf.py);
   - round trip, for a CPU without a reference assembler (I386, MSP430):
     every instruction decoded by a disassembler that doesn't share
     ptasm's code, compared with the source (tests/isa_roundtrip.py). It
     reads plain instruction sources only: no operand left to a linker.
4. For each --board, ptbsp's files for the user's board (plan 0.3:E6.T4):
   - determinism: ptbsp run twice, link.ld, start.asm and board.inc
     compared byte for byte;
   - layout: start.asm and the kit's own program for the processor
     (tests/ptbsp/programs/<CPU>-timer.asm) assembled by ptasm and linked
     with link.ld by the user's linker: every loaded section inside the
     board's load region; with fixed vectors, code at the reset address
     and at each exception's vector; else _start at the board's reset
     address, or the region's base where the board gives none;
   - run: for a board QEMU models (riscv-virt, or1k-virt), that program
     run from reset: start-up, main, a timer interrupt, exit 0.
   A check whose tool or CPU isn't covered is reported "not available",
   never passed.

Usage: validate.py --ptasm PTASM [--build DIR] [--results JUNIT]
                   [--program SOURCE,MACHINE[,SYNTAX]]... [--ptbsp PTBSP]
                   [--board BOARD[,LINKER]]... [--work DIR] --out REPORT.md
  --build DIR     a configured ptasm build (CMakeCache.txt); runs its ctest
  --results FILE  ctest's JUnit file (--output-junit) from an earlier run, in place of running it
  --program       the user's source, the machine file's name (AMD64, RV32I, ...) or path,
                  and the syntax (intel or att; default: RV32I and OR1K intel, else by extension)
  --ptbsp PTBSP   the ptbsp to check (default: the one beside --ptasm)
  --board         a board file's bare name or path, and the linker to use (default: the
                  build's, by processor: GNU ld for OR1K, GNU ld or ld.lld for RV32I)
Exit status: 0 when nothing failed, 1 otherwise. Standard-library Python only.
"""

import argparse
import datetime
import importlib.util
import json
import os
import pathlib
import platform
import re
import shutil
import struct
import subprocess
import sys
import xml.etree.ElementTree as ElementTree

ROOT = pathlib.Path(__file__).resolve().parent.parent
TIMEOUT = 600

# The reference assembler of each CPU that has one, as the tests run it
# (CMakeLists.txt): its CMakeCache entry, its arguments before the source,
# and compare_elf.py's flags.
REFERENCES = {
    "AMD64": ("PTASM_LLVM_MC", "llvm-mc", ["-triple=x86_64-linux-gnu", "-filetype=obj"], []),
    "RV32I": ("PTASM_RISCV_AS", "riscv64-unknown-elf-as", ["-march=rv32i_zicsr_zifencei", "-mabi=ilp32", "-mno-relax"],
              ["--local-as-section"]),
    "OR1K": ("PTASM_OR1K_AS", "or1k-elf-as", [], []),
}
# The independent disassembler for each CPU tests/isa_roundtrip.py reads.
DISASSEMBLERS = {
    "AMD64": ("PTASM_OBJDUMP", "objdump"),
    "I386": ("PTASM_OBJDUMP", "objdump"),
    "RV32I": ("PTASM_RISCV_OBJDUMP", "riscv64-unknown-elf-objdump"),
    "OR1K": ("PTASM_OR1K_OBJDUMP", "or1k-elf-objdump"),
    "MSP430": ("PTASM_LLVM_OBJDUMP", "llvm-objdump"),
}
# The linkers each processor's boards are linked with, as the tests run them:
# a CMakeCache entry, the name to look for, and its flags.
LINKERS = {
    "RV32I": [("PTASM_RISCV_LD", "riscv64-unknown-elf-ld", ["-melf32lriscv"]), ("PTASM_LLD", "ld.lld", [])],
    "OR1K": [("PTASM_OR1K_LD", "or1k-elf-ld", [])],
}
# The boards QEMU models, by board file name: its CMakeCache entry, name and
# machine options.
QEMU_BOARDS = {
    "riscv-virt": ("PTASM_QEMU_SYSTEM_RISCV32", "qemu-system-riscv32", ["-M", "virt", "-bios", "none"]),
    "or1k-virt": ("PTASM_QEMU_SYSTEM_OR1K", "qemu-system-or1k", ["-M", "virt"]),
}
BOARD_FILES = ("link.ld", "start.asm", "board.inc")
SHF_ALLOC = 2
INTEL_BY_DEFAULT = {"RV32I", "OR1K"}  # as GCC writes them, read in ptasm's Intel syntax (the tests' -s intel)


def load_trace():
    spec = importlib.util.spec_from_file_location("trace", ROOT / "scripts" / "trace.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def run(command, **options):
    try:
        return subprocess.run(command, capture_output=True, text=True, timeout=TIMEOUT, check=False, **options)
    except (OSError, subprocess.TimeoutExpired) as problem:
        return subprocess.CompletedProcess(command, 127, "", str(problem))


def read_cache(build):
    cache = {}
    path = pathlib.Path(build) / "CMakeCache.txt" if build else None
    if path and path.is_file():
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            if found := re.match(r"([A-Za-z_0-9]+):[A-Z]+=(.*)$", line):
                cache[found[1]] = found[2]
    return cache


def tool(cache, key, name):
    found = cache.get(key, "")
    if found and not found.endswith("-NOTFOUND") and pathlib.Path(found).is_file():
        return found
    return shutil.which(name)


def version_of(path):
    result = run([path, "--version"])
    lines = (result.stdout or result.stderr).strip().splitlines()
    return lines[0].strip() if lines else "(no version printed)"


def versions(ptasm, cache):
    found = {"ptasm": version_of(ptasm), "Python": platform.python_version(), "platform": platform.platform()}
    for key in ("CMAKE_CXX_COMPILER", "CMAKE_COMMAND"):
        if cache.get(key):
            found[key] = f"{cache[key]}: {version_of(cache[key])}"
    for key, value in sorted(cache.items()):
        if key.startswith("PTASM_") and pathlib.Path(value).is_file() and value != ptasm:
            # A file the tests read, not run (QEMU's decodetree.py, an insns.decode),
            # has no version to ask for.
            runs = os.access(value, os.X_OK)
            found[key] = f"{pathlib.Path(value).name}: {version_of(value) if runs else '(a file the tests read)'}"
    return found


# ---------------------------------------------------------------- requirements

def ctest_results(build, results, work):
    """Each ctest test's result, by name: True passed, False failed."""
    if results is None:
        results = work / "ctest.xml"
        run(["ctest", "--test-dir", str(build), "--output-junit", str(results)])
    outcome = {}
    if not pathlib.Path(results).is_file():
        return outcome
    for case in ElementTree.parse(results).getroot().iter("testcase"):
        status = case.get("status", "")
        failed = case.find("failure") is not None or case.find("error") is not None or status == "fail"
        skipped = case.find("skipped") is not None or status in ("notrun", "disabled")
        if not skipped:
            outcome[case.get("name")] = not failed
    return outcome


def name_pattern(name):
    """A ctest name as CMakeLists.txt writes it, its ${...} parts matching anything."""
    return "".join(".+" if part.startswith("${") else re.escape(part) for part in re.split(r"(\$\{[^}]*\})", name))


def script_tests(cmake):
    """Each test script's name, with the tests whose add_test names it."""
    by_script = {}
    starts = [(found.start(), found[1]) for found in re.finditer(r"(?:add_test\(NAME|ptasm_link_check\() ?([\w.${}-]+)", cmake)]
    for found in re.finditer(r"tests/[\w/.-]+\.(?:cmake|py)", cmake):
        before = [name for start, name in starts if start < found.start()]
        if before and not re.fullmatch(r"\$\{[^}]*\}", before[-1]):  # a bare ${test} would match every test
            by_script.setdefault(pathlib.Path(found[0]).name, set()).add(before[-1])
    return by_script


def citation_tests(where, by_script):
    """The ctest names a citation stands for, as a pattern: an add_test's
    name, a C++ file's test binary, or the tests running a test script."""
    path = where.split("`")[1]
    name = where.split(": ", 1)[1] if ": " in where else None
    if path.endswith(".cpp"):
        return re.compile(re.escape(pathlib.Path(path).stem) + "$")
    if name is not None:
        return re.compile(name_pattern(name) + "$")
    names = by_script.get(pathlib.Path(path).name)
    return re.compile("(" + "|".join(name_pattern(test) for test in sorted(names)) + ")$") if names else None


def requirement_results(trace, outcome):
    requirements = trace.trace(ROOT)[0]
    by_script = script_tests((ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))
    rows = []
    for ident, requirement in requirements.items():
        ran, failed = [], []
        for where in requirement.tests:
            pattern = citation_tests(where, by_script)
            if pattern is None:
                continue
            for name, passed in outcome.items():
                if pattern.match(name):
                    (ran if passed else failed).append(name)
        if failed:
            verdict = "FAIL"
        elif ran:
            verdict = "pass"
        elif requirement.inspection and not requirement.tests:
            verdict = "inspection"
        else:
            verdict = "not run"
        rows.append((ident, verdict, sorted(set(failed or ran)), requirement.statement))
    return rows


# ---------------------------------------------------------------- the user's programs

def machine_name(machine):
    return pathlib.Path(machine).stem.upper() if machine.endswith(".json") else machine.upper()


def machine_path(machine):
    if machine.endswith(".json") or "/" in machine:
        return machine
    return str(ROOT / "machines" / f"{machine}.json")


def check_program(spec, ptasm, cache, work):
    parts = spec.split(",")
    source, machine = pathlib.Path(parts[0]).resolve(), parts[1]
    cpu = machine_name(machine)
    syntax = parts[2] if len(parts) > 2 else ("intel" if cpu in INTEL_BY_DEFAULT else None)
    folder = work / re.sub(r"[^\w.-]", "_", source.name)
    folder.mkdir(parents=True, exist_ok=True)
    syntax_flags = ["-s", syntax] if syntax else []
    checks = []
    dumped = run([ptasm, "--dump-machine", "-m", machine])
    elf = dumped.returncode == 0 and '"elf"' in dumped.stdout
    output = ["-f", "elf", "--no-ident"] if elf else ["-f", "bin"]

    objects = []
    for attempt in (1, 2):
        out = folder / f"ptasm-{attempt}.{'o' if elf else 'bin'}"
        result = run([ptasm, str(source), "-m", machine, *syntax_flags, *output, "-o", str(out)])
        if result.returncode != 0:
            return source, cpu, [("assemble", "FAIL", result.stderr.strip()[:500])]
        objects.append(out)
    same = objects[0].read_bytes() == objects[1].read_bytes()
    checks.append(("determinism", "pass" if same else "FAIL", f"two runs of {' '.join(output)}, byte for byte"))
    if not elf:
        reason = "the machine file has no elf block: no object to decode or compare"
        return source, cpu, [*checks, ("round trip", "not available", reason), ("reference", "not available", reason)]

    has_reference = cpu in REFERENCES and tool(cache, REFERENCES[cpu][0], REFERENCES[cpu][1]) is not None
    if has_reference:
        checks.append(("round trip", "not run", "the reference comparison below checks every byte, and more"))
    elif cpu in DISASSEMBLERS and (disassembler := tool(cache, *DISASSEMBLERS[cpu])):
        result = run([sys.executable, "-I", str(ROOT / "tests" / "isa_roundtrip.py"), "--ptasm", ptasm,
                      "--machine", machine_path(machine), "--cpu", cpu, "--disassembler", disassembler,
                      "--source", str(source), "--work", str(folder / "roundtrip")])
        detail = (result.stdout + result.stderr).strip().splitlines()
        checks.append(("round trip", "pass" if result.returncode == 0 else "FAIL",
                       f"{pathlib.Path(disassembler).name}: " + (detail[-1] if detail else "")))
    else:
        checks.append(("round trip", "not available", f"no independent disassembler for {cpu} here"))

    if cpu in REFERENCES and (assembler := tool(cache, REFERENCES[cpu][0], REFERENCES[cpu][1])):
        _, _, flags, compare_flags = REFERENCES[cpu]
        reference = folder / "reference.o"
        result = run([assembler, *flags, str(source), "-o", str(reference)])
        if result.returncode != 0:
            checks.append(("reference", "not available",
                           f"{pathlib.Path(assembler).name} rejected the source: {result.stderr.strip()[:300]}"))
        else:
            compared = run([sys.executable, "-I", str(ROOT / "tests" / "compiler" / "compare_elf.py"), str(reference),
                            str(objects[0]), *compare_flags])
            detail = (compared.stdout + compared.stderr).strip().splitlines()
            checks.append(("reference", "pass" if compared.returncode == 0 else "FAIL",
                           f"{pathlib.Path(assembler).name}: " + (detail[-1] if detail else "the objects match")))
    else:
        checks.append(("reference", "not available", f"no reference assembler for {cpu} here"))
    return source, cpu, checks


# ---------------------------------------------------------------- the user's boards

def board_path(board):
    if board.endswith(".json") or "/" in board:
        return pathlib.Path(board).resolve()
    return ROOT / "machines" / f"{board}.board.json"


def board_name(board):
    return board_path(board).name.removesuffix(".board.json")


def number(value):
    """A board or system file's number: 4096, "0x1000", "128M"."""
    if isinstance(value, int):
        return value
    scale = {"K": 1 << 10, "M": 1 << 20, "G": 1 << 30}.get(value[-1:], 1)
    return int(value[:-1] if scale > 1 else value, 0) * scale


def read_elf(path):
    """An ELF32 executable's sections, (name, address, offset, size, flags),
    its symbols by name, and its bytes."""
    data = path.read_bytes()
    order = "<" if data[5] == 1 else ">"
    shoff, = struct.unpack_from(order + "I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from(order + "HHH", data, 0x2E)
    headers = [struct.unpack_from(order + "IIIIIIIIII", data, shoff + index * shentsize) for index in range(shnum)]
    names = headers[shstrndx]

    def text(table, at):
        start = table[4] + at
        return data[start:data.index(b"\0", start)].decode()

    sections = [(text(names, header[0]), header[3], header[4], header[5], header[2]) for header in headers]
    symbols = {}
    for header in headers:
        if header[1] == 2:  # SHT_SYMTAB
            strings = headers[header[6]]
            for at in range(header[4], header[4] + header[5], 16):
                name, value = struct.unpack_from(order + "II", data, at)
                if name:
                    symbols[text(strings, name)] = value
    return sections, symbols, data


def word_at(sections, data, address):
    """The 4 bytes at `address` in a loaded section, or None if none holds it."""
    for _, start, offset, size, flags in sections:
        if flags & SHF_ALLOC and start <= address < start + size and offset:
            return data[offset + address - start:offset + address - start + 4]
    return None


def check_layout(elf, board, system):
    region = board["memory"][board["load"]]
    base, end = number(region["base"]), number(region["base"]) + number(region["size"])
    sections, symbols, data = read_elf(elf)
    outside = [name for name, start, _, size, flags in sections
               if flags & SHF_ALLOC and size and not (base <= start and start + size <= end)]
    if outside:
        return "FAIL", f"outside the load region {base:#x}-{end:#x}: {', '.join(outside)}"
    vectors = {name: kind["vector"] for name, kind in system["exceptions"].items()}
    fixed = all(not isinstance(vector, str) or vector.startswith("0x") or vector.isdigit()
                for vector in vectors.values())
    if fixed:
        reset = number(system["registers"]["PC"]["reset"])
        empty = [f"{name} {number(vector):#x}" for name, vector in [("reset", reset), *vectors.items()]
                 if word_at(sections, data, number(vector)) in (None, b"\0\0\0\0")]
        if empty:
            return "FAIL", f"no code at: {', '.join(empty)}"
        return "pass", f"every section in {base:#x}-{end:#x}; code at the reset address and {len(vectors)} vectors"
    # Reset is the board's where the system file leaves it (plan 0.3:E18.T64):
    # a region's base or an address; else the load region's base.
    reset = board.get("reset")
    start = number(board["memory"][reset]["base"]) if reset in board["memory"] else \
        number(reset) if reset is not None else base
    where = "the board's reset address" if reset is not None else "the load region's base"
    if symbols.get("_start") != start:
        return "FAIL", f"_start at {symbols.get('_start', 0):#x}, not {where} {start:#x}"
    return "pass", f"every section in {base:#x}-{end:#x}; _start at {where}"


def check_board(spec, ptasm, ptbsp, cache, work):
    board, _, linker_given = spec.partition(",")
    name = board_name(board)
    path = board_path(board)
    folder = work / f"board-{re.sub(r'[^\w.-]', '_', name)}"
    checks = []
    written = []
    for attempt in (1, 2):
        out = folder / f"ptbsp-{attempt}"
        result = run([ptbsp, "--board", str(path), "-o", str(out)])
        if result.returncode != 0:
            return name, [("ptbsp", "FAIL", result.stderr.strip()[:500])]
        written.append(out)
    differ = [file for file in BOARD_FILES
              if (written[0] / file).exists() != (written[1] / file).exists()
              or (written[0] / file).exists() and (written[0] / file).read_bytes() != (written[1] / file).read_bytes()]
    checks.append(("determinism", "FAIL" if differ else "pass",
                   f"differ: {', '.join(differ)}" if differ else f"two runs, {', '.join(BOARD_FILES)} byte for byte"))

    board_json = json.loads(path.read_text(encoding="utf-8"))
    cpu = board_json["machine"]
    system = json.loads((path.parent / f"{cpu}.system.json").read_text(encoding="utf-8"))
    program = ROOT / "tests" / "ptbsp" / "programs" / f"{cpu}-timer.asm"
    linkers = [(linker_given, [])] if linker_given else \
        [(found, flags) for key, named, flags in LINKERS.get(cpu, []) if (found := tool(cache, key, named))]
    if not (written[0] / "start.asm").exists() or not program.exists() or not linkers:
        reason = ("no start-up code for this processor" if not (written[0] / "start.asm").exists()
                  else f"no program of the kit's for {cpu}" if not program.exists() else f"no linker for {cpu} here")
        return name, [*checks, ("layout", "not available", reason), ("run", "not available", reason)]
    linker, flags = linkers[0]
    build = folder / "build"
    build.mkdir(parents=True, exist_ok=True)
    include = ["--include-dir", str(written[0])]
    for source, out in ((written[0] / "start.asm", build / "start.o"), (program, build / "main.o")):
        result = run([ptasm, str(source), "-m", str(path.parent / f"{cpu}.json"), *include, "-f", "elf", "-o",
                      str(out)])
        if result.returncode != 0:
            return name, [*checks, ("layout", "FAIL", f"assembling {source.name}: {result.stderr.strip()[:300]}")]
    elf = build / "program.elf"
    result = run([linker, *flags, "-T", str(written[0] / "link.ld"), str(build / "start.o"), str(build / "main.o"),
                  "-o", str(elf)])
    if result.returncode != 0:
        return name, [*checks, ("layout", "FAIL", f"{pathlib.Path(linker).name}: {result.stderr.strip()[:300]}")]
    verdict, detail = check_layout(elf, board_json, system)
    checks.append(("layout", verdict, f"{pathlib.Path(linker).name}: {detail}"))

    qemu = QEMU_BOARDS.get(name)
    emulator = tool(cache, qemu[0], qemu[1]) if qemu else None
    if not emulator:
        reason = "QEMU isn't found here" if qemu else "QEMU models only riscv-virt and or1k-virt"
        checks.append(("run", "not available", reason))
        return name, checks
    try:
        ran = subprocess.run([emulator, *qemu[2], "-nographic", "-monitor", "none", "-serial", "none",
                              "-device", f"loader,file={elf}"], capture_output=True, text=True, timeout=20,
                             check=False)
        verdict, detail = ("pass" if ran.returncode == 0 else "FAIL"), f"exit {ran.returncode}"
    except subprocess.TimeoutExpired:
        verdict, detail = "FAIL", "never stopped (20 s)"
    checks.append(("run", verdict, f"{pathlib.Path(emulator).name}, {program.name} from reset: {detail}"))
    return name, checks


# ---------------------------------------------------------------- the report

def cell(text):
    return text.replace("|", "\\|").replace("\n", " ")


def version_tuple(text):
    found = re.search(r"(\d+)\.(\d+)\.(\d+)", text or "")
    return tuple(int(part) for part in found.groups()) if found else None


def unresolved_defects(version):
    """The known defects (docs/KNOWN_DEFECTS.md's summary) that affect this
    version: in its "Affects" range, and not fixed in it."""
    path = ROOT / "docs" / "KNOWN_DEFECTS.md"
    if version is None or not path.exists():
        return None
    rows = []
    for line in path.read_text(encoding="utf-8").splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if len(cells) != 5 or not cells[0].startswith("KD-"):
            continue
        ident, kind, affects, fixed, title = cells
        bounds = [version_tuple(part) for part in affects.split("-")] if "-" in affects else [version_tuple(affects)] * 2
        if None not in bounds and bounds[0] <= version <= bounds[-1] and version_tuple(fixed) != version:
            rows.append((ident, kind, affects, fixed, title))
    return rows


INTEGRATOR = "`[integrator]`"
# Pre-filled from docs/qualification/TCL-ANALYSIS.md's use cases: the
# integrator adjusts them to its own use.
SAFETY_ROWS = [
    ("UC1: a shipped CPU, this kit run on every object", "a wrong encoding, relocation, datum, symbol or section (M1-M4)",
     "the item's software is wrong", "this kit's comparison with the reference assembler (RV32I, OR1K: GNU as; AMD64: "
     "llvm-mc), or its round trip (I386, MSP430)", "candidate for yes on M1-M4 with a reference assembler", "none",
     "candidate for TCL1"),
    ("UC2: a shipped CPU, without this kit", "as UC1", "as UC1", "the item's own tests on the target",
     INTEGRATOR, INTEGRATOR, "TCL2 or TCL3"),
    ("UC3: a custom CPU", "as UC1, and a machine file that describes the CPU wrongly (M5)", "as UC1",
     "the machine file's review and tests on the hardware or RTL (the safety manual, \"Custom CPUs\")",
     INTEGRATOR, INTEGRATOR, "usually TCL2 or TCL3"),
    ("UC4: reading the listing, `-I`, `--dump-forms` only", "a wrong listing or view", "none by itself (TI1)",
     "the review's own checks", "not needed for TI1", "none", "TCL1"),
    ("UC5: ptbsp's files in the item", "a wrong memory map, reset entry or vector, start-up, trap entry or device "
     "address (B1-B5); a board file that describes the board wrongly (B6)", "the item's software is wrong",
     "ptbsp's tests (REQ-20 to REQ-22); this kit's --board checks (determinism, layout, a run on QEMU for a "
     "shipped board); the item's own tests on the target from reset (AoU-16), the only measure for B6",
     INTEGRATOR, INTEGRATOR, INTEGRATOR),
]
SECURITY_ROWS = [
    ("A crafted source or machine file", "a crash, or a memory error that changes the output",
     "fuzzing of both inputs, sanitizers on every change, Valgrind at release", INTEGRATOR),
    ("A machine file or source from someone else", "`include` and `.include` read any file the user can",
     "treat others' files as code; run with no more access than the build needs", INTEGRATOR),
    ("The supply chain", "a dependency or release changed", "the SBOM, pinned versions, signed tags", INTEGRATOR),
]


def report(found, requirement_rows, programs, boards=()):
    version_line = found.get("ptasm", "")
    out = [
        "# Tool Verification Report: ptasm", "",
        "Shaped as Eclipse S-CORE's Tool Verification Report template (Apache-2.0). Written by",
        f"`scripts/validate.py` on {datetime.datetime.now(datetime.timezone.utc):%Y-%m-%d %H:%M} UTC; each "
        f"{INTEGRATOR} is the integrator's to fill in. ptasm is designed to support qualification as a software "
        "tool (ISO 26262-8 clause 11); it is not certified.", "",
        "| | |", "|---|---|",
        "| Tool | ptasm, an assembler for CPUs described by a machine file |",
        f"| Tool version | {cell(version_line)} |",
        f"| Report status | {INTEGRATOR}: draft, evaluated, qualified, released or rejected |",
        f"| Tool confidence level | {INTEGRATOR}: S-CORE's LOW or HIGH, or ISO 26262-8's TCL1 to TCL3; say which |",
        f"| Safety affected | {INTEGRATOR}: yes or no |",
        f"| Security affected | {INTEGRATOR}: yes or no |", "",
        "## Introduction", "",
        "- **Scope and purpose**: ptasm assembles source, written by hand or by a compiler, for a CPU a machine "
        "file describes; its output becomes the item's code, or its listing and views are read in a review "
        "(`docs/SAFETY_MANUAL.md`, \"Intended use\").",
        "- **Inputs**: the source and the files it `.include`s; the machine file and the files it includes; the "
        "command line.",
        "- **Outputs**: an ELF relocatable object, a flat binary, Intel HEX or Motorola S-records; a listing; "
        "messages on stderr; an exit status.",
        "- **Available information**: `docs/SAFETY_MANUAL.md` (the assumptions of use), `docs/SPEC.md`, "
        "`docs/KNOWN_DEFECTS.md`, `docs/qualification/` (the TCL analysis, the tools, the trace, the compliance "
        "map), defects reported as `SECURITY.md` says.", "",
        "## Installation and integration", "",
        f"- **Installation**: {INTEGRATOR}: where ptasm is installed, its safe configuration (the options the "
        "safety manual's AoU-6, -7 and -10 allow), who may change it.",
        f"- **Integration**: {INTEGRATOR}: the build that runs ptasm, recording each run's command line (AoU-14).",
        "- **Environment**: the versions this run found:", "",
        "| What | Version |", "|---|---|",
    ]
    out += [f"| {cell(key)} | {cell(value)} |" for key, value in found.items()]
    out += ["", "## Safety evaluation", "",
            "Pre-filled from `docs/qualification/TCL-ANALYSIS.md`; keep the use cases that apply. The overall "
            "confidence is the worst case's.", "",
            "| Use case | Malfunction | Impact on safety | Measures available | Detection sufficient | "
            "Further measures | Resulting confidence |", "|---|---|---|---|---|---|---|"]
    out += ["| " + " | ".join(row) + " |" for row in SAFETY_ROWS]
    out += ["", "## Security evaluation", "", "Pre-filled from `docs/qualification/CYBERSECURITY.md`.", "",
            "| Threat | Effect | Measures available | Resulting confidence |", "|---|---|---|---|"]
    out += ["| " + " | ".join(row) + " |" for row in SECURITY_ROWS]
    failed = failures(requirement_rows, programs, boards)
    out += ["", "## Result", "",
            f"{INTEGRATOR}: whether qualification is required, under ISO 26262-8 clause 11. This run's checks: "
            f"{'some FAILED (below)' if failed else 'nothing failed'}.", "",
            "## Tool qualification: validation of the software tool", ""]
    if requirement_rows is not None:
        counts = {}
        for _, verdict, _, _ in requirement_rows:
            counts[verdict] = counts.get(verdict, 0) + 1
        summary = ", ".join(f"{count} {verdict}" for verdict, count in sorted(counts.items()))
        out += ["### Requirements and tests", "", f"{len(requirement_rows)} requirements of `docs/SPEC.md`: {summary}.",
                "", "| ID | Result | Tests | Statement |", "|---|---|---|---|"]
        out += [f"| {ident} | {verdict} | {cell(', '.join(tests))} | {statement} |"  # trace.py escaped it
                for ident, verdict, tests, statement in requirement_rows]
        out += [""]
    if programs:
        out += ["### Your programs", "", "| Program | CPU | Check | Result | Detail |", "|---|---|---|---|---|"]
        for source, cpu, checks in programs:
            out += [f"| `{cell(source.name)}` | {cpu} | {name} | {verdict} | {cell(detail)} |"
                    for name, verdict, detail in checks]
        out += [""]
    if boards:
        out += ["### Your boards", "", "| Board | Check | Result | Detail |", "|---|---|---|---|"]
        for name, checks in boards:
            out += [f"| `{cell(name)}` | {check} | {verdict} | {cell(detail)} |" for check, verdict, detail in checks]
        out += [""]
    defects = unresolved_defects(version_tuple(version_line))
    out += ["### Unresolved tool bugs", ""]
    if defects is None:
        out += ["Not worked out: the version or `docs/KNOWN_DEFECTS.md` wasn't found."]
    elif not defects:
        out += [f"None known for this version (`docs/KNOWN_DEFECTS.md` lists every defect found in a release)."]
    else:
        out += ["From `docs/KNOWN_DEFECTS.md`, each with its workaround there:", "",
                "| ID | Kind | Affects | Fixed in | Defect |", "|---|---|---|---|---|"]
        out += ["| " + " | ".join(row) + " |" for row in defects]
    return "\n".join(out) + "\n"


def failures(requirement_rows, programs, boards):
    return any(verdict == "FAIL" for _, verdict, _, _ in requirement_rows or []) or \
        any(verdict == "FAIL" for _, _, checks in programs for _, verdict, _ in checks) or \
        any(verdict == "FAIL" for _, checks in boards for _, verdict, _ in checks)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--ptasm", required=True)
    parser.add_argument("--build")
    parser.add_argument("--results")
    parser.add_argument("--program", action="append", default=[])
    parser.add_argument("--ptbsp")
    parser.add_argument("--board", action="append", default=[])
    parser.add_argument("--work", default=None)
    parser.add_argument("--out", required=True)
    args = parser.parse_args()
    ptasm = str(pathlib.Path(args.ptasm).resolve())
    work = pathlib.Path(args.work or pathlib.Path(args.out).resolve().parent / "validate-work").resolve()
    work.mkdir(parents=True, exist_ok=True)
    cache = read_cache(args.build)

    requirement_rows = None
    if args.build or args.results:
        outcome = ctest_results(args.build, args.results, work)
        requirement_rows = requirement_results(load_trace(), outcome)
    programs = [check_program(spec, ptasm, cache, work) for spec in args.program]
    ptbsp = str(pathlib.Path(args.ptbsp or pathlib.Path(ptasm).parent / "ptbsp").resolve())
    boards = [check_board(spec, ptasm, ptbsp, cache, work) for spec in args.board]
    pathlib.Path(args.out).write_text(report(versions(ptasm, cache), requirement_rows, programs, boards),
                                      encoding="utf-8")

    failed = failures(requirement_rows, programs, boards)
    print(f"validate.py: {'FAILED' if failed else 'nothing failed'}; report in {args.out}")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()

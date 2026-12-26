#!/usr/bin/env python3
"""scripts/test-archive.py's own tests (plan 0.3:E21.T81): the parsing and the
comparison, on made-up input; the containers and the archive are not run."""

import importlib.util
import json
import pathlib
import subprocess
import sys

SCRIPT = pathlib.Path(__file__).resolve().parent.parent / "scripts" / "test-archive.py"
failures = []


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


spec = importlib.util.spec_from_file_location("test_archive", SCRIPT)
ta = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ta)

CACHE = "CMAKE_HOME_DIRECTORY:INTERNAL=/src/ptasm\nCMAKE_CACHEFILE_DIR:INTERNAL=/src/ptasm/build/test\nX:BOOL=ON\n"
expect("a cache value", ta.cache_value(CACHE, "CMAKE_HOME_DIRECTORY") == "/src/ptasm")
expect("a missing cache value", ta.cache_value(CACHE, "NOPE") is None)
expect("the build-machine paths", ta.build_paths(CACHE) == ["/src/ptasm", "/src/ptasm/build/test", "/home/"],
       str(ta.build_paths(CACHE)))

binary = b"\x00\x01libc.so.6\x00/usr/share/x\x00"
expect("a clean binary", ta.find_paths(binary, ["/src/ptasm", "/home/"]) == [])
dirty = binary + b"/src/ptasm/machines\x00 and /home/someone/x\x00"
expect("a binary with both paths", ta.find_paths(dirty, ["/src/ptasm", "/home/"]) == ["/src/ptasm", "/home/"],
       str(ta.find_paths(dirty, ["/src/ptasm", "/home/"])))

tests = {"tests": [
    {"name": "ptbsp-run-or1k", "command": ["/usr/bin/cmake", "-DPTASM=/b/ptasm", "-DPTBSP=/b/ptbsp",
                                            "-DWORK=/b/ptbsp-run-or1k", "-DQEMU=/q/qemu-system-or1k",
                                            "-DSTATUS=0", "-P", "/s/tests/ptbsp/run.cmake"]},
    {"name": "ptbsp-run-rv32i", "command": ["/usr/bin/cmake", "-DPTASM=/b/ptasm", "-DPTBSP=/b/ptbsp",
                                            "-DWORK=/b/w", "-DQEMU=/q/qemu-system-riscv32", "-P", "/s/r.cmake"]},
    {"name": "other-test", "command": ["x"]}]}
found = ta.ptbsp_run_commands(json.dumps(tests))
expect("only ptbsp-run tests", [name for name, _ in found] == ["ptbsp-run-or1k", "ptbsp-run-rv32i"], str(found))
name, command = found[0]
changed = ta.rewrite_command(command, "/a/bin/ptasm", "/a/bin/ptbsp", "/w/one", None)
expect("PTASM, PTBSP and WORK replaced",
       changed == ["/usr/bin/cmake", "-DPTASM=/a/bin/ptasm", "-DPTBSP=/a/bin/ptbsp", "-DWORK=/w/one",
                   "-DQEMU=/q/qemu-system-or1k", "-DSTATUS=0", "-P", "/s/tests/ptbsp/run.cmake"], str(changed))
changed = ta.rewrite_command(command, "/a/bin/ptasm", "/a/bin/ptbsp", "/w/one", "/other/qemu")
expect("QEMU replaced when given", "-DQEMU=/other/qemu" in changed, str(changed))
expect("no ptbsp-run tests", ta.ptbsp_run_commands(json.dumps({"tests": []})) == [])

LISTING = "installed: /x\n  SAP-1  SAP-1\n  my-cpu  scratch\n  RV32I  RV32I\nsource tree: /y\n"
expect("machine lines only", ta.machine_lines(LISTING) == "  SAP-1  SAP-1\n  my-cpu  scratch\n  RV32I  RV32I\n")
expect("machine lines of the named machines", ta.machine_lines(LISTING, {"SAP-1", "RV32I"}) == "  SAP-1  SAP-1\n  RV32I  RV32I\n")

import tempfile
with tempfile.TemporaryDirectory() as folder:
    machines = pathlib.Path(folder) / "share" / "ptasm" / "machines"
    machines.mkdir(parents=True)
    for name in ("SAP-1.json", "RV32I.json", "RV32I.start.asm"):
        (machines / name).write_text("{}")
    names = ta.installed_machine_names(pathlib.Path(folder))
    expect("the names an install holds", names == {"SAP-1", "RV32I"}, str(names))
    reference = ta.parse_report("list-machines 0 " + ta.sha256(ta.machine_lines(LISTING, names).encode()) + "\n")
    archive_lacks = ta.parse_report("list-machines 0 " + ta.sha256(ta.machine_lines(LISTING, {"SAP-1"}).encode()) + "\n")
    expect("a machine the archive lacks fails", ta.compare_reports(reference, archive_lacks) != [])

OUT = "SAP-1.elf 0 aaa\nSAP-1.bin 0 bbb\n"
expect("a report parses", ta.parse_report(OUT + "junk line\n") == {"SAP-1.elf": ("0", "aaa"), "SAP-1.bin": ("0", "bbb")})
expect("equal reports", ta.compare_reports(OUT and ta.parse_report(OUT), ta.parse_report(OUT)) == [])
bad = ta.compare_reports(ta.parse_report(OUT), ta.parse_report("SAP-1.elf 0 zzz\n"))
expect("a differing hash and a missing line", len(bad) == 2 and "SAP-1.elf" in bad[0] and "SAP-1.bin" in bad[1], str(bad))
expect("a failed run differs", ta.compare_reports({"v": ("0", "a")}, {"v": ("127", "a")}) != [])

expect("a pass line", ta.result_line([], "paths") == "PASS: paths")
expect("a fail line", ta.result_line(["x differs"], "paths") == "FAIL: paths: x differs")

result = subprocess.run([sys.executable, "-I", str(SCRIPT)], capture_output=True, text=True, check=False)
expect("a usage error exits 2", result.returncode == 2, str(result.returncode))
result = subprocess.run([sys.executable, "-I", str(SCRIPT), "/no/such.tar.gz", "--reference", "/no/such"],
                        capture_output=True, text=True, check=False)
expect("a missing archive exits 2", result.returncode == 2, str(result.returncode))

for failure in failures:
    print(failure)
sys.exit(1 if failures else 0)

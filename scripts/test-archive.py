#!/usr/bin/env python3
"""Tests the Linux archive as a user gets it (plan 0.3:E21.T81): unpacked on a
clean system, with nothing of the build machine.

Usage: test-archive.py ARCHIVE --reference BUILD_DIR [--image IMAGE ...] [--qemu PATH]

Prints one line per check, `PASS: <check>` or `FAIL: <check>: <what>`, then the
digest of each container image. Exits 0 when every check passes, 1 on any
difference, 2 on a usage error.

Checks:
  paths       no build-machine path in the three binaries: /home/, and the
              reference's configured source and build directories;
  <image>     in a clean container (the archive the only mount, read-only):
              ptasm --version and --list-machines, each installed example to
              each output format, ptbsp --help and ptsim --help; each result
              equals what the reference build's own tools make from the same files;
  ptbsp-run-* the reference's ptbsp-run tests, on the archive's ptasm and ptbsp,
              with a cleared environment (QEMU and the cross linkers are the host's).
"""

import argparse
import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys
import tarfile
import tempfile

DEFAULT_IMAGES = ["almalinux:8", "ubuntu:22.04", "ubuntu:24.04"]
FORMATS = ["elf", "bin", "hex", "srec"]
TOOLS = ["ptasm", "ptbsp", "ptsim"]
# Run in the container, from the unpacked archive's bin/. Each line it prints is
# `<label> <exit status> <sha256 of the output>`; the same labels are made on the host.
CONTAINER_SCRIPT = r"""
set -u
mkdir /tmp/x && tar -xzf /archive.tar.gz -C /tmp/x && cd /tmp/x/*/bin || { echo "unpack 1 -"; exit 0; }
hash() { sha256sum | cut -d' ' -f1; }
out=$(./ptasm --version 2>&1); echo "version $? $(printf '%s\n' "$out" | hash)"
out=$(./ptasm --list-machines 2>&1); rc=$?
echo "list-machines $rc $(printf '%s\n' "$out" | grep '^  ' | hash)"
for tool in ptbsp ptsim; do
    out=$(./$tool --help 2>&1); echo "$tool-help $? $(printf '%s\n' "$out" | hash)"
done
mkdir /tmp/w && cd /tmp/w
for src in ../x/*/share/ptasm/examples/*.asm; do
    name=$(basename "$src" .asm); cp "$src" .
    for fmt in @FORMATS@; do
        /tmp/x/*/bin/ptasm "$name.asm" -m "$name" -f "$fmt" -o "$name.$fmt" >/dev/null 2>&1; rc=$?
        echo "$name.$fmt $rc $( [ -f "$name.$fmt" ] && hash < "$name.$fmt" || echo - )"
        rm -f "$name.$fmt"
    done
    /tmp/x/*/bin/ptasm "$name.asm" -m "$name" -f bin -o "$name.bin" -l "$name.lst" >/dev/null 2>&1; rc=$?
    echo "$name.lst $rc $( [ -f "$name.lst" ] && hash < "$name.lst" || echo - )"
done
""".replace("@FORMATS@", " ".join(FORMATS))


def cache_value(text, key):
    """The value of `key` in a CMakeCache.txt, or None."""
    match = re.search(rf"^{re.escape(key)}:[A-Z]+=(.*)$", text, re.MULTILINE)
    return match.group(1) if match else None


def build_paths(cache_text):
    """The strings a released binary must not hold: the build machine's own."""
    paths = [cache_value(cache_text, key) for key in ("CMAKE_HOME_DIRECTORY", "CMAKE_CACHEFILE_DIR")]
    return [path for path in paths if path] + ["/home/"]


def find_paths(data, paths):
    return [path for path in paths if path.encode() in data]


def ptbsp_run_commands(ctest_json):
    """(name, command) of each ptbsp-run test in `ctest --show-only=json-v1`."""
    return [(test["name"], test["command"]) for test in json.loads(ctest_json)["tests"]
            if test["name"].startswith("ptbsp-run-")]


def rewrite_command(command, ptasm, ptbsp, work, qemu):
    """A test's command on the archive's tools, in its own work folder."""
    values = {"-DPTASM=": ptasm, "-DPTBSP=": ptbsp, "-DWORK=": work}
    if qemu:
        values["-DQEMU="] = qemu
    result = []
    for argument in command:
        for prefix, value in values.items():
            if argument.startswith(prefix):
                argument = prefix + value
        result.append(argument)
    return result


def machine_lines(text, names=None):
    """--list-machines' machine lines, without the lines that name folders; only
    those of `names`, when given (a development build also lists its source tree's)."""
    return "".join(line + "\n" for line in text.splitlines()
                   if line.startswith("  ") and (names is None or line.split()[0] in names))


def installed_machine_names(prefix):
    """The machine files an install under `prefix` holds."""
    return {path.stem for path in (prefix / "share" / "ptasm" / "machines").glob("*.json")}


def parse_report(text):
    report = {}
    for line in text.splitlines():
        parts = line.split(" ")
        if len(parts) == 3:
            report[parts[0]] = (parts[1], parts[2])
    return report


def compare_reports(expected, got):
    problems = []
    for label, value in expected.items():
        if label not in got:
            problems.append(f"{label}: no result")
        elif got[label] != value:
            problems.append(f"{label}: exit {got[label][0]}, {got[label][1][:12]}; "
                            f"the reference: exit {value[0]}, {value[1][:12]}")
    return problems


def result_line(problems, name):
    return f"PASS: {name}" if not problems else f"FAIL: {name}: {'; '.join(problems)}"


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def run_text(command, **kwargs):
    done = subprocess.run(command, capture_output=True, check=False, **kwargs)
    return done.returncode, (done.stdout + done.stderr).decode("utf-8", "replace")


def tool_report(label, command, cwd, names=None):
    code, out = run_text(command, cwd=cwd)
    if label == "list-machines":
        out = machine_lines(out, names)
    return label, (str(code), sha256(out.encode()))


def reference_report(reference, names, examples, work):
    """The same labels as the container's, from the reference build's tools."""
    report = {}
    build = pathlib.Path(reference)
    for label, args in [("version", ["./ptasm", "--version"]),
                        ("list-machines", ["./ptasm", "--list-machines"]),
                        ("ptbsp-help", ["./ptbsp", "--help"]),
                        ("ptsim-help", ["./ptsim", "--help"])]:
        name, value = tool_report(label, args, build, names)
        report[name] = value
    ptasm = str((build / "ptasm").resolve())
    for source in sorted(examples.glob("*.asm")):
        name = source.stem
        (work / source.name).write_bytes(source.read_bytes())
        for fmt in FORMATS:
            output = work / f"{name}.{fmt}"
            code, _ = run_text([ptasm, source.name, "-m", name, "-f", fmt, "-o", output.name], cwd=work)
            report[f"{name}.{fmt}"] = (str(code), sha256(output.read_bytes()) if output.is_file() else "-")
            output.unlink(missing_ok=True)
        listing = work / f"{name}.lst"
        code, _ = run_text([ptasm, source.name, "-m", name, "-f", "bin", "-o", f"{name}.bin",
                            "-l", listing.name], cwd=work)
        report[f"{name}.lst"] = (str(code), sha256(listing.read_bytes()) if listing.is_file() else "-")
    return report


def image_digest(image):
    code, out = run_text(["docker", "image", "inspect", "--format", "{{index .RepoDigests 0}}", image])
    return out.strip() if code == 0 else "unknown"


def container_report(archive, image):
    code, out = run_text(["docker", "run", "--rm", "--cpus", "2", "--memory", "2g", "--network", "none",
                          "--mount", f"type=bind,source={archive},target=/archive.tar.gz,readonly",
                          image, "sh", "-c", CONTAINER_SCRIPT])
    return code, out


def main():
    parser = argparse.ArgumentParser(description="Tests the Linux archive, unpacked on a clean system.")
    parser.add_argument("archive", type=pathlib.Path)
    parser.add_argument("--reference", type=pathlib.Path, required=True,
                        help="the export's own `test` build folder")
    parser.add_argument("--image", action="append", help=f"a container image (default: {', '.join(DEFAULT_IMAGES)})")
    parser.add_argument("--qemu", help="QEMU for the ptbsp-run programs, in place of the tests' own")
    args = parser.parse_args()
    archive = args.archive.resolve()
    reference = args.reference.resolve()
    if not archive.is_file() or not (reference / "CMakeCache.txt").is_file():
        print("test-archive: the archive or the reference build folder is missing", file=sys.stderr)
        return 2
    images = args.image or DEFAULT_IMAGES
    failed = False

    def report(problems, name):
        nonlocal failed
        failed = failed or bool(problems)
        print(result_line(problems, name), flush=True)

    with tempfile.TemporaryDirectory(prefix="test-archive-") as folder:
        root = pathlib.Path(folder)
        (root / "unpacked").mkdir()
        with tarfile.open(archive) as tar:
            tar.extractall(root / "unpacked", filter="data")
        top = next((root / "unpacked").iterdir())
        bin_dir = top / "bin"

        forbidden = build_paths((reference / "CMakeCache.txt").read_text(encoding="utf-8"))
        problems = [f"{tool} holds {path}" for tool in TOOLS
                    for path in find_paths((bin_dir / tool).read_bytes(), forbidden)]
        report(problems, "paths")

        (root / "ref").mkdir()
        # The machines the reference installs, by CMake's own rules: the archive must list all of them.
        code, out = run_text(["cmake", "--install", str(reference), "--component", "ptasm",
                              "--prefix", str(root / "install")])
        if code != 0:
            print(f"test-archive: cannot install the reference build: {out.strip()}", file=sys.stderr)
            return 2
        names = installed_machine_names(root / "install")
        expected = reference_report(reference, names, top / "share" / "ptasm" / "examples", root / "ref")
        for image in images:
            code, out = run_text(["docker", "pull", "--quiet", image])
            if code != 0:
                report([f"cannot pull: {out.strip()}"], image)
                continue
            code, out = container_report(archive, image)
            report(compare_reports(expected, parse_report(out)) + ([] if code == 0 else [f"docker exit {code}"]),
                   image)

        code, listing = run_text(["ctest", "--test-dir", str(reference), "-N", "--show-only=json-v1",
                                  "-R", "^ptbsp-run-"])
        commands = ptbsp_run_commands(listing) if code == 0 else []
        if not commands:
            report(["the reference build lists no ptbsp-run test (QEMU not found?)"], "ptbsp-run")
        env = {"PATH": f"{bin_dir}:/usr/bin:/bin"}
        for name, command in commands:
            work = root / "run" / name
            rewritten = rewrite_command(command, str(bin_dir / "ptasm"), str(bin_dir / "ptbsp"), str(work), args.qemu)
            code, out = run_text(rewritten, env=env, cwd=root)
            report([] if code == 0 else [f"exit {code}: {out.strip()[-300:]}"], name)

    for image in images:
        print(f"image {image}: {image_digest(image)}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""scripts/register_qemu.py's and register_renode.py's refusal to write over
files ptsim didn't make (plan 0.3:E19.T109), on made-up source trees; nothing
is built."""

import importlib.util
import pathlib
import sys
import tempfile

SCRIPTS = pathlib.Path(__file__).resolve().parent.parent / "scripts"
OURS = "# The decoder for X.json, written by ptsim; don't edit it.\n"
failures = []


def expect(name, condition, detail=""):
    if not condition:
        failures.append(f"{name}: {detail}")


def load(name):
    spec = importlib.util.spec_from_file_location(name, SCRIPTS / (name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def write(root, files):
    for name, text in files.items():
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")


def contents(root):
    return {str(path.relative_to(root)): path.read_text(encoding="utf-8")
            for path in sorted(root.rglob("*")) if path.is_file()}


def refused(module, action):
    try:
        action()
    except module.Changed as problem:
        return str(problem)
    return ""


def check_renode(root):
    renode = load("register_renode")
    made, arch = root / "made", root / "tlib" / "arch"
    write(made, {"insns.decode": OURS, "cpu.h": "/* written by ptsim */\n", "Riscv.cs": "class"})
    write(arch, {"riscv/cpu.h": "Renode's own\n", "riscv/fpu_helper.c": "Renode's own\n"})
    before = contents(arch)
    said = refused(renode, lambda: renode.copy_folder(str(made), str(arch / "riscv")))
    expect("tlib's own CPU is refused", "riscv" in said and "ptsim" in said, repr(said))
    expect("tlib's own CPU is unchanged", contents(arch) == before, contents(arch))
    renode.copy_folder(str(made), str(arch / "riscva"))
    write(arch, {"riscva/stale.c": "/* written by ptsim */\n"})
    said = refused(renode, lambda: renode.copy_folder(str(made), str(arch / "riscva")))
    expect("a second run is allowed", said == "", said)
    # The translator says how many widths: an earlier run's insns16.decode may be left.
    write(made, {"insns16.decode": OURS, "translate.c": "    if (!decode(ctx, insn)) {\n"})
    expect("a one-width target beside a stale insns16.decode", not renode.two_widths(str(made)))
    write(made, {"translate.c": "decode_insn32(ctx, insn) : decode_insn16(ctx, insn)\n"})
    expect("a two-width target", renode.two_widths(str(made)))
    expect("a second run removes a stale file", not (arch / "riscva" / "stale.c").exists())

    # tlib's riscv64 is in arch/riscv: only the list and the library name it.
    source, installed = root / "source", root / "renode"
    listed = "set_property (CACHE TARGET_ARCH PROPERTY STRINGS arm riscv riscv64)\n"
    write(source / renode.CORES / "tlib", {"CMakeLists.txt": listed, "arch/riscv/cpu.h": "Renode's own\n"})
    write(installed / renode.PLATFORM_LIB, {"translate-riscv64-le.so": "Renode's own", "translate-old-le.so": "old"})
    write(root, {"built.so": "new"})
    built = []
    renode.decode = lambda *_: None
    renode.build = lambda _cores, name, _jobs: built.append(name) or str(root / "built.so")

    def register(name):
        return refused(renode, lambda: renode.main([str(source), str(made), name, str(installed)]))

    before = contents(source), contents(installed)
    for name in ("riscv64", "old"):
        said = register(name)
        expect(f"Renode's own '{name}' is refused", name in said and "ptsim" in said, repr(said))
    expect("Renode's own: nothing is written", (contents(source), contents(installed)) == before and not built, built)
    write(root, {"translate-mine-le.so": "new"})
    renode.build = lambda *_: str(root / "translate-mine-le.so")
    expect("a new Renode target is registered",
           register("mine") == "" and (installed / renode.PLATFORM_LIB / "translate-mine-le.so").exists())
    expect("a second Renode run is allowed", register("mine") == "")


def check_qemu(root):
    qemu_script = load("register_qemu")
    made, qemu = root / "made", root / "qemu"
    write(made, {"insns.decode": OURS, "cpu.h": "/* written by ptsim */\n", "configs/target.mak": "x\n",
                 "configs/devices.mak": "x\n", "board/Kconfig": OURS})
    write(qemu, {"target/riscv/cpu.h": "QEMU's own\n", "target/or1k/cpu.h": "QEMU's own\n",
                 "hw/usb/core.c": "QEMU's own\n", "target/meson.build": "subdir('or1k')\n",
                 "target/Kconfig": "source or1k/Kconfig\n", "hw/meson.build": "subdir('or1k')\n",
                 "hw/Kconfig": "source or1k/Kconfig\n",
                 "configs/targets/riscv64-softmmu.mak": "QEMU's own\n",
                 "configs/devices/x86_64-softmmu/default.mak": "QEMU's own\n",
                 "configs/targets/sparc32plus-linux-user.mak": "QEMU's own\n",
                 "gdbstub/gdb-xml/power-core.xml": "QEMU's own\n",
                 "include/exec/poison.h": "#pragma GCC poison TARGET_OR1K\n",
                 "qapi/machine.json": "  'data' : [ 'arm', 'ppc64',\n             'or1k', 'x'] }\n"})
    before = contents(qemu)

    def register(name):
        for old in (made / "gdb-xml").glob("*"):
            old.unlink()
        write(made, {f"gdb-xml/{name}-core.xml": "x\n"})
        return refused(qemu_script, lambda: qemu_script.register(str(qemu), str(made), name, "or1k", "or1k", "OR1K"))

    # "usb" is no target, but it is a folder of QEMU's devices, where a board
    # goes. The rest have no folder of their name: QEMU's riscv64 is in
    # target/riscv, and its other files name it. "power" is only a description's.
    for name in ("riscv", "usb", "riscv64", "x86_64", "sparc32plus", "ppc64", "power"):
        said = register(name)
        expect(f"QEMU's own '{name}' is refused", name in said and "ptsim" in said, repr(said))
        expect(f"QEMU's own '{name}': nothing is written", contents(qemu) == before,
               sorted({name for name, _ in set(contents(qemu).items()) ^ set(before.items())}))
    expect("a new target is registered", register("mine") == "" and (qemu / "target/mine/cpu.h").exists())
    after = contents(qemu)
    expect("a second run changes nothing", register("mine") == "" and contents(qemu) == after)


for check in (check_renode, check_qemu):
    with tempfile.TemporaryDirectory() as folder:
        check(pathlib.Path(folder))
if failures:
    print("\n".join(failures), file=sys.stderr)
    sys.exit(1)

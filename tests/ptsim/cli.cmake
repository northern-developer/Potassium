# Runs ptsim's command line (plan 0.3:E18.T57). Expects PTSIM, WORK,
# MACHINES (the source tree's machines/) and GOLDEN (tests/ptsim/golden)
# to be set with -D.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(ptsim expect)
    execute_process(COMMAND "${PTSIM}" ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL expect)
        message(FATAL_ERROR "ptsim ${ARGN}: exit ${result}, expected ${expect}:\n${out}${err}")
    endif()
    set(out "${out}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
endfunction()

function(has text in what)
    string(FIND "${in}" "${text}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${what}: no '${text}' in:\n${in}")
    endif()
endfunction()

# SPEC-SIM-2: the version and the usage; a subcommand and -m and -o are
# required.
ptsim(0 --version)
has("ptsim " "${out}" "ptsim --version")
ptsim(0 qemu --help)
has("--machine" "${out}" "ptsim qemu --help")
ptsim(106)
ptsim(1 qemu -o "${WORK}/none")
has("qemu: -m or --board names the machine file" "${err}" "ptsim qemu with neither")
ptsim(106 qemu -m OR1K)

# SPEC-SIM-1: a machine file by bare name and by path; the folder is made.
ptsim(0 qemu -m OR1K -o "${WORK}/or1k")
if(NOT EXISTS "${WORK}/or1k/insns.decode")
    message(FATAL_ERROR "ptsim qemu -m OR1K: no insns.decode")
endif()
ptsim(0 qemu -m "${MACHINES}/OR1K.json" -o "${WORK}/or1k-path")

# SPEC-SIM-1: a board whose machine is -m's, and one whose isn't; a board
# alone gives its machine (plan 0.3:E18.T62's N7), the same target.
ptsim(0 qemu -m OR1K --board or1k-virt -o "${WORK}/or1k-board")
ptsim(0 qemu --board or1k-virt -o "${WORK}/or1k-board-only")
file(GLOB_RECURSE with_m RELATIVE "${WORK}/or1k-board" "${WORK}/or1k-board/*")
foreach(name IN LISTS with_m)
    file(READ "${WORK}/or1k-board/${name}" one)
    file(READ "${WORK}/or1k-board-only/${name}" other)
    if(NOT one STREQUAL other)
        message(FATAL_ERROR "ptsim qemu --board or1k-virt: ${name} differs from the run with -m OR1K")
    endif()
endforeach()
ptsim(1 qemu --board or1k-virt --model x -o "${WORK}/model")
has("qemu: --model applies to -m's machine file" "${err}" "ptsim qemu --board --model")
ptsim(1 qemu -m RV32I --board or1k-virt -o "${WORK}/mismatch")
has("the board's machine is" "${err}" "ptsim qemu -m RV32I --board or1k-virt")
# SPEC-SIM-1: --diagnostics-format and --fatal-warnings, as ptasm's.
ptsim(1 qemu -m RV32I --board or1k-virt -o "${WORK}/mismatch" --diagnostics-format json --fatal-warnings)
has("\"severity\":\"error\"" "${err}" "ptsim --diagnostics-format json")
if(EXISTS "${WORK}/mismatch/insns.decode")
    message(FATAL_ERROR "ptsim wrote insns.decode for a board of another processor")
endif()

# SPEC-SIM-3, SPEC-SIM-4, SPEC-SIM-5, SPEC-SIM-6, SPEC-SIM-9, SPEC-SIM-10,
# SPEC-SIM-11, SPEC-SIM-12, SPEC-SIM-14, SPEC-SIM-15, SPEC-SIM-16,
# SPEC-SIM-17, SPEC-SIM-18, SPEC-SIM-19, SPEC-SIM-20, SPEC-SIM-21,
# SPEC-SIM-22: the
# target's folder, with the or1k-virt board and OR1K's system file, as
# recorded, file by file (regenerate with the real
# ptsim: `ptsim qemu -m OR1K --board or1k-virt -o tests/ptsim/golden/or1ka`).
file(GLOB_RECURSE expected_files RELATIVE "${GOLDEN}/or1ka" "${GOLDEN}/or1ka/*")
file(GLOB_RECURSE written_files RELATIVE "${WORK}/or1k-board" "${WORK}/or1k-board/*")
list(SORT expected_files)
list(SORT written_files)
if(NOT written_files STREQUAL expected_files)
    message(FATAL_ERROR "ptsim qemu -m OR1K --board or1k-virt wrote ${written_files}; ${GOLDEN}/or1ka holds ${expected_files}")
endif()
foreach(name IN LISTS expected_files)
    file(READ "${WORK}/or1k-board/${name}" written)
    file(READ "${GOLDEN}/or1ka/${name}" expected)
    if(NOT written STREQUAL expected)
        message(FATAL_ERROR "ptsim qemu -m OR1K --board or1k-virt: ${name} differs from ${GOLDEN}/or1ka/${name}:\n${written}")
    endif()
    if(name MATCHES "^board/")
        if(EXISTS "${WORK}/or1k/${name}")
            message(FATAL_ERROR "ptsim qemu -m OR1K, with no board, wrote ${name}")
        endif()
        continue()
    endif()
    foreach(run or1k or1k-path)
        file(READ "${WORK}/${run}/${name}" written)
        if(NOT written STREQUAL expected)
            message(FATAL_ERROR "ptsim qemu -m OR1K (${run}): ${name} differs from the run with the board")
        endif()
    endforeach()
endforeach()

# ptsim renode (plan 0.3:E19.T25): the usage, and tlib's target for RV32I
# as recorded, file by file (regenerate with the real ptsim: `ptsim renode
# -m RV32I --name riscva -o tests/ptsim/golden/renode`).
ptsim(0 renode --help)
has("--name" "${out}" "ptsim renode --help")
ptsim(106 renode -o "${WORK}/none")
ptsim(0 renode -m RV32I --name riscva -o "${WORK}/riscva-tlib")
file(GLOB_RECURSE expected_files RELATIVE "${GOLDEN}/renode" "${GOLDEN}/renode/*")
file(GLOB_RECURSE written_files RELATIVE "${WORK}/riscva-tlib" "${WORK}/riscva-tlib/*")
list(SORT expected_files)
list(SORT written_files)
if(NOT written_files STREQUAL expected_files)
    message(FATAL_ERROR "ptsim renode -m RV32I wrote ${written_files}; ${GOLDEN}/renode holds ${expected_files}")
endif()
foreach(name IN LISTS expected_files)
    file(READ "${WORK}/riscva-tlib/${name}" written)
    file(READ "${GOLDEN}/renode/${name}" expected)
    if(NOT written STREQUAL expected)
        message(FATAL_ERROR "ptsim renode -m RV32I --name riscva: ${name} differs from ${GOLDEN}/renode/${name}:\n${written}")
    endif()
endforeach()
ptsim(0 renode -m RV32I -o "${WORK}/rv32ia-tlib")
if(NOT EXISTS "${WORK}/rv32ia-tlib/translate.c")
    message(FATAL_ERROR "ptsim renode -m RV32I: no translate.c")
endif()
# A delay slot isn't written for tlib yet: nothing is written.
ptsim(1 renode -m OR1K -o "${WORK}/or1k-tlib")
has("delay slot" "${err}" "ptsim renode -m OR1K")

# SPEC-SYS-7: with -m naming the board's machine, the model is still the
# board's (virt: M and C, two decoders), unless --model gives another.
ptsim(0 qemu -m RV32I --board riscv-virt --name same -o "${WORK}/model-m")
ptsim(0 qemu --board riscv-virt --name same -o "${WORK}/model-board")
file(GLOB_RECURSE with_m RELATIVE "${WORK}/model-m" "${WORK}/model-m/*")
file(GLOB_RECURSE board_only RELATIVE "${WORK}/model-board" "${WORK}/model-board/*")
if(NOT with_m STREQUAL board_only OR NOT "insns16.decode" IN_LIST with_m)
    message(FATAL_ERROR "ptsim qemu -m RV32I --board riscv-virt wrote ${with_m}; without -m, ${board_only}")
endif()
foreach(name IN LISTS with_m)
    file(READ "${WORK}/model-m/${name}" one)
    file(READ "${WORK}/model-board/${name}" other)
    if(NOT one STREQUAL other)
        message(FATAL_ERROR "ptsim qemu --board riscv-virt: ${name} differs from the run with -m RV32I")
    endif()
endforeach()
ptsim(0 qemu -m RV32I --model bare-metal --board riscv-virt -o "${WORK}/model-given")
if(EXISTS "${WORK}/model-given/insns16.decode")
    message(FATAL_ERROR "ptsim qemu --model bare-metal --board riscv-virt: the board's model was applied")
endif()
# SPEC-SIM-19, SPEC-SIM-21: the board's reset address (plan 0.3:E18.T64), for
# a CPU whose system file gives none: a property of the CPU the board sets.
ptsim(0 qemu -m RV32I --board riscv-virt -o "${WORK}/riscv32a")
file(READ "${WORK}/riscv32a/cpu.c" written)
has("env->pc = env->reset_pc;" "${written}" "riscv32a's reset")
has("DEFINE_PROP_UINT32(\"reset-pc\"" "${written}" "riscv32a's reset-pc property")
file(READ "${WORK}/riscv32a/board/riscv-virt.c" written)
has("qdev_prop_set_uint32(DEVICE(cpu), \"reset-pc\", 0x80000000)" "${written}" "riscv-virt's reset address")
file(READ "${GOLDEN}/or1ka/cpu.c" written)
string(FIND "${written}" "reset-pc" at)
if(NOT at EQUAL -1)
    message(FATAL_ERROR "or1ka has a reset-pc property, though OR1K's system file gives the reset vector")
endif()

# SPEC-SIM-19: a device of a type ptsim has no QEMU model for (one added to
# a copy of the catalogue: ptsim models each of its own); nothing is written.
file(MAKE_DIRECTORY "${WORK}/clint")
foreach(file OR1K.json OR1K.system.json)
    file(COPY "${MACHINES}/${file}" DESTINATION "${WORK}/clint")
endforeach()
file(READ "${MACHINES}/devices.json" catalogue)
string(REPLACE [=["sifive_test": {]=]
               [=["gpio": { "compatible": "example,gpio0", "size": 4, "registers": { "data": { "offset": 0, "bits": 32, "access": "rw" } } },
    "sifive_test": {]=] catalogue "${catalogue}")
file(WRITE "${WORK}/clint/devices.json" "${catalogue}")
file(WRITE "${WORK}/clint/clint.board.json" [=[{
  "kind": "board",
  "schemaVersion": 2,
  "machine": "OR1K",
  "memory": { "ram": { "base": "0x0", "size": "1M", "kind": "ram" } },
  "devices": { "pins": { "type": "gpio", "base": "0x2000000" } }
}]=])
ptsim(1 qemu -m "${WORK}/clint/OR1K.json" --board "${WORK}/clint/clint.board.json" -o "${WORK}/clint-out")
has("clint.board.json: error: board 'clint' device 'pins': ptsim has no QEMU model for type 'gpio'" "${err}"
    "ptsim on a gpio, at the board")
if(EXISTS "${WORK}/clint-out")
    message(FATAL_ERROR "ptsim wrote a target for a board it has no model of")
endif()

# SPEC-SIM-2: a problem with a system file's entry is reported at that file.
file(MAKE_DIRECTORY "${WORK}/effect")
file(COPY "${MACHINES}/RV32I.json" DESTINATION "${WORK}/effect")
file(READ "${MACHINES}/RV32I.system.json" system)
string(REPLACE [=["effects": ["modeChange", "interruptRecheck", "warl"],]=]
               [=["effects": ["modeChange", "interruptRecheck", "warl", "powerDown"],]=] system "${system}")
file(WRITE "${WORK}/effect/RV32I.system.json" "${system}")
ptsim(1 qemu -m "${WORK}/effect/RV32I.json" -o "${WORK}/effect-out")
has("RV32I.system.json: error: register 'mstatus': ptsim doesn't write the effect 'powerDown' yet" "${err}"
    "an effect ptsim doesn't write, at the system file")

# SPEC-SIM-9: --name names the target, and its C names follow.
ptsim(0 qemu -m OR1K --name custom -o "${WORK}/custom")
file(READ "${WORK}/custom/cpu-qom.h" written)
has("\"custom-cpu\"" "${written}" "ptsim qemu --name custom: cpu-qom.h")
has("CUSTOMCPU" "${written}" "ptsim qemu --name custom: cpu-qom.h")
file(READ "${WORK}/custom/meson.build" written)
has("target_arch += {'custom':" "${written}" "ptsim qemu --name custom: meson.build")

# SPEC-SIM-13: an instruction whose semantics ptsim doesn't translate yet;
# nothing is written.
file(WRITE "${WORK}/halts.json" [=[{
  "cpuName": "HALTS",
  "description": { "regCount": 2, "regBits": 32, "addressBits": 32, "byteOrder": "little" },
  "fields": { "op": { "build": "set", "bits": 32, "lsb": 0 } },
  "instructions": {
    "HLT": { "forms": { "": { "size": 4, "fields": ["op"], "set": { "op": "0x1" }, "sem": "halt()" } } }
  }
}]=])
ptsim(1 qemu -m "${WORK}/halts.json" -o "${WORK}/halts")
has("instruction 'HLT' form '': ptsim can't translate 'halt' yet" "${err}" "ptsim on halt()")
if(EXISTS "${WORK}/halts/translate.c")
    message(FATAL_ERROR "ptsim wrote translate.c for semantics it can't translate")
endif()

# SPEC-SIM-16: with no system file, an exception stops the CPU.
file(WRITE "${WORK}/traps.json" [=[{
  "cpuName": "TRAPS",
  "description": { "regCount": 2, "regBits": 32, "addressBits": 32, "byteOrder": "little" },
  "fields": { "op": { "build": "set", "bits": 32, "lsb": 0 } },
  "instructions": {
    "STOP": { "forms": { "": { "size": 4, "fields": ["op"], "set": { "op": "0x1" }, "sem": "trap(stop)" } } }
  }
}]=])
ptsim(0 qemu -m "${WORK}/traps.json" -o "${WORK}/traps")
file(READ "${WORK}/traps/helper.c" helper)
has("An exception stops the CPU: there is no system file to take it by." "${helper}" "helper.c with no system file")
file(READ "${WORK}/traps/cpu.h" state)
has("TRAPSA_EXCP_DECODE,\n    TRAPSA_EXCP_STOP," "${state}" "cpu.h's exceptions with no system file")

# SPEC-SIM-20: an exception whose vector is in a register jumps to the
# register's value, read when it is taken.
file(MAKE_DIRECTORY "${WORK}/vector")
file(COPY "${MACHINES}/OR1K.json" DESTINATION "${WORK}/vector")
file(READ "${MACHINES}/OR1K.system.json" system)
string(REPLACE [["vector": "0xC00"]] [["vector": "EPCR"]] system "${system}")
file(WRITE "${WORK}/vector/OR1K.system.json" "${system}")
ptsim(0 qemu -m "${WORK}/vector/OR1K.json" -o "${WORK}/vector-out")
file(READ "${WORK}/vector-out/cpu.c" taken)
has("case OR1KA_EXCP_SYSCALL:\n        vector = env->reg_EPCR & 0xffffffffu;" "${taken}"
    "cpu.c's vector read from a register")

# SPEC-SIM-7: a form written as bytes has no reserved bits to decode by;
# nothing is written.
file(WRITE "${WORK}/bytes.json" [=[{
  "cpuName": "BYTES",
  "description": { "regCount": 1, "addressBits": 16, "byteOrder": "little" },
  "fields": { "op": { "build": "set", "bits": 16, "lsb": 0 } },
  "instructions": {
    "NOP": { "forms": { "": { "bytes": "0x00 0x00" } } },
    "HLT": { "forms": { "": { "size": 2, "fields": ["op"], "set": { "op": "0x0001" } } } }
  }
}]=])
ptsim(1 qemu -m "${WORK}/bytes.json" -o "${WORK}/bytes")
has("written as bytes" "${err}" "ptsim on a bytes form")
if(EXISTS "${WORK}/bytes/insns.decode")
    message(FATAL_ERROR "ptsim wrote insns.decode for a machine file it can't decode")
endif()

# SPEC-SIM-7: a "nonzero" field's 0 is refused by the instruction's
# translation, so the decoder calls the word illegal (plan 0.3:E20.T96).
file(WRITE "${WORK}/nonzero.json" [=[{
  "cpuName": "NONZERO",
  "description": { "regCount": 2, "regBits": 32, "addressBits": 32, "byteOrder": "little" },
  "fields": { "op": { "build": "set", "bits": 24, "lsb": 8 }, "n": { "build": "imm", "bits": 8, "lsb": 0 } },
  "instructions": {
    "STOP": { "forms": { "imm": { "size": 4, "fields": ["op", "n"], "set": { "op": "0x1" },
                                  "from": { "n": "op1.num1" }, "nonzero": ["n"], "sem": "trap(stop)" } } }
  }
}]=])
ptsim(0 qemu -m "${WORK}/nonzero.json" -o "${WORK}/nonzero")
file(READ "${WORK}/nonzero/translate.c" refusing)
has("if (a->n == 0) {\n        return false; /* reserved */" "${refusing}" "translate.c on nonzero")

# SPEC-SIM-26: two instruction widths: a decoder for each, the length from
# the first halfword, and misa's C (plan 0.3:E20.T96).
ptsim(0 qemu -m "${MACHINES}/RV32I.json" --model virt --name riscv32a -o "${WORK}/rvc")
file(READ "${WORK}/rvc/insns16.decode" short)
has("# 16-bit instructions." "${short}" "insns16.decode's width")
has("{\n  c_ebreak 1001 00000 00000 10\n  c_jalr 1001 c_rd:5 00000 10\n  c_add " "${short}" "insns16.decode's groups")
file(READ "${WORK}/rvc/translate.c" mixed)
has("if ((insn & 0x3) == 0x3) {" "${mixed}" "translate.c's length rule")
has("if (!(ctx->len == 4 ? decode_insn32(ctx, insn) : decode_insn16(ctx, insn))) {" "${mixed}" "translate.c's decoders")
has("base->pc_next += ctx->len;" "${mixed}" "translate.c's step")
has("gpr(a->c_hi + 8)" "${mixed}" "translate.c's register class")
file(READ "${WORK}/rvc/meson.build" meson)
has("'--static-decode=decode_insn16', '--insnwidth=16'" "${meson}" "meson.build's 16-bit decoder")
file(READ "${WORK}/rvc/cpu.c" rvc)
has("env->reg_misa = 0x40141104u;" "${rvc}" "cpu.c's misa, the virt model's own")
ptsim(0 qemu -m "${MACHINES}/RV32I.json" --model ibex --name riscv32i -o "${WORK}/ibex")
file(READ "${WORK}/ibex/cpu.c" ibex)
has("env->reg_misa = 0x40101104u;" "${ibex}" "cpu.c's misa, the ibex model's own")
has("address = cpu_ldw_code_mmu(env, env->pc," "${rvc}" "cpu.c's illegal 16-bit instruction")

# SPEC-SIM-7: two widths whose length the first halfword doesn't give;
# nothing is written.
file(WRITE "${WORK}/length.json" [=[{
  "cpuName": "LENGTH",
  "description": { "regCount": 2, "regBits": 32, "addressBits": 32, "byteOrder": "little" },
  "fields": { "op": { "build": "set", "bits": 32, "lsb": 0 }, "short": { "build": "set", "bits": 16, "lsb": 0 } },
  "instructions": {
    "LONG": { "forms": { "": { "size": 4, "fields": ["op"], "set": { "op": "0x1" }, "sem": "trap(stop)" } } },
    "SHRT": { "forms": { "": { "size": 2, "fields": ["short"], "set": { "short": "0x3" }, "sem": "trap(stop)" } } }
  }
}]=])
ptsim(1 qemu -m "${WORK}/length.json" -o "${WORK}/length")
has("can't tell an instruction's length from its first halfword" "${err}" "ptsim on two widths with no length rule")
if(EXISTS "${WORK}/length")
    message(FATAL_ERROR "ptsim wrote a target that can't tell its instructions' length")
endif()

# SPEC-SIM-25: tlib's library is built little-endian only; nothing is written
# for a big-endian CPU (plan 0.3:E19.T109).
file(READ "${WORK}/traps.json" big)
string(REPLACE [["byteOrder": "little"]] [["byteOrder": "big"]] big "${big}")
file(WRITE "${WORK}/big.json" "${big}")
ptsim(1 renode -m "${WORK}/big.json" -o "${WORK}/big")
has("ptsim renode writes little-endian CPUs only for now" "${err}" "ptsim renode on a big-endian CPU")
if(EXISTS "${WORK}/big")
    message(FATAL_ERROR "ptsim renode wrote a big-endian target")
endif()

# SPEC-SIM-9, SPEC-SIM-25: the name begins the C names, so it is one; a
# default from a cpuName that isn't asks for --name (plan 0.3:E19.T109).
foreach(name 9x a-b "a b")
    foreach(command qemu renode)
        ptsim(1 ${command} -m "${WORK}/traps.json" --name "${name}" -o "${WORK}/badname")
        has("the target's name '${name}' must be a letter, then letters, digits or '_'" "${err}" "ptsim ${command} --name ${name}")
    endforeach()
endforeach()
string(REPLACE [["TRAPS"]] [["TRAPS-1"]] dashed "${big}")
string(REPLACE [["byteOrder": "big"]] [["byteOrder": "little"]] dashed "${dashed}")
file(WRITE "${WORK}/dashed.json" "${dashed}")
ptsim(1 qemu -m "${WORK}/dashed.json" -o "${WORK}/badname")
has("give --name" "${err}" "ptsim qemu, a default name that isn't a C name")
ptsim(0 qemu -m "${WORK}/dashed.json" --name traps1 -o "${WORK}/dashed")
if(EXISTS "${WORK}/badname")
    message(FATAL_ERROR "ptsim wrote a target by a name C can't use")
endif()

# Runs ptbsp's command line (plan 0.3:E6.T1). Expects PTBSP, WORK, MACHINES
# (the source tree's machines/) and GOLDEN (tests/ptbsp/golden) to be set
# with -D.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(ptbsp expect)
    execute_process(COMMAND "${PTBSP}" ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL expect)
        message(FATAL_ERROR "ptbsp ${ARGN}: exit ${result}, expected ${expect}:\n${out}${err}")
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

# SPEC-BSP-1: a board by bare name and by path; the folder is made.
ptbsp(0 --board riscv-virt -o "${WORK}/riscv")
if(NOT IS_DIRECTORY "${WORK}/riscv")
    message(FATAL_ERROR "ptbsp riscv-virt: no output folder")
endif()
ptbsp(0 --board "${MACHINES}/or1k-virt.board.json" -o "${WORK}/or1k")

# SPEC-BSP-3, SPEC-BSP-4, SPEC-BSP-5, SPEC-BSP-6: each board's linker
# script, as recorded (regenerate with the real ptbsp: `ptbsp BOARD -o DIR`,
# then DIR/link.ld to tests/ptbsp/golden/BOARD.ld).
foreach(board riscv-virt or1k-virt)
    ptbsp(0 --board ${board} -o "${WORK}/${board}")
    file(READ "${WORK}/${board}/link.ld" written)
    file(READ "${GOLDEN}/${board}.ld" expected)
    if(NOT written STREQUAL expected)
        message(FATAL_ERROR "ptbsp ${board}: link.ld differs from ${GOLDEN}/${board}.ld:\n${written}")
    endif()
endforeach()

# SPEC-BSP-12: riscv-virt's board.repl, Renode's platform, as recorded
# (regenerate with the real ptbsp: `ptbsp --board riscv-virt -o DIR`, then
# DIR/board.repl to tests/ptbsp/golden/riscv-virt.repl), and with
# --renode-cpu Riscva its CPU line names that class (riscv-virt-riscva.repl).
file(READ "${WORK}/riscv-virt/board.repl" written)
file(READ "${GOLDEN}/riscv-virt.repl" expected)
if(NOT written STREQUAL expected)
    message(FATAL_ERROR "ptbsp riscv-virt: board.repl differs from ${GOLDEN}/riscv-virt.repl:\n${written}")
endif()
ptbsp(0 --board riscv-virt -o "${WORK}/riscv-virt-riscva" --renode-cpu Riscva)
file(READ "${WORK}/riscv-virt-riscva/board.repl" written)
file(READ "${GOLDEN}/riscv-virt-riscva.repl" expected)
if(NOT written STREQUAL expected)
    message(FATAL_ERROR "ptbsp --renode-cpu Riscva: board.repl differs from ${GOLDEN}/riscv-virt-riscva.repl:\n${written}")
endif()
# SPEC-BSP-12: the class's name is one C# can have; nothing is written otherwise.
foreach(name "a b" 9x a-b)
    ptbsp(1 --board riscv-virt -o "${WORK}/bad-class" --renode-cpu "${name}")
    has("--renode-cpu: '${name}' isn't a class name" "${err}" "ptbsp --renode-cpu '${name}'")
endforeach()
if(EXISTS "${WORK}/bad-class")
    message(FATAL_ERROR "ptbsp --renode-cpu with a bad name: the output folder was made")
endif()
# SPEC-BSP-12: cpuType names M and C only when the board's model has them.
file(MAKE_DIRECTORY "${WORK}/no-m")
file(COPY "${MACHINES}/RV32I.json" "${MACHINES}/RV32I.system.json" "${MACHINES}/devices.json"
     "${MACHINES}/RV32I.start.asm" "${MACHINES}/RV32I.trap.asm" DESTINATION "${WORK}/no-m")
file(READ "${MACHINES}/riscv-virt.board.json" board)
string(JSON board SET "${board}" "model" "\"bare-metal\"")
file(WRITE "${WORK}/no-m/riscv-virt.board.json" "${board}")
ptbsp(0 --board "${WORK}/no-m/riscv-virt.board.json" -o "${WORK}/no-m-out")
file(READ "${WORK}/no-m-out/board.repl" written)
has("cpuType: \"rv32i_zicsr_zifencei\"" "${written}" "board.repl for a model without M")
# SPEC-BSP-12: a processor Renode has no stock CPU for (OR1K) gets no board.repl.
if(EXISTS "${WORK}/or1k-virt/board.repl")
    message(FATAL_ERROR "or1k-virt: a board.repl was written")
endif()
# SPEC-BSP-13: a device whose type has no "renode" entry is a warning that
# names the device and the type; board.repl alone is left out. With
# --fatal-warnings it is an error, and nothing is written.
file(MAKE_DIRECTORY "${WORK}/norenode")
file(COPY "${MACHINES}/RV32I.json" "${MACHINES}/RV32I.system.json" "${MACHINES}/riscv-virt.board.json"
     "${MACHINES}/RV32I.start.asm" "${MACHINES}/RV32I.trap.asm" DESTINATION "${WORK}/norenode")
file(READ "${MACHINES}/devices.json" catalogue)
string(JSON catalogue REMOVE "${catalogue}" "devices" "sifive_test" "renode")
file(WRITE "${WORK}/norenode/devices.json" "${catalogue}")
ptbsp(0 --board "${WORK}/norenode/riscv-virt.board.json" -o "${WORK}/norenode-out")
has("device 'test' (type 'sifive_test') has no \"renode\" entry" "${err}" "a device without a Renode entry")
if(EXISTS "${WORK}/norenode-out/board.repl" OR NOT EXISTS "${WORK}/norenode-out/link.ld")
    message(FATAL_ERROR "a device without a Renode entry: board.repl written, or link.ld not")
endif()
ptbsp(1 --board "${WORK}/norenode/riscv-virt.board.json" -o "${WORK}/norenode-fatal" --fatal-warnings)
if(EXISTS "${WORK}/norenode-fatal")
    message(FATAL_ERROR "a device without a Renode entry, --fatal-warnings: the output folder was made")
endif()

# SPEC-BSP-7: start.asm, a header of the board's constants, then the
# processor's template; a processor without one gets link.ld alone, and a
# warning at the template's path.
file(READ "${WORK}/or1k-virt/start.asm" start)
file(READ "${WORK}/or1k-virt/board.inc" inc)
# SPEC-BSP-7: start.asm includes board.inc, where the constants are.
has(".include \"board.inc\"\n" "${start}" "or1k-virt's start.asm")
has("; The constants of or1k-virt.board.json, written by ptbsp; don't edit it.\n" "${inc}" "or1k-virt's board.inc")
if(start MATCHES "\\.EQU PTBSP_(STOP|FRAME|UART0)")
    message(FATAL_ERROR "or1k-virt's start.asm holds the board's constants")
endif()
has(".EQU PTBSP_STOP, 0x96000000\n" "${inc}" "or1k-virt's start.asm")
has(".EQU PTBSP_STOP_PASS, 0x5555\n.EQU PTBSP_STOP_FAIL, 0x3333\n.EQU PTBSP_STOP_SHIFT, 0x10\n.EQU PTBSP_STOP_MASK, 0xff\n"
    "${inc}" "or1k-virt's start.asm")
has("_start:" "${start}" "or1k-virt's start.asm")
has(".EQU PTBSP_UART0_BASE, 0x90000000\n" "${inc}" "or1k-virt's device constants")
has(".EQU PTBSP_UART0_LSR, 0x90000005\n" "${inc}" "or1k-virt's device constants")
has(".EQU PTBSP_TEST_FINISHER, 0x96000000\n" "${inc}" "or1k-virt's device constants")
# SPEC-BSP-9, SPEC-BSP-10: the trap entry: OR1K's frame from its abi block (every
# register a function needn't preserve, less r0, plus the link register r9,
# after the number, the interrupt flag, the PC and the status), a weak
# handler per exception, their table by number, and a slot per fixed vector.
has(".EQU PTBSP_FRAME_NUMBER, 0x0\n.EQU PTBSP_FRAME_INTERRUPT, 0x4\n.EQU PTBSP_FRAME_PC, 0x8\n.EQU PTBSP_FRAME_STATUS, 0xc\n.EQU PTBSP_FRAME_R3, 0x10\n"
    "${inc}" "or1k-virt's frame")
has(".EQU PTBSP_FRAME_R9, 0x28\n.EQU PTBSP_FRAME_R11, 0x2c\n" "${inc}" "or1k-virt's frame")
has(".EQU PTBSP_FRAME_R31, 0x58\n.EQU PTBSP_FRAME_SIZE, 0x5c\n.EQU PTBSP_RED_ZONE, 0x80\n" "${inc}" "or1k-virt's frame")
has(".EQU PTBSP_EXCEPTION_COUNT, 0xf\n.EQU PTBSP_INTERRUPT_COUNT, 0x0\n" "${inc}" "or1k-virt's tables")
has(".weak tick_handler\n" "${start}" "or1k-virt's handlers")
has("ptbsp_exceptions:\n    .ADDR 0\n    .ADDR 0\n    .ADDR bus_error_handler\n" "${start}" "or1k-virt's table")
has(".SECTION .vectors.tick\nPTBSP_EXCEPTION .SET 5\n" "${start}" "or1k-virt's tick slot")
# The template saves and restores every register the frame has room for.
string(REGEX MATCHALL "PTBSP_FRAME_R[0-9]+," frame "${inc}")
foreach(entry IN LISTS frame)
    string(REGEX REPLACE "PTBSP_FRAME_R([0-9]+)," "\\1" number "${entry}")
    has("[r1 + PTBSP_FRAME_R${number}], r${number}\n" "${start}" "OR1K.trap.asm saving r${number}")
    has("r${number}, [r1 + PTBSP_FRAME_R${number}]\n" "${start}" "OR1K.trap.asm restoring r${number}")
endforeach()
file(MAKE_DIRECTORY "${WORK}/notrap")
file(COPY "${MACHINES}/OR1K.json" "${MACHINES}/OR1K.system.json" "${MACHINES}/devices.json"
          "${MACHINES}/or1k-virt.board.json" "${MACHINES}/OR1K.start.asm" DESTINATION "${WORK}/notrap")
ptbsp(0 --board "${WORK}/notrap/or1k-virt.board.json" -o "${WORK}/notrap-out")
has("OR1K.trap.asm: warning: no trap entry for this processor" "${err}" "a processor without a trap template")
# board.inc is still written, without the trap entry's constants.
file(READ "${WORK}/notrap-out/board.inc" notrap)
has(".EQU PTBSP_STOP, 0x96000000\n" "${notrap}" "a processor without a trap template: board.inc")
if(notrap MATCHES "PTBSP_FRAME_")
    message(FATAL_ERROR "a processor without a trap template: board.inc has frame constants")
endif()
# SPEC-BSP-2: --fatal-warnings makes that warning an error, and nothing
# is written; --diagnostics-format json writes it as ptasm would.
ptbsp(1 --board "${WORK}/notrap/or1k-virt.board.json" -o "${WORK}/notrap-fatal" --fatal-warnings)
has("OR1K.trap.asm: error: no trap entry for this processor" "${err}" "--fatal-warnings")
has("[--fatal-warnings]" "${err}" "--fatal-warnings")
if(EXISTS "${WORK}/notrap-fatal")
    message(FATAL_ERROR "--fatal-warnings: ptbsp wrote its files after an error")
endif()
ptbsp(0 --board "${WORK}/notrap/or1k-virt.board.json" -o "${WORK}/notrap-json" --diagnostics-format json)
has("\"severity\":\"warning\"" "${err}" "--diagnostics-format json")
has("no trap entry for this processor" "${err}" "--diagnostics-format json")

file(READ "${WORK}/riscv-virt/start.asm" start)
file(READ "${WORK}/riscv-virt/board.inc" inc)
has(".include \"board.inc\"\n" "${start}" "riscv-virt's start.asm")
has(".EQU PTBSP_STOP, 0x100000\n" "${inc}" "riscv-virt's start.asm")
# SPEC-BSP-7: each device's base and registers (an array's first), by name.
has(".EQU PTBSP_CLINT_BASE, 0x2000000\n" "${inc}" "riscv-virt's device constants")
has(".EQU PTBSP_CLINT_MTIMECMP, 0x2004000\n" "${inc}" "riscv-virt's device constants")
has(".EQU PTBSP_CLINT_MTIME, 0x200bff8\n" "${inc}" "riscv-virt's device constants")
has(".EQU PTBSP_PLIC_ENABLE_MACHINE, 0xc002000\n" "${inc}" "riscv-virt's device constants")
has("LA      R3, __global_pointer$" "${start}" "riscv-virt's start.asm")
# SPEC-BSP-9, SPEC-BSP-10: RV32I's frame (16 registers, 80 bytes), its handler tables
# (interrupts of its own), and a template that saves and restores every one.
has(".EQU PTBSP_FRAME_NUMBER, 0x0\n.EQU PTBSP_FRAME_INTERRUPT, 0x4\n.EQU PTBSP_FRAME_PC, 0x8\n.EQU PTBSP_FRAME_STATUS, 0xc\n.EQU PTBSP_FRAME_R1, 0x10\n"
    "${inc}" "riscv-virt's frame")
has(".EQU PTBSP_FRAME_R31, 0x4c\n.EQU PTBSP_FRAME_SIZE, 0x50\n.EQU PTBSP_RED_ZONE, 0x0\n" "${inc}" "riscv-virt's frame")
has(".EQU PTBSP_EXCEPTION_COUNT, 0x10\n.EQU PTBSP_INTERRUPT_COUNT, 0xc\n" "${inc}" "riscv-virt's tables")
has(".weak machine_timer_handler\n" "${start}" "riscv-virt's handlers")
has("ptbsp_interrupts:\n    .ADDR 0\n" "${start}" "riscv-virt's interrupt table")
string(REGEX MATCHALL "PTBSP_FRAME_R[0-9]+," frame "${inc}")
list(LENGTH frame saved)
if(NOT saved EQUAL 16)
    message(FATAL_ERROR "riscv-virt's frame: ${saved} registers, expected 16")
endif()
foreach(entry IN LISTS frame)
    string(REGEX REPLACE "PTBSP_FRAME_R([0-9]+)," "\\1" number "${entry}")
    has("SW      R${number}, [R2 + PTBSP_FRAME_R${number}]\n" "${start}" "RV32I.trap.asm saving R${number}")
    has("LW      R${number}, [R2 + PTBSP_FRAME_R${number}]\n" "${start}" "RV32I.trap.asm restoring R${number}")
endforeach()
file(MAKE_DIRECTORY "${WORK}/bare")
file(COPY "${MACHINES}/OR1K.json" "${MACHINES}/OR1K.system.json" "${MACHINES}/devices.json"
          "${MACHINES}/or1k-virt.board.json" DESTINATION "${WORK}/bare")
ptbsp(0 --board "${WORK}/bare/or1k-virt.board.json" -o "${WORK}/bare-out")
has("OR1K.start.asm: warning: no start-up code for this processor" "${err}" "a processor without a template")
if(EXISTS "${WORK}/bare-out/start.asm" OR NOT EXISTS "${WORK}/bare-out/link.ld")
    message(FATAL_ERROR "a processor without a template: expected link.ld alone")
endif()

# SPEC-BSP-1: a board with a problem is reported at its file, as ptbsp's,
# and nothing is written.
file(MAKE_DIRECTORY "${WORK}/board")
file(COPY "${MACHINES}/OR1K.json" "${MACHINES}/OR1K.system.json" "${MACHINES}/devices.json"
     DESTINATION "${WORK}/board")
file(WRITE "${WORK}/board/bad.board.json" "{ \"machine\": \"OR1K\", \"memory\": {}, \"devices\": {}, \"console\": \"uart9\" }")
ptbsp(1 --board "${WORK}/board/bad.board.json" -o "${WORK}/bad")
has("bad.board.json: error: \"console\" must name a device" "${err}" "a bad board")
has("ptbsp: 1 error; no output written." "${err}" "a bad board")
if(EXISTS "${WORK}/bad")
    message(FATAL_ERROR "a bad board: the output folder was made")
endif()
# SPEC-BSP-4: where the vectors are read from a register, _start is at the
# load region's base, so a CPU that resets anywhere else is refused.
file(MAKE_DIRECTORY "${WORK}/elsewhere")
file(COPY "${MACHINES}/RV32I.json" "${MACHINES}/RV32I.system.json" "${MACHINES}/devices.json"
     DESTINATION "${WORK}/elsewhere")
file(READ "${MACHINES}/riscv-virt.board.json" board)
string(REPLACE "\"ram\": {" "\"rom\": { \"base\": \"0x1000\", \"size\": \"0x1000\", \"kind\": \"rom\" },\n    \"ram\": {"
       board "${board}")
string(REPLACE "\"reset\": \"ram\"" "\"reset\": \"rom\"" board "${board}")
file(WRITE "${WORK}/elsewhere/rom.board.json" "${board}")
ptbsp(1 --board "${WORK}/elsewhere/rom.board.json" -o "${WORK}/elsewhere-out")
has("rom.board.json: error: the CPU resets at 0x1000, but _start is at the base of the load region 'ram', 0x80000000"
    "${err}" "a board resetting outside its load region")
if(EXISTS "${WORK}/elsewhere-out")
    message(FATAL_ERROR "a board resetting outside its load region: the output folder was made")
endif()
ptbsp(1 --board no-such-board -o "${WORK}/none")
has("ptbsp: fatal error: board file" "${err}" "a missing board")
has("no-such-board.board.json" "${err}" "a missing board")

# SPEC-BSP-2: --version, --help, and both arguments required.
ptbsp(0 --version)
has("ptbsp " "${out}" "--version")
ptbsp(0 --help)
has("--output TEXT REQUIRED" "${out}" "--help")
ptbsp(106 --board riscv-virt)
# The board is --board's, as ptsim's is (plan 0.3:E18.T62's N7): a bare
# argument is refused.
ptbsp(106 riscv-virt -o "${WORK}/positional")

# Runs the real ptasm CLI (cmake -P) for the options only the binary
# shows (plan 0.2:E13.T2): a successful run prints nothing; -p and
# --org; -v; -I, -I --semantics, -I --origins; --dump-machine;
# --check-system, --check-board; -g with a format other than elf. Expects PTASM, WORK
# and MACHINES (the source tree's machines/) to be set with -D.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(MAKE_DIRECTORY "${WORK}")
set(source "${WORK}/prog.asm")
file(WRITE "${source}" ".ORG 4\nLDI 1\nOUT\n")

function(ptasm expect)
    execute_process(COMMAND "${PTASM}" ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL expect)
        message(FATAL_ERROR "ptasm ${ARGN}: exit ${result}, expected ${expect}:\n${out}${err}")
    endif()
    set(out "${out}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
endfunction()

function(bytes path expected)
    file(READ "${path}" hex HEX)
    if(NOT hex STREQUAL expected)
        message(FATAL_ERROR "${path}: ${hex}, expected ${expected}")
    endif()
endfunction()

function(shows text what)
    string(FIND "${out}" "${text}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${what}: no '${text}' in:\n${out}")
    endif()
endfunction()

# SPEC-CLI-29: a successful run prints nothing and exits 0.
ptasm(0 "${source}" -m SAP-1 -f bin -o "${WORK}/plain.bin")
if(NOT out STREQUAL "" OR NOT err STREQUAL "")
    message(FATAL_ERROR "a successful run printed:\n${out}${err}")
endif()
bytes("${WORK}/plain.bin" "51e0")

# SPEC-DIR-1, SPEC-OUT-1
# SPEC-CLI-18: -p zero-fills from address 0; SPEC-CLI-7: --org overrides .ORG.
ptasm(0 "${source}" -m SAP-1 -f bin -p -o "${WORK}/pad.bin")
bytes("${WORK}/pad.bin" "0000000051e0")
ptasm(0 "${source}" -m SAP-1 -f bin -p --org 8 -o "${WORK}/org.bin")
bytes("${WORK}/org.bin" "000000000000000051e0")

# SPEC-CLI-11: -v adds the effective settings and Done.
ptasm(0 "${source}" -m SAP-1 -f bin -v -o "${WORK}/verbose.bin")
shows("pad=false" "-v")
shows("Done." "-v")

# SPEC-CLI-12, SPEC-CLI-13, SPEC-CLI-14: -I, with --semantics, with --origins.
ptasm(0 -I -m SAP-1)
shows("LDI imm" "-I")
ptasm(0 -I --semantics -m RV32I)
shows("sem:   set(rd, add(rs1, i_imm))" "-I --semantics")
ptasm(0 -I --origins -m RV32I)
shows("RV32I.json" "-I --origins")

# SPEC-CLI-15: --dump-machine prints the machine file as loaded.
ptasm(0 --dump-machine -m SAP-1)
shows("\"cpuName\": \"SAP-1\"" "--dump-machine")

# SPEC-CLI-43, SPEC-SYS-1: --check-system checks -m's system file, beside it.
ptasm(0 --check-system -m OR1K)
if(NOT out STREQUAL "" OR NOT err STREQUAL "")
    message(FATAL_ERROR "--check-system -m OR1K: expected no output:\n${out}${err}")
endif()
ptasm(1 --check-system -m SAP-1)
string(FIND "${err}" "SAP-1.system.json" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--check-system -m SAP-1: expected the missing system file named:\n${err}")
endif()
file(COPY "${MACHINES}/OR1K.json" DESTINATION "${WORK}")
file(WRITE "${WORK}/OR1K.system.json" "{ \"machine\": \"OR1K\", \"colour\": 1 }")
ptasm(1 --check-system -m "${WORK}/OR1K.json")
string(FIND "${err}" "OR1K.system.json: error: system file: unknown key \"colour\"" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--check-system: expected the system file's problem at the system file:\n${err}")
endif()

# SPEC-CLI-2: -m's one long name is --machine; --arch is gone (plan
# 0.3:E18.T62's N8).
ptasm(109 --arch SAP-1 -f bin "${source}" -o "${WORK}/arch.bin")
string(FIND "${err}" "--arch" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--arch: expected it refused:\n${err}")
endif()

# SPEC-MF-94, SPEC-CLI-45: a version-1 file is refused, naming the option that
# rewrites it; --tidy-system and --tidy-board print it at version 2.
file(WRITE "${WORK}/OR1K.system.json" "{ \"format\": 1, \"cpu\": \"OR1K\",
  \"registers\": { \"SR\": { \"fields\": { \"F\": { \"bits\": [9, 9], \"readOnly\": true } } } } }")
ptasm(1 --check-system -m "${WORK}/OR1K.json")
string(FIND "${err}" "OR1K.system.json: error: written in system file version 1; " at)
string(FIND "${err}" "ptasm --tidy-system FILE rewrites it" rewrites)
if(at EQUAL -1 OR rewrites EQUAL -1)
    message(FATAL_ERROR "--check-system: expected a version-1 file refused:\n${err}")
endif()
ptasm(0 --tidy-system "${WORK}/OR1K.system.json")
shows("\"kind\": \"system\",\n  \"schemaVersion\": 2,\n  \"machine\": \"OR1K\"," "--tidy-system")
shows("\"F\": { \"bits\": 1, \"lsb\": 9, \"access\": \"r\" }" "--tidy-system")
ptasm(1 --tidy-board "${WORK}/OR1K.system.json")
string(FIND "${err}" "this is a system file: --tidy-system rewrites it" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--tidy-board on a system file: expected it named:\n${err}")
endif()
file(WRITE "${WORK}/old.board.json" "{ \"format\": 1, \"processor\": \"OR1K\", \"devices\": { \"uart0\": { \"irq\": { \"to\": \"cpu.external\" } } } }")
ptasm(0 --tidy-board "${WORK}/old.board.json")
shows("\"machine\": \"OR1K\"" "--tidy-board")
shows("\"interrupts\": { \"to\": \"cpu.external\" }" "--tidy-board")

# SPEC-CLI-44, SPEC-BRD-1: --check-board reads a board file and, beside it,
# its processor's machine and system files and the device catalogue.
file(MAKE_DIRECTORY "${WORK}/board")
file(COPY "${MACHINES}/OR1K.json" "${MACHINES}/OR1K.system.json" "${MACHINES}/devices.json"
     DESTINATION "${WORK}/board")
file(WRITE "${WORK}/board/small.board.json" "{ \"machine\": \"OR1K\",
  \"memory\": { \"ram\": { \"base\": 0, \"size\": \"32M\", \"kind\": \"ram\" } },
  \"devices\": { \"uart0\": { \"type\": \"ns16550a\", \"base\": \"0x90000000\",
                              \"interrupts\": { \"to\": \"cpu.external\", \"line\": 2 } } },
  \"console\": \"uart0\", \"load\": \"ram\" }")
ptasm(0 --check-board "${WORK}/board/small.board.json")
if(NOT out STREQUAL "" OR NOT err STREQUAL "")
    message(FATAL_ERROR "--check-board: expected no output:\n${out}${err}")
endif()
file(WRITE "${WORK}/board/bad.board.json" "{ \"machine\": \"OR1K\", \"memory\": {},
  \"devices\": { \"uart0\": { \"type\": \"ns16550a\", \"base\": 0, \"interrupts\": { \"to\": \"cpu.tick\", \"line\": 2 } } } }")
ptasm(1 --check-board "${WORK}/board/bad.board.json")
string(FIND "${err}" "bad.board.json: error: device 'uart0': output 'irq': the CPU's 'tick' has no lines" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--check-board: expected the board's problem at the board file:\n${err}")
endif()
ptasm(1 --check-board "${WORK}/board/bad.board.json" -m OR1K)
string(FIND "${err}" "--check-board: the board file names its processor, so no -m" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--check-board -m: expected the error:\n${err}")
endif()
# SPEC-BRD-1: the boards ptasm ships, QEMU's virt for RV32I and OR1K, check
# clean, by path and by bare name.
foreach(board riscv-virt or1k-virt)
    ptasm(0 --check-board "${MACHINES}/${board}.board.json")
    if(NOT out STREQUAL "" OR NOT err STREQUAL "")
        message(FATAL_ERROR "--check-board ${board}: expected no output:\n${out}${err}")
    endif()
endforeach()
ptasm(0 --check-board riscv-virt)
ptasm(1 --check-board no-such-board)
string(FIND "${err}" "no-such-board.board.json" at)
if(at EQUAL -1)
    message(FATAL_ERROR "--check-board no-such-board: expected the file looked for named:\n${err}")
endif()

# SPEC-CLI-19: -g only with -f elf.
ptasm(1 "${source}" -m SAP-1 -f bin -g -o "${WORK}/g.bin")
string(FIND "${err}" "-g: only -f elf can hold debug information" at)
if(at EQUAL -1 OR EXISTS "${WORK}/g.bin")
    message(FATAL_ERROR "-g -f bin: expected the error and no output:\n${err}")
endif()

# SPEC-CLI-31: outputs sent to stdout come in order: the object, then the listing.
ptasm(0 "${source}" -m SAP-1 -f hex -o "${WORK}/alone.hex" -l "${WORK}/alone.lst")
file(READ "${WORK}/alone.hex" hexText)
file(READ "${WORK}/alone.lst" listText)
ptasm(0 "${source}" -m SAP-1 -f hex -o - -l -)
if(NOT out STREQUAL "${hexText}${listText}")
    message(FATAL_ERROR "-o - -l -: expected the object, then the listing:\n${out}")
endif()

# SPEC-CLI-35, SPEC-CLI-37: a run without -m takes the settings file's
# defaults, each a warning at that file, and still writes its output.
set(settings "${WORK}/settings")
file(REMOVE_RECURSE "${settings}")
file(MAKE_DIRECTORY "${settings}")
file(WRITE "${settings}/ptasm-settings.json" "{\"kind\": \"settings\", \"schemaVersion\": 2, \"defaults\": {\"machine\": \"SAP-1\", \"format\": \"bin\"}}\n")
# The machine beside the settings: the source tree's folder may not be searched.
file(COPY "${MACHINES}/SAP-1.json" DESTINATION "${settings}")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "PTASM_MACHINES=${settings}" "${PTASM}" "${source}" -o "${WORK}/settings.bin"
                RESULT_VARIABLE result ERROR_VARIABLE err)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "a run with the settings' defaults: exit ${result}:\n${err}")
endif()
foreach(used "-m SAP-1" "-f bin")
    string(FIND "${err}" "${settings}/ptasm-settings.json: warning: default used, as the command line has no -m: ${used}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "no warning for the default ${used}:\n${err}")
    endif()
endforeach()
bytes("${WORK}/settings.bin" "51e0")

# SPEC-CLI-41: a settings file that can't be used stops the run.
file(WRITE "${settings}/ptasm-settings.json" "{\"defaults\": {\"format\": \"coff\"}}\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "PTASM_MACHINES=${settings}" "${PTASM}" "${source}" -o "${WORK}/bad.bin"
                RESULT_VARIABLE result ERROR_VARIABLE err)
string(FIND "${err}" "${settings}/ptasm-settings.json: fatal error: \"defaults\": \"format\": " at)
if(NOT result EQUAL 1 OR at EQUAL -1 OR EXISTS "${WORK}/bad.bin")
    message(FATAL_ERROR "a bad settings file: exit ${result}, expected 1, the error and no output:\n${err}")
endif()

# SPEC-DIAG-15: a default used is a warning, so --fatal-warnings stops a
# run that relies on one: exit 1, nothing written.
file(WRITE "${settings}/ptasm-settings.json" "{\"kind\": \"settings\", \"schemaVersion\": 2, \"defaults\": {\"machine\": \"SAP-1\", \"format\": \"bin\"}}\n")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "PTASM_MACHINES=${settings}" "${PTASM}" "${source}" --fatal-warnings
                        -o "${WORK}/strict.bin"
                RESULT_VARIABLE result ERROR_VARIABLE err)
string(FIND "${err}" "error: default used, as the command line has no -m: -m SAP-1 [--fatal-warnings]" at)
if(NOT result EQUAL 1 OR at EQUAL -1 OR EXISTS "${WORK}/strict.bin")
    message(FATAL_ERROR "--fatal-warnings with a default used: exit ${result}, expected 1 and no output:\n${err}")
endif()

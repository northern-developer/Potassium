# Runs the real ptasm CLI (cmake -P) for the options only the binary
# shows (plan 0.2:E13.T2): a successful run prints nothing; -p and
# --org; -v; -I, -I --semantics, -I --origins; --dump-machine; -g with
# a format other than elf. Expects PTASM and WORK to be set with -D.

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
ptasm(0 "${source}" -m SAP-1 -o "${WORK}/plain.bin")
if(NOT out STREQUAL "" OR NOT err STREQUAL "")
    message(FATAL_ERROR "a successful run printed:\n${out}${err}")
endif()
bytes("${WORK}/plain.bin" "51e0")

# SPEC-DIR-1, SPEC-OUT-1
# SPEC-CLI-18: -p zero-fills from address 0; SPEC-CLI-7: --org overrides .ORG.
ptasm(0 "${source}" -m SAP-1 -p -o "${WORK}/pad.bin")
bytes("${WORK}/pad.bin" "0000000051e0")
ptasm(0 "${source}" -m SAP-1 -p --org 8 -o "${WORK}/org.bin")
bytes("${WORK}/org.bin" "000000000000000051e0")

# SPEC-CLI-11: -v adds the effective settings and Done.
ptasm(0 "${source}" -m SAP-1 -v -o "${WORK}/verbose.bin")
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

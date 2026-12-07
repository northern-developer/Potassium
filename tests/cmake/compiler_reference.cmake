# A compiler-input test (cmake -P, plan 0.2:E2.T1): SOURCE assembled by
# ptasm and by llvm-mc, unmodified, and the two objects compared by
# COMPARE (tests/compiler/compare_elf.py): sections, relocations and
# symbols must match; section order needn't.
#
# -D PTASM, CONFIG, SOURCE, LLVM_MC, TRIPLE, PYTHON, COMPARE, WORK; or
# FORMS_GENERATOR (scripts/gen-amd64.py) in place of SOURCE, which writes
# the source: a line of every form; or CSOURCE with CLANG, for E2.T1's
# survey: the C file compiled by clang at -O0 and at -O2 -fno-vectorize
# -fno-slp-vectorize, in AT&T and Intel, each output compared, .eh_frame
# left out until ptasm writes it (plan 0.2:E4.T3). CLANG_FLAGS (a
# |-list) are added to clang's: -fPIC (plan 0.2:E2.A5).

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

string(REPLACE "|" ";" CLANG_FLAGS "${CLANG_FLAGS}")
file(MAKE_DIRECTORY "${WORK}")
if(CSOURCE)
    set(failures "")
    foreach(level O0 O2)
        foreach(syntax att intel)
            set(variant "${WORK}/${level}-${syntax}")
            set(flags "-${level}" ${CLANG_FLAGS})
            if(level STREQUAL "O2")
                list(APPEND flags -fno-vectorize -fno-slp-vectorize)
            endif()
            execute_process(COMMAND "${CLANG}" "--target=${TRIPLE}" ${flags} -masm=${syntax} -S "${CSOURCE}"
                                    -o "${variant}.s"
                            RESULT_VARIABLE result ERROR_VARIABLE errors)
            if(NOT result EQUAL 0)
                message(FATAL_ERROR "clang failed (${result}):\n${errors}")
            endif()
            execute_process(COMMAND "${LLVM_MC}" "-triple=${TRIPLE}" -filetype=obj "${variant}.s" -o "${variant}-llvm-mc.o"
                            RESULT_VARIABLE result ERROR_VARIABLE errors)
            if(NOT result EQUAL 0)
                message(FATAL_ERROR "llvm-mc failed on ${variant}.s (${result}):\n${errors}")
            endif()
            execute_process(COMMAND "${PTASM}" "${variant}.s" -m "${CONFIG}" -s ${syntax} -f elf --no-ident -o "${variant}-ptasm.o"
                            RESULT_VARIABLE result ERROR_VARIABLE errors)
            if(NOT result EQUAL 0 OR NOT errors STREQUAL "")
                string(APPEND failures "ptasm on ${variant}.s (${result}):\n${errors}\n")
                continue()
            endif()
            execute_process(COMMAND "${PYTHON}" -I "${COMPARE}" "${variant}-llvm-mc.o" "${variant}-ptasm.o"
                            RESULT_VARIABLE result OUTPUT_VARIABLE output)
            if(NOT result EQUAL 0)
                string(APPEND failures "${variant}.s:\n${output}\n")
            else()
                message(STATUS "${level} ${syntax}: ${output}")
            endif()
        endforeach()
    endforeach()
    if(failures)
        message(FATAL_ERROR "${failures}")
    endif()
    return()
endif()
if(FORMS_GENERATOR)
    set(SOURCE "${WORK}/forms.s")
    execute_process(COMMAND "${PYTHON}" -I "${FORMS_GENERATOR}" --forms "${SOURCE}" --out "${WORK}/machine.json"
                    RESULT_VARIABLE result ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "the forms generator failed (${result}):\n${errors}")
    endif()
endif()

function(run_or_fail what)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    if(NOT result EQUAL 0 OR (what STREQUAL "ptasm" AND NOT errors STREQUAL ""))
        message(FATAL_ERROR "${what} failed or warned (${result}):\n${output}${errors}")
    endif()
    message(STATUS "${output}")
endfunction()

run_or_fail("llvm-mc" "${LLVM_MC}" "-triple=${TRIPLE}" -filetype=obj "${SOURCE}" -o "${WORK}/llvm-mc.o")
set(syntaxFlag)
if(SYNTAX) # the source's syntax, when its extension doesn't give it
    set(syntaxFlag -s ${SYNTAX})
endif()
run_or_fail("ptasm" "${PTASM}" "${SOURCE}" -m "${CONFIG}" ${syntaxFlag} -f elf --no-ident -o "${WORK}/ptasm.o")
run_or_fail("the comparison" "${PYTHON}" -I "${COMPARE}" "${WORK}/llvm-mc.o" "${WORK}/ptasm.o")

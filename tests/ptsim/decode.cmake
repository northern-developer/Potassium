# ptsim's OR1K decoder against QEMU's own (plan 0.3:E18.T57): the OR1K
# examples and the semantics programs, assembled by ptasm, decode to the
# same instruction under both. Expects PTASM, PYTHON, WORK, SOURCE (the
# source tree) and THEIRS (QEMU's target/or1k/insns.decode) to be set
# with -D.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
file(GLOB programs "${SOURCE}/tests/semantics/or1k/*.asm")
set(objects "")
foreach(program "${SOURCE}/examples/OR1K.asm" ${programs})
    get_filename_component(name "${program}" NAME_WE)
    set(object "${WORK}/${name}.o")
    execute_process(COMMAND "${PTASM}" -m OR1K -f elf -o "${object}" "${program}"
                    RESULT_VARIABLE result ERROR_VARIABLE err)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "ptasm ${program}: exit ${result}:\n${err}")
    endif()
    list(APPEND objects "${object}")
endforeach()
execute_process(COMMAND "${PYTHON}" -I "${SOURCE}/tests/ptsim/decode_check.py"
                        "${SOURCE}/tests/ptsim/golden/or1ka/insns.decode" "${THEIRS}" ${objects}
                RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
message("${out}${err}")
if(NOT result EQUAL 0)
    message(FATAL_ERROR "the decoders differ")
endif()

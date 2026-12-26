# ptsim's 16-bit RV32 decoder against QEMU's (plan 0.3:E20.T96).
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")
function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE status)
    if(NOT status EQUAL 0)
        message(FATAL_ERROR "exit ${status}: ${ARGN}")
    endif()
endfunction()
run("${PTSIM}" qemu -m "${SOURCE_DIR}/machines/RV32I.json" --model virt --name riscv32a -o "${WORK}/target")
run("${PTASM}" -m "${SOURCE_DIR}/machines/RV32I.json" --model virt -f elf -o "${WORK}/forms.o"
    "${SOURCE_DIR}/tests/semantics/rv32i-c/forms.asm")
run("${Python3_EXECUTABLE}" -I "${SOURCE_DIR}/tests/ptsim/decode_check.py" --short "${WORK}/target/insns16.decode"
    "${QEMU_DECODE}" "${WORK}/forms.o")

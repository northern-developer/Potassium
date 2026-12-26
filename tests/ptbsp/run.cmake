# Runs a program on QEMU from reset with ptbsp's start-up code and linker
# script (plan 0.3:E6.T2), and checks its exit status. Expects PTASM, PTBSP,
# WORK, BOARD, CPU, MAIN (main's source), LINKER (LINKER_FLAGS, a ;-list),
# QEMU, MACHINE (QEMU's machine options, a ;-list) and STATUS (the exit
# status expected), set with -D; COMPILE, a compiler and its flags (a
# ;-list), when MAIN is C; EXPECT_OUTPUT, a file the program's serial output
# must equal (QEMU's serial is on stdio then, else none).

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${ARGN}: exit ${result}:\n${out}${err}")
    endif()
endfunction()

run("${PTBSP}" --board ${BOARD} -o "${WORK}")
run("${PTASM}" "${WORK}/start.asm" -m ${CPU} --include-dir "${WORK}" -f elf -o "${WORK}/start.o")
if(COMPILE)
    run(${COMPILE} -nostdlib -c "${MAIN}" -o "${WORK}/main.o")
else()
    run("${PTASM}" "${MAIN}" -m ${CPU} --include-dir "${WORK}" -f elf -o "${WORK}/main.o")
endif()
run("${LINKER}" ${LINKER_FLAGS} -T "${WORK}/link.ld" "${WORK}/start.o" "${WORK}/main.o" -o "${WORK}/program.elf")

# SPEC-BSP-7, SPEC-BSP-8: loaded with no CPU named, so the CPU starts at its
# own reset address and must reach _start from there; one that never stops
# fails by the timeout.
if(EXPECT_OUTPUT)
    set(serial stdio)
else()
    set(serial none)
endif()
execute_process(COMMAND "${QEMU}" ${MACHINE} -nographic -monitor none -serial ${serial}
                        -device "loader,file=${WORK}/program.elf"
                RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 20)
if(NOT result STREQUAL "${STATUS}")
    message(FATAL_ERROR "${MAIN} on ${BOARD}: exit '${result}', expected ${STATUS}:\n${out}${err}")
endif()
if(EXPECT_OUTPUT)
    file(READ "${EXPECT_OUTPUT}" expected)
    if(NOT out STREQUAL expected)
        message(FATAL_ERROR "${MAIN} on ${BOARD}: printed '${out}', expected '${expected}'")
    endif()
endif()

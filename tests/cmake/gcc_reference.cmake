# GCC's output for a CPU's own syntax (cmake -P, plan 0.2:E2.T2): CSOURCE
# compiled by GCC at -O0 and -O2, each assembled by ptasm (Intel syntax,
# which reads GNU as's base-and-displacement operands) and by GNU as,
# unmodified, and the objects compared by COMPARE
# (tests/compiler/compare_elf.py).
#
# -D PTASM, CONFIG, CSOURCE, GCC, GCC_FLAGS (a |-list), AS, AS_FLAGS (a
# |-list), COMPARE_FLAGS (a |-list), PYTHON, COMPARE, WORK. The lists are
# |-separated so a ctest command line can carry them. With DWARFDUMP,
# ptasm's object must also pass llvm-dwarfdump --verify (its unwind
# information, with GCC's -fasynchronous-unwind-tables). With LINKER
# (and LD_FLAGS, a |-list), both objects are linked instead, their
# undefined symbols left as 0, and the executables compared: where the
# objects may differ and still link the same (plan 0.2:E3.T1, RISC-V's
# medany code). With OBJECTS too, the objects are also compared (plan
# 0.2:E3.A12).

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

foreach(list GCC_FLAGS AS_FLAGS COMPARE_FLAGS LD_FLAGS)
    string(REPLACE "|" ";" ${list} "${${list}}")
endforeach()

file(MAKE_DIRECTORY "${WORK}")
set(failures "")
foreach(level O0 O2)
    set(variant "${WORK}/${level}")
    execute_process(COMMAND "${GCC}" ${GCC_FLAGS} -${level} -S "${CSOURCE}" -o "${variant}.s"
                    RESULT_VARIABLE result ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "GCC failed (${result}):\n${errors}")
    endif()
    execute_process(COMMAND "${AS}" ${AS_FLAGS} "${variant}.s" -o "${variant}-as.o"
                    RESULT_VARIABLE result ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "GNU as failed on ${variant}.s (${result}):\n${errors}")
    endif()
    execute_process(COMMAND "${PTASM}" "${variant}.s" -m "${CONFIG}" -s intel -f elf --no-ident -o "${variant}-ptasm.o"
                    RESULT_VARIABLE result ERROR_VARIABLE errors)
    if(NOT result EQUAL 0 OR NOT errors STREQUAL "")
        string(APPEND failures "ptasm on ${variant}.s (${result}):\n${errors}\n")
        continue()
    endif()
    if(DWARFDUMP)
        execute_process(COMMAND "${DWARFDUMP}" --verify "${variant}-ptasm.o"
                        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
        if(NOT result EQUAL 0)
            string(APPEND failures "llvm-dwarfdump --verify on ${variant}-ptasm.o:\n${output}${errors}\n")
            continue()
        endif()
    endif()
    set(compared "${variant}-as.o" "${variant}-ptasm.o")
    if(LINKER)
        foreach(object as ptasm)
            execute_process(COMMAND "${LINKER}" ${LD_FLAGS} --unresolved-symbols=ignore-all -e 0
                                    "${variant}-${object}.o" -o "${variant}-${object}.elf"
                            RESULT_VARIABLE result ERROR_VARIABLE errors)
            if(NOT result EQUAL 0)
                string(APPEND failures "linking ${variant}-${object}.o (${result}):\n${errors}\n")
            endif()
        endforeach()
        set(compared "${variant}-as.elf" "${variant}-ptasm.elf")
        if(OBJECTS)
            list(PREPEND compared "${variant}-as.o" "${variant}-ptasm.o")
        endif()
    endif()
    while(compared)
        list(POP_FRONT compared expected actual)
        execute_process(COMMAND "${PYTHON}" -I "${COMPARE}" "${expected}" "${actual}" ${COMPARE_FLAGS}
                        RESULT_VARIABLE result OUTPUT_VARIABLE output)
        if(NOT result EQUAL 0)
            string(APPEND failures "${actual}:\n${output}\n")
        else()
            message(STATUS "${level}: ${output}")
        endif()
    endwhile()
endforeach()
if(failures)
    message(FATAL_ERROR "${failures}")
endif()

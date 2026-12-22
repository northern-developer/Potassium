# Links a program with ptbsp's linker script and checks where its sections
# and symbols land (plan 0.3:E6.T1). Expects PTASM, PTBSP, READELF, WORK,
# BOARD, CPU, SOURCE (the program), LINKER (and LINKER_FLAGS, a ;-list),
# and the load region's ORIGIN and LENGTH and the TEXT address, set with -D; RESET, the
# reset address, only where the vectors are fixed.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run)
    execute_process(COMMAND ${ARGN} RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${ARGN}: exit ${result}:\n${out}${err}")
    endif()
    set(out "${out}" PARENT_SCOPE)
    set(err "${err}" PARENT_SCOPE)
endfunction()

run("${PTBSP}" --board ${BOARD} -o "${WORK}")
run("${PTASM}" "${SOURCE}" -m ${CPU} -f elf -o "${WORK}/program.o")
# A PROVIDEd symbol is defined only when something refers to it.
set(symbols __stack __stack_size __data_start __data_end __data_source __bss_start __bss_end
            __heap_start __heap_end _end __data_size __bss_size)
if(GLOBAL_POINTER)
    list(APPEND symbols "${GLOBAL_POINTER}")
endif()
set(undefined "")
foreach(symbol ${symbols})
    list(APPEND undefined -u "${symbol}")
endforeach()
run("${LINKER}" ${LINKER_FLAGS} ${undefined} -T "${WORK}/link.ld" "${WORK}/program.o" -o "${WORK}/program.elf")
if(err MATCHES "warning")
    message(FATAL_ERROR "the link warned:\n${err}")
endif()

# Each symbol's value, from readelf's table: Num: Value Size Type Bind Vis Ndx Name.
run("${READELF}" -sW "${WORK}/program.elf")
string(REPLACE "\n" ";" lines "${out}")
foreach(line ${lines})
    if(line MATCHES "^ *[0-9]+: ([0-9a-f]+) +[0-9]+ +[A-Z]+ +[A-Z]+ +[A-Z]+ +[A-Z0-9]+ +([^ ]+)$")
        math(EXPR value "0x${CMAKE_MATCH_1}" OUTPUT_FORMAT HEXADECIMAL)
        set("at_${CMAKE_MATCH_2}" ${value})
    endif()
endforeach()

function(expect symbol expression)
    math(EXPR want "${expression}" OUTPUT_FORMAT HEXADECIMAL)
    if(NOT DEFINED "at_${symbol}")
        message(FATAL_ERROR "${symbol}: not in the linked program")
    endif()
    if(NOT at_${symbol} STREQUAL want)
        message(FATAL_ERROR "${symbol}: ${at_${symbol}}, expected ${want} (${expression})")
    endif()
endfunction()

# SPEC-BSP-4: code where the vectors leave it; data then bss, 8-byte aligned.
expect(_start "${TEXT}")
# SPEC-BSP-4: the reset entry lands on the reset address (fixed vectors).
if(DEFINED RESET)
    expect(reset "${RESET}")
endif()
expect(__data_start "${at_value}")
expect(__data_end "${at_value} + 8")
expect(__data_source "${at_value}")
expect(__bss_start "${at_zeroed}")
expect(__bss_end "${at_zeroed} + 16")
expect(__data_size "8")
expect(__bss_size "16")
math(EXPR misaligned "${at___data_start} % 8")
if(NOT misaligned EQUAL 0)
    message(FATAL_ERROR "__data_start ${at___data_start} isn't 8-byte aligned")
endif()
# SPEC-BSP-5: the stack at the top of the load region, the heap below it.
expect(__stack "${ORIGIN} + ${LENGTH}")
expect(__stack_size "0x1000")
expect(__heap_start "${at___bss_end}")
expect(_end "${at___bss_end}")
expect(__heap_end "${ORIGIN} + ${LENGTH} - 0x1000")
# SPEC-BSP-6: the global pointer reaches small data.
if(GLOBAL_POINTER)
    expect("${GLOBAL_POINTER}" "${at___data_start} + 0x800")
endif()

# SPEC-BSP-3: two segments, code (R E) and data (RW), neither both.
run("${READELF}" -lW "${WORK}/program.elf")
string(REGEX MATCHALL "LOAD [^\n]*" segments "${out}")
list(LENGTH segments count)
if(NOT count EQUAL 2 OR NOT segments MATCHES "R E" OR NOT segments MATCHES "RW " OR segments MATCHES "RWE")
    message(FATAL_ERROR "expected a code and a data segment:\n${out}")
endif()
# SPEC-BSP-4: .bss takes no room in the file.
run("${READELF}" -SW "${WORK}/program.elf")
if(NOT out MATCHES "\\.bss +NOBITS")
    message(FATAL_ERROR ".bss isn't NOBITS:\n${out}")
endif()

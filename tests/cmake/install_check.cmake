# Installs the build into a scratch prefix (cmake -P) and checks that the
# installed ptasm finds a bare -m name in its own share/ptasm/machines, and
# that $PTASM_MACHINES comes first; that the man pages are installed; and
# that register_qemu.py and register_renode.py are, and the first runs from there (plan 0.3:E18.T69).
# The archive's README is installed, names the version and links only
# absolutely, and the installed examples assemble (plan 0.3:E21.T77).
# -D BUILD_DIR, SOURCE, GOLDEN, VERSION, WORK.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

file(REMOVE_RECURSE "${WORK}")
set(prefix "${WORK}/prefix")
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --component ptasm --prefix "${prefix}"
                RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "cmake --install failed (${result}):\n${errors}")
endif()
set(installed "${prefix}/bin/ptasm")
set(register "${prefix}/share/ptasm/register_qemu.py")
foreach(file "${installed}" "${prefix}/share/ptasm/machines/SAP-1.json" "${prefix}/share/doc/ptasm/LICENSE"
             "${prefix}/share/man/man1/ptasm.1" "${prefix}/share/man/man1/ptbsp.1"
             "${prefix}/share/man/man1/ptsim.1" "${register}"
             "${prefix}/share/ptasm/register_renode.py")
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "not installed: ${file}")
    endif()
endforeach()
# Nothing but ptasm's own files.
file(GLOB top RELATIVE "${prefix}" "${prefix}/*")
list(SORT top)
if(NOT top STREQUAL "bin;share")
    message(FATAL_ERROR "the ptasm component installed more than bin/ and share/: ${top}")
endif()

# The installed script runs as it is, and with no arguments prints its usage.
execute_process(COMMAND "${register}" RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE errors)
if(result EQUAL 0 OR NOT "${out}${errors}" MATCHES "Usage: register_qemu.py QEMU_SOURCE PTSIM_DIR NAME BESIDE")
    message(FATAL_ERROR "the installed register_qemu.py didn't print its usage (${result}):\n${out}${errors}")
endif()

# The developers' files stay out of the install; TESTCPU-0 (a test and demo file) stays in.
if(NOT EXISTS "${prefix}/share/ptasm/machines/TESTCPU-0.json")
    message(FATAL_ERROR "not installed: TESTCPU-0.json (a test and demo machine file)")
endif()
if(EXISTS "${prefix}/share/ptasm/machines/my-cpu.json")
    message(FATAL_ERROR "my-cpu.json (a developers' file) was installed")
endif()

# The installed folder: -v names the machine file it found.
execute_process(COMMAND "${installed}" "${SOURCE}" -m SAP-1 -f elf -o "${WORK}/out.o"
                RESULT_VARIABLE result ERROR_VARIABLE errors OUTPUT_QUIET)
if(NOT errors MATCHES "-m SAP-1 \\(${prefix}/share/ptasm/machines/SAP-1.json\\)")
    message(FATAL_ERROR "the installed ptasm didn't find SAP-1 in ${prefix}/share/ptasm/machines:\n${errors}")
endif()

# $PTASM_MACHINES first.
file(MAKE_DIRECTORY "${WORK}/mine")
file(COPY_FILE "${prefix}/share/ptasm/machines/SAP-1.json" "${WORK}/mine/SAP-1.json")
execute_process(COMMAND "${CMAKE_COMMAND}" -E env "PTASM_MACHINES=${WORK}/mine"
                        "${installed}" "${SOURCE}" -m SAP-1 -f elf -o "${WORK}/out.o"
                RESULT_VARIABLE result ERROR_VARIABLE errors OUTPUT_QUIET)
if(NOT errors MATCHES "-m SAP-1 \\(${WORK}/mine/SAP-1.json\\)")
    message(FATAL_ERROR "PTASM_MACHINES wasn't searched first:\n${errors}")
endif()

# The archive's README and the examples beside the machine files.
set(readme "${prefix}/share/doc/ptasm/README-linux.md")
foreach(file "${readme}" "${prefix}/share/ptasm/examples/SAP-1.asm" "${prefix}/share/ptasm/examples/RV32I.asm")
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "not installed: ${file}")
    endif()
endforeach()
file(READ "${readme}" text)
string(FIND "${text}" "${VERSION}" at)
if(at LESS 0 OR text MATCHES "@PTASM_VERSION@")
    message(FATAL_ERROR "README-linux.md doesn't name the version ${VERSION}, or is not filled in")
endif()
string(FIND "${text}" "](https://github.com/northern-developer/Potassium/blob/v${VERSION}/" at)
if(at LESS 0)
    message(FATAL_ERROR "README-linux.md links nothing at the release's tag")
endif()
string(REPLACE "](https://" "" others "${text}")
string(FIND "${others}" "](" at)
if(NOT at LESS 0)
    string(SUBSTRING "${others}" ${at} 60 where)
    message(FATAL_ERROR "README-linux.md has a link that is not absolute: ${where}")
endif()

# The installed examples assemble with the installed ptasm.
execute_process(COMMAND "${installed}" "${prefix}/share/ptasm/examples/SAP-1.asm" -m SAP-1 -f bin
                        -o "${WORK}/sap1.bin"
                RESULT_VARIABLE result ERROR_VARIABLE errors OUTPUT_QUIET)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "the installed SAP-1 example failed (${result}):\n${errors}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${WORK}/sap1.bin" "${GOLDEN}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "the installed SAP-1 example's bytes differ from ${GOLDEN}")
endif()
execute_process(COMMAND "${installed}" "${prefix}/share/ptasm/examples/RV32I.asm" -m RV32I -f elf
                        -o "${WORK}/rv32i.o"
                RESULT_VARIABLE result ERROR_VARIABLE errors OUTPUT_QUIET)
if(NOT result EQUAL 0 OR errors MATCHES "error")
    message(FATAL_ERROR "the installed RV32I example failed (${result}):\n${errors}")
endif()

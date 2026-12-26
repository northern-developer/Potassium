# Fails when an installed binary holds a path of the machine that built it
# (plan 0.3:E21.T76): the configured source or build directory, or /home/.
# Installs the build, stripped as the release archive is, into a scratch prefix, or checks -D PREFIX when given
# (an unpacked release archive).
# -D BUILD_DIR, SOURCE_DIR, WORK; optionally PREFIX.

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

if(NOT PREFIX)
    file(REMOVE_RECURSE "${WORK}")
    set(PREFIX "${WORK}/prefix")
    execute_process(COMMAND "${CMAKE_COMMAND}" --install "${BUILD_DIR}" --strip --component ptasm --prefix "${PREFIX}"
                    RESULT_VARIABLE result OUTPUT_QUIET ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "cmake --install failed (${result}):\n${errors}")
    endif()
endif()

find_program(STRINGS strings REQUIRED)
find_program(GREP grep REQUIRED)
set(found "")
foreach(name ptasm ptbsp ptsim)
    set(binary "${PREFIX}/bin/${name}")
    if(NOT EXISTS "${binary}")
        message(FATAL_ERROR "not installed: ${binary}")
    endif()
    # grep exits 1 when nothing matches, so the text is the result.
    execute_process(COMMAND "${STRINGS}" -a "${binary}"
                    COMMAND "${GREP}" -F -e "${SOURCE_DIR}" -e "${BUILD_DIR}" -e /home/
                    OUTPUT_VARIABLE matches ERROR_VARIABLE errors)
    if(matches)
        string(SUBSTRING "${matches}" 0 300 matches)
        string(APPEND found "\n  ${name}: ${matches}")
    endif()
endforeach()
if(found)
    message(FATAL_ERROR "an installed binary holds a path of the build machine:${found}")
endif()

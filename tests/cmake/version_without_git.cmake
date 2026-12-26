# Fails when a tree without git cannot name its release (plan 0.3:E21.T79):
# the exported source, as `git archive HEAD` makes it, with a RELEASE file at
# its top, must build a ptasm whose objects name that release in their
# identity; without RELEASE the identity must say (unknown).
# Expects SOURCE_DIR (a git repository) and WORK (a scratch folder, cleared).

cmake_minimum_required(VERSION 3.24)  # a -P script sets its own policies

find_program(GIT git REQUIRED)
find_program(NINJA ninja REQUIRED)
find_program(GREP grep REQUIRED)
set(tree "${WORK}/tree")
set(tree_build "${WORK}/tree-build")
set(archive "${WORK}/source.tar")

# The scratch folder sits inside a repository: git must not find it (a tree
# outside git is what is under test).
set(ENV{GIT_CEILING_DIRECTORIES} "${WORK}")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${tree}")

execute_process(COMMAND "${GIT}" -C "${SOURCE_DIR}" archive --format=tar --output=${archive} HEAD
                RESULT_VARIABLE result ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "git archive failed (${result}):\n${errors}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${archive}"
                WORKING_DIRECTORY "${tree}" RESULT_VARIABLE result ERROR_VARIABLE errors)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "unpacking the archive failed (${result}):\n${errors}")
endif()
if(EXISTS "${tree}/.git")
    message(FATAL_ERROR "the archive holds a .git folder")
endif()

# The configure may need the dependency cache the source tree uses.
if(EXISTS "${SOURCE_DIR}/.cache")
    file(CREATE_LINK "${SOURCE_DIR}/.cache" "${tree}/.cache" SYMBOLIC)
endif()

function(configure_and_build expect)
    execute_process(COMMAND "${CMAKE_COMMAND}" -S "${tree}" -B "${tree_build}" -G Ninja -DBUILD_TESTING=OFF
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "configure failed (${result}):\n${out}${errors}")
    endif()
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${tree_build}" --target ptasm -j 2
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "build failed (${result}):\n${out}${errors}")
    endif()
    set(binary "${tree_build}/ptasm")
    if(NOT EXISTS "${binary}")
        set(binary "${tree_build}/bin/ptasm")
    endif()
    if(NOT EXISTS "${binary}")
        message(FATAL_ERROR "no ptasm binary under ${tree_build}")
    endif()
    # The output's identity names the release (SPEC-OUT-15): the listing's first
    # line, in plain text (the S0 header is hex-coded). SAP-1 has no ELF block.
    execute_process(COMMAND "${binary}" -m SAP-1 -f srec -o "${WORK}/${expect}.srec" --list=${WORK}/${expect}.lst "${tree}/examples/SAP-1.asm"
                    RESULT_VARIABLE result OUTPUT_VARIABLE out ERROR_VARIABLE errors)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "ptasm failed to assemble SAP-1 (${result}):\n${out}${errors}")
    endif()
    # grep exits 1 when nothing matches, so the text is the result.
    execute_process(COMMAND "${GREP}" -a -c -F "(${expect})" "${WORK}/${expect}.lst"
                    OUTPUT_VARIABLE count RESULT_VARIABLE result OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT count GREATER 0)
        message(FATAL_ERROR "the object should name (${expect}) in its identity")
    endif()
endfunction()

file(WRITE "${tree}/RELEASE" "v9.9.9\n")
configure_and_build("v9.9.9")

file(REMOVE "${tree}/RELEASE")
configure_and_build("unknown")

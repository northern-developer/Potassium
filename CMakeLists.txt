cmake_minimum_required(VERSION 3.24)

include(cmake/CPM.cmake)

CPMAddPackage("gh:stlab/cpp-library@5.7.0")
include(${cpp-library_SOURCE_DIR}/cpp-library.cmake)

cpp_library_enable_dependency_tracking()
# The release version, set here; ptasm --version reports it.
set(PTASM_VERSION 0.3.4)
project(ptasm-core VERSION ${PTASM_VERSION} LANGUAGES CXX)

# ptasm writes with std::format, which a compiler's library has from GCC 13
# and Clang 17 (plan 0.3:E25.T72): checked here, before anything is fetched,
# so an older one stops with that, not with a compile error midway.
include(CheckCXXSourceCompiles)
# C++20 for the check alone, as the targets ask for it; nothing else is changed.
set(ptasm_standard_set FALSE)
if(DEFINED CMAKE_CXX_STANDARD)
    set(ptasm_standard_set TRUE)
    set(ptasm_standard_before "${CMAKE_CXX_STANDARD}")
endif()
set(CMAKE_CXX_STANDARD 20)
check_cxx_source_compiles([=[
#include <format>
int main() { return std::format("{}", 1).size() == 1 ? 0 : 1; }
]=] PTASM_HAS_STD_FORMAT)
if(ptasm_standard_set)
    set(CMAKE_CXX_STANDARD "${ptasm_standard_before}")
else()
    unset(CMAKE_CXX_STANDARD)
endif()
if(NOT PTASM_HAS_STD_FORMAT)
    message(FATAL_ERROR "ptasm needs std::format, which ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} "
                        "doesn't have: GCC 13 or newer, or Clang 17 or newer, is needed (tested: GCC 13 and 15, "
                        "Clang 21)")
endif()
# cpp-library otherwise takes its version from the latest git tag.
set(CPP_LIBRARY_VERSION ${PTASM_VERSION})
include(CTest)

# ptasm stores immediates/addresses/encoded field values in int64_t
# via fixed-width types (std::strtoull, int64_t, uint64_t) rather than
# anything tied to the platform's native word size -- so this isn't a
# hard correctness requirement, just a documented assumption: ptasm has
# only been built and tested on 64-bit targets. Warn, don't block the
# build, on anything narrower.
if(CMAKE_SIZEOF_VOID_P LESS 8)
    message(WARNING
        "ptasm is being configured for a ${CMAKE_SIZEOF_VOID_P}-byte-pointer "
        "(< 64-bit) target architecture. Its immediate/address storage uses "
        "fixed-width 64-bit types regardless, so this should still work, but "
        "it has never actually been built or tested on anything narrower "
        "than 64-bit -- treat this as untested, not unsupported.")
endif()

# cpp-library's package export (find_package(ptasm)) stays off: ptasm
# installs as a tool, and its libraries are linked statically inside the
# project (plan 0.2:E5.A3).
option(PTASM_INSTALL "Install ptasm-core as a CMake package" OFF)
cpp_library_setup(
    DESCRIPTION "ptasm core library"
    NAMESPACE ptasm
    HEADERS assembler/Assembler.h assembler/Encoder.h cpu/Form.h assembler/SourceStatement.h assembler/SymbolTable.h assembler/Layout.h assembler/OperandClassifier.h assembler/AsmParser.h assembler/Bom.h writers/ObjectWriter.h writers/BinWriter.h writers/IntelHexWriter.h writers/SRecordWriter.h
            assembler/Diagnostics.h assembler/SyntaxErrorListener.h cpu/InstructionSet.h
            writers/ListingWriter.h writers/ElfWriter.h writers/RecordWriter.h cpu/Machine.h cpu/Cpu.h assembler/Syntax.h cli/Formats.h cli/Cli.h cli/Identity.h
    SOURCES assembler/Assembler.cpp assembler/Encoder.cpp assembler/SymbolTable.cpp assembler/Layout.cpp assembler/OperandClassifier.cpp assembler/AsmParser.cpp assembler/GasDirectives.cpp assembler/Includes.cpp writers/BinWriter.cpp writers/IntelHexWriter.cpp writers/SRecordWriter.cpp writers/RecordWriter.cpp writers/ListingWriter.cpp
            writers/ElfWriter.cpp writers/DwarfWriter.cpp cli/Formats.cpp cli/Cli.cpp cli/Identity.cpp cli/Settings.cpp writers/ObjectWriter.cpp
    TESTS test_examples.cpp test_source.cpp test_encoding.cpp test_elf.cpp test_errors.cpp test_frames.cpp
          test_instruction_set.cpp test_cli.cpp test_diagnostics.cpp test_machine_file.cpp test_semantics.cpp
    REQUIRES_CPP_VERSION 20
    # The API documentation (plan 0.2:E13.A8): libptasm's headers, the
    # interface the other tools link; every declaration documented, or the
    # docs build fails (WARN_AS_ERROR, from cpp-library's template).
    DOCS_OPTIONS
        # The headers the tools share (plan 0.3:E07.T73), with docs/API.md as
        # the front page; paths shown from the source tree, not this machine.
        "INPUT = ${CMAKE_CURRENT_SOURCE_DIR}/docs/API.md ${CMAKE_CURRENT_SOURCE_DIR}/include/ptasm/cpu ${CMAKE_CURRENT_SOURCE_DIR}/include/ptasm/util ${CMAKE_CURRENT_SOURCE_DIR}/include/ptasm/writers/Labels.h ${CMAKE_CURRENT_SOURCE_DIR}/include/ptasm/assembler/Diagnostics.h"
        "USE_MDFILE_AS_MAINPAGE = ${CMAKE_CURRENT_SOURCE_DIR}/docs/API.md"
        "PROJECT_NAME = libptasm"
        "PROJECT_BRIEF = \"The machine, system and board files, read and checked, for ptasm's tools\""
        "FULL_PATH_NAMES = YES"
        "STRIP_FROM_PATH = ${CMAKE_CURRENT_SOURCE_DIR}"
        "STRIP_FROM_INC_PATH = ${CMAKE_CURRENT_SOURCE_DIR}/include"
        # Written into docs/doxygen/ (git-ignored); docs/index.html opens it.
        "OUTPUT_DIRECTORY = ${CMAKE_CURRENT_SOURCE_DIR}/docs/doxygen"
        "HTML_OUTPUT = ."
        # The template's layout without the index groups ptasm has no pages for.
        "LAYOUT_FILE = ${CMAKE_CURRENT_SOURCE_DIR}/docs/DoxygenLayout.xml"
)

CPMAddPackage("gh:nlohmann/json@3.12.0")
CPMAddPackage("gh:CLIUtils/CLI11@2.7.2")
CPMAddPackage(
    GITHUB_REPOSITORY antlr/antlr4
    GIT_TAG 4.13.2
    SOURCE_SUBDIR runtime/Cpp
    # ANTLR's own runtime tests (and the googletest they fetch) aren't ptasm's;
    # ptasm links the static runtime only.
    OPTIONS "CMAKE_POLICY_VERSION_MINIMUM 3.5" "ANTLR_BUILD_CPP_TESTS OFF" "ANTLR_BUILD_SHARED OFF"
)

# libptasm: what reads and checks the machine file, shared by ptasm and,
# later, ptsim and ptllvm (plan 0.2:E5.A3). Linked statically.
add_library(ptasm-lib STATIC src/cpu/Cpu.cpp src/cpu/Form.cpp src/cpu/InstructionSet.cpp src/cpu/MachineFile.cpp
                             src/cpu/MachineGrammar.cpp src/cpu/Semantics.cpp src/cpu/Abi.cpp src/cpu/FormsJson.cpp src/cpu/TidyMachine.cpp src/cpu/SystemFile.cpp
                             src/cpu/BoardFile.cpp src/cpu/MachineFiles.cpp
                             src/cpu/Reading.cpp src/cpu/FileKind.cpp src/util/Text.cpp src/util/Files.cpp
                             src/assembler/Diagnostics.cpp)
add_library(ptasm::lib ALIAS ptasm-lib)
set_target_properties(ptasm-lib PROPERTIES OUTPUT_NAME ptasm)
target_compile_features(ptasm-lib PUBLIC cxx_std_20)
target_include_directories(ptasm-lib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(ptasm-lib PUBLIC nlohmann_json::nlohmann_json)
option(PTASM_SOURCE_TREE_LOOKUP "A bare -m name is also looked up in the source tree's machines/ (a path compiled into the binaries; off for a release build)" ON)
target_compile_definitions(ptasm-lib PRIVATE PTASM_VERSION="${PTASM_VERSION}")
# MachineFiles.cpp's last folder for a bare name: <source>/machines/. Off in
# the release preset, so an installed binary holds no path of the build
# machine (plan 0.3:E21.T76).
if(PTASM_SOURCE_TREE_LOOKUP)
    target_compile_definitions(ptasm-lib PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()
target_link_libraries(ptasm-core PUBLIC ptasm-lib)

target_link_libraries(ptasm-core PRIVATE nlohmann_json::nlohmann_json)
target_link_libraries(ptasm-core PRIVATE CLI11::CLI11)
target_compile_definitions(ptasm-core PRIVATE PTASM_VERSION="${PTASM_VERSION}")

# The commit the source tree is at, for ptasm's identity in its output (plan
# 0.2:E14.A6): "unknown" outside git. CMake configures again when HEAD moves,
# so a new commit is never named by an old build. Only Identity.cpp sees it.
set(PTASM_COMMIT "unknown")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_CURRENT_SOURCE_DIR}" rev-parse --short=12 HEAD
                    OUTPUT_VARIABLE git_commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE git_result)
    if(git_result EQUAL 0 AND git_commit)
        set(PTASM_COMMIT "g${git_commit}")
        foreach(git_file IN ITEMS HEAD packed-refs)
            execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_CURRENT_SOURCE_DIR}" rev-parse --path-format=absolute --git-path ${git_file}
                            OUTPUT_VARIABLE git_path OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
            if(git_path AND EXISTS "${git_path}")
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${git_path}")
            endif()
        endforeach()
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_CURRENT_SOURCE_DIR}" symbolic-ref -q HEAD
                        OUTPUT_VARIABLE git_ref OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(git_ref)
            execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_CURRENT_SOURCE_DIR}" rev-parse --path-format=absolute --git-path ${git_ref}
                            OUTPUT_VARIABLE git_path OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
            if(git_path AND EXISTS "${git_path}")
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${git_path}")
            endif()
        endif()
    endif()
endif()
# Outside git (no git, or not a repository), the exported tree's RELEASE file
# names the release in its first line (plan 0.3:E21.T79). Git wins where it works.
if(PTASM_COMMIT STREQUAL "unknown")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/RELEASE")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/RELEASE")
        file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/RELEASE" ptasm_release LIMIT_COUNT 1)
        string(STRIP "${ptasm_release}" ptasm_release)
        if(ptasm_release)
            set(PTASM_COMMIT "${ptasm_release}")
        endif()
    endif()
endif()
set_source_files_properties(src/cli/Identity.cpp PROPERTIES COMPILE_DEFINITIONS "PTASM_COMMIT=\"${PTASM_COMMIT}\"")
if(BUILD_TESTING)
    target_compile_definitions(test_cli PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
                                                PTASM_VERSION="${PTASM_VERSION}")
    if(PTASM_SOURCE_TREE_LOOKUP)
        target_compile_definitions(test_cli PRIVATE PTASM_SOURCE_TREE_LOOKUP)
    endif()
    # The pipeline tests, one per area, all through tests/harness.h.
    foreach(pipelineTest test_examples test_source test_encoding test_elf test_errors test_frames)
        target_link_libraries(${pipelineTest} PRIVATE nlohmann_json::nlohmann_json)
        target_compile_definitions(${pipelineTest} PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    endforeach()
    target_link_libraries(test_instruction_set PRIVATE nlohmann_json::nlohmann_json)
    target_compile_definitions(test_instruction_set PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endif()

# --- CLI and repo checks (ctest). Each needs tools that may be missing; it is
# registered only when they're all found. ---

# The tools, found once.
find_program(PTASM_VALGRIND NAMES valgrind)
find_program(PTASM_LINK_CC NAMES cc gcc clang) # the system C compiler, for the PIE
find_program(PTASM_CLANG NAMES clang)
find_program(PTASM_LD NAMES ld)
find_program(PTASM_LLD NAMES ld.lld)
find_program(PTASM_OBJDUMP NAMES objdump)
find_program(PTASM_LLVM_NM NAMES llvm-nm)
find_program(PTASM_LLVM_OBJDUMP NAMES llvm-objdump)
find_program(PTASM_LLVM_DWARFDUMP NAMES llvm-dwarfdump)
find_program(PTASM_READELF NAMES readelf)
# E8.T1's release tier: the example checks on every example.
option(PTASM_RELEASE_TESTS "Register the release-level tests (every example under Valgrind, determinism and ELF lint)" OFF)
# The three-way check, ctest -L qemu-model (plan 0.3:E18.T60), builds QEMU:
# registered with the release tests, or on its own with this.
option(PTASM_QEMU_MODEL "Register the three-way check: QEMU built with ptsim's target beside its own" OFF)
# QEMU's user-mode emulators run the RISC targets' linked programs. Set
# PTASM_QEMU_DIR to a QEMU build's folder (locally, e.g. in
# CMakeUserPresets.json); PATH is the fallback.
set(PTASM_QEMU_DIR "" CACHE PATH "Folder holding qemu-riscv32 and qemu-or1k (a QEMU build); PATH is the fallback")
find_program(PTASM_QEMU_RISCV32 NAMES qemu-riscv32 HINTS ${PTASM_QEMU_DIR})
find_program(PTASM_QEMU_OR1K NAMES qemu-or1k HINTS ${PTASM_QEMU_DIR})
find_program(PTASM_OR1K_GCC NAMES or1k-elf-gcc)
find_program(PTASM_OR1K_GDB NAMES or1k-elf-gdb)
# A GDB that takes RISC-V (plan 0.3:E18.T62's F13): the three-way check's
# and the debug tests' GDB sessions on RV32I.
find_program(PTASM_GDB NAMES gdb-multiarch riscv64-unknown-elf-gdb riscv32-unknown-elf-gdb)
find_program(PTASM_OR1K_LD NAMES or1k-elf-ld)
find_program(PTASM_OR1K_AS NAMES or1k-elf-as)
find_program(PTASM_OR1K_OBJCOPY NAMES or1k-elf-objcopy)
find_program(PTASM_OR1K_OBJDUMP NAMES or1k-elf-objdump)
find_program(PTASM_RISCV_GCC NAMES riscv64-unknown-elf-gcc riscv32-unknown-elf-gcc)
find_program(PTASM_RISCV_LD NAMES riscv64-unknown-elf-ld riscv32-unknown-elf-ld)
# 0.2:E11.T1's debugging tests: QEMU's system emulator (from PTASM_QEMU_DIR
# or PATH), Renode (its launcher, given as PTASM_RENODE) and LLDB.
find_program(PTASM_QEMU_SYSTEM_RISCV32 NAMES qemu-system-riscv32 HINTS ${PTASM_QEMU_DIR})
find_program(PTASM_QEMU_SYSTEM_OR1K NAMES qemu-system-or1k HINTS ${PTASM_QEMU_DIR})
find_program(PTASM_RENODE NAMES renode)
find_program(PTASM_LLDB NAMES lldb)
# Verilator 5, for the RTL references (plan 0.3:E20.T93).
find_program(PTASM_VERILATOR NAMES verilator)
# rtl-i386's two models, each a clone at the commit tests/rtl/ao486/build.py
# names (plan 0.3:E20.T104).
set(PTASM_AO486_SOURCE "" CACHE PATH "A clone of MiSTer-devel/ao486_MiSTer (ao486's RTL)")
set(PTASM_BOCHS486_SOURCE "" CACHE PATH "A clone of alfikpl/ao486 (its bochs486)")
find_program(PTASM_LLVM_OBJCOPY NAMES llvm-objcopy)
find_program(PTASM_RISCV_AS NAMES riscv64-unknown-elf-as riscv32-unknown-elf-as)
find_program(PTASM_RISCV_OBJCOPY NAMES riscv64-unknown-elf-objcopy riscv32-unknown-elf-objcopy)
find_program(PTASM_RISCV_OBJDUMP NAMES riscv64-unknown-elf-objdump riscv32-unknown-elf-objdump)
# 0.2:E2.T1's reference for clang's output: llvm-mc.
find_program(PTASM_LLVM_MC NAMES llvm-mc llvm-mc-21)
find_package(Python3 COMPONENTS Interpreter)
# The Renode target's build (plan 0.3:E19.T25): a Renode source tree (with
# its submodules), whose tlib the target is built in a copy of; QEMU's
# decodetree script makes the decoder. Not registered without both.
set(PTASM_RENODE_SOURCE "" CACHE PATH "A Renode source tree (v1.17.0, submodules in), for ptsim-renode-build; empty: the test isn't registered")
set(PTASM_RENODE_PORTABLE "" CACHE PATH "A portable Renode's folder (its renode launcher and platform-lib/, the Renode source's version), copied for ptsim-renode-run; empty: the test isn't registered")

# ptsim's decoder checks (plan 0.3:E18.T57): QEMU's source tree, for its
# scripts/decodetree.py and its own OR1K decoder. PTASM_QEMU_DIR's parent
# is tried, a build folder being inside its source tree.
set(PTASM_QEMU_SOURCE_DIR "" CACHE PATH "A QEMU source tree, for ptsim's decoder checks; PTASM_QEMU_DIR's parent is tried")
find_file(PTASM_QEMU_DECODETREE decodetree.py
          PATHS ${PTASM_QEMU_SOURCE_DIR}/scripts ${PTASM_QEMU_DIR}/../scripts NO_DEFAULT_PATH)
find_file(PTASM_QEMU_OR1K_DECODE insns.decode
          PATHS ${PTASM_QEMU_SOURCE_DIR}/target/or1k ${PTASM_QEMU_DIR}/../target/or1k NO_DEFAULT_PATH)
set(PTASM_ON_X86_64 OFF)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    set(PTASM_ON_X86_64 ON)
endif()
set(PTASM_LD_HAS_I386 OFF)
if(PTASM_LD)
    execute_process(COMMAND "${PTASM_LD}" -V OUTPUT_VARIABLE PTASM_LD_EMULATIONS ERROR_QUIET)
    if(PTASM_LD_EMULATIONS MATCHES "elf_i386")
        set(PTASM_LD_HAS_I386 ON)
    endif()
endif()
set(PTASM_CLANG_HAS_MSP430 OFF)
if(PTASM_CLANG)
    execute_process(COMMAND "${PTASM_CLANG}" -print-targets OUTPUT_VARIABLE PTASM_CLANG_TARGETS ERROR_QUIET)
    if(PTASM_CLANG_TARGETS MATCHES "msp430")
        set(PTASM_CLANG_HAS_MSP430 ON)
    endif()
endif()

# One tests/cmake/link_check.cmake check: NAME, MODE, the EXAMPLE (examples/<name>.asm
# and machines/<name>.json) and the tools it uses, as -D<VAR>=<path> pairs.
function(ptasm_link_check name mode example)
    set(defines "")
    foreach(tool IN LISTS ARGN)
        list(APPEND defines "-D${tool}")
    endforeach()
    add_test(NAME ${name}
             COMMAND ${CMAKE_COMMAND}
                     -DMODE=${mode}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/${example}.asm
                     -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/${example}.json
                     -DPROGRAM=${CMAKE_CURRENT_SOURCE_DIR}/tests/link/program.c
                     -DCALLER=${CMAKE_CURRENT_SOURCE_DIR}/tests/link/main.c
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}
                     ${defines}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/link_check.cmake)
endfunction()

if(BUILD_TESTING)
    # The real CLI must refuse to write output when there are errors, and
    # write it when -w has downgraded them to warnings.
    # The options only the binary shows: -p, --org, -v, -I's views, -g's
    # format check, stdout's order (plan 0.2:E13.T2).
    add_test(NAME cli-options
             COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-options
                     -DMACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/cli_options.cmake)
    # -f elf's .comment names ptasm's version, unless --no-ident (plan 0.2:E13.A5).
    # SPEC-CLI-21, SPEC-ELF-4, SPEC-OUT-5, SPEC-OUT-15, SPEC-LST-1
    add_test(NAME ident-rv32i
             COMMAND ${CMAKE_COMMAND}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/RV32I.asm
                     -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                     -DVERSION=${PTASM_VERSION} -DCOMMIT=${PTASM_COMMIT} -DMODEL=bare-metal
                     "-DFORMATS=elf$<SEMICOLON>listing"
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ident-rv32i
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/ident.cmake)
    # SPEC-CLI-21, SPEC-OUT-5, SPEC-OUT-15, SPEC-LST-1
    add_test(NAME ident-testcpu-0
             COMMAND ${CMAKE_COMMAND}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/TESTCPU-0.asm
                     -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/TESTCPU-0.json
                     -DVERSION=${PTASM_VERSION} -DCOMMIT=${PTASM_COMMIT} -DMODEL=
                     "-DFORMATS=srec$<SEMICOLON>hex$<SEMICOLON>listing$<SEMICOLON>elf"
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ident-testcpu-0
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/ident.cmake)
    # SPEC-CLI-5, SPEC-CLI-6, SPEC-CLI-9, SPEC-CLI-24, SPEC-CLI-25, SPEC-CLI-30, SPEC-CLI-33, SPEC-MF-36, SPEC-DIAG-4, SPEC-DIAG-13
    add_test(NAME cli-errors-block-output
             COMMAND ${CMAKE_COMMAND}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/TESTCPU-0-negative.asm
                     -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/TESTCPU-0.json
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/cli-errors-block-output
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/cli_errors_block_output.cmake)
    # A machine file that includes another assembles the same; -MD names both.
    # SPEC-CLI-24
    add_test(NAME machine-file-includes
             COMMAND ${CMAKE_COMMAND}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/RV32I.asm
                     -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/machine-file-includes
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/machine_file_includes.cmake)
    # Each example with an AT&T twin gives the same output from both.
    # SPEC-SRC-1, SPEC-SRC-2, SPEC-SRC-3, SPEC-EXPR-21
    add_test(NAME att-twins-match-intel
             COMMAND ${CMAKE_COMMAND}
                     -DPTASM=$<TARGET_FILE:ptasm>
                     -DEXAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples
                     -DDATA=${CMAKE_CURRENT_SOURCE_DIR}/machines
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/att-twins-match-intel
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/att_twins.cmake)

    # Valgrind on the run that exercises the most code: AMD64.asm to ELF64
    # plus a listing (parser, every operand mode the example uses,
    # relocations, both writers). It finds uninitialized reads, which ASan
    # doesn't; it can't run a sanitized binary.
    if(PTASM_VALGRIND AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        add_test(NAME valgrind-amd64-elf
                 COMMAND ${PTASM_VALGRIND} -q --error-exitcode=99 --leak-check=full --errors-for-leak-kinds=definite
                         $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/examples/AMD64.asm
                         -m ${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json -f elf
                         -o ${CMAKE_CURRENT_BINARY_DIR}/valgrind-amd64.o
                         -l ${CMAKE_CURRENT_BINARY_DIR}/valgrind-amd64.lst)
        # 49 seconds, the commit tier's longest test: at release only (plan
        # 0.3:E25.T70; `verify.sh` leaves the `release` label out otherwise).
        set_tests_properties(valgrind-amd64-elf PROPERTIES LABELS release)
    endif()

    # AMD64, the one target whose ELF output can be linked and run here: a PIE.
    if(PTASM_LINK_CC AND PTASM_ON_X86_64)
        ptasm_link_check(link-pie-amd64 pie AMD64 CC=${PTASM_LINK_CC} CLANG=${PTASM_CLANG})
    endif()
    # And clang's position-independent code as a shared library (plan 0.2:E2.A5).
    if(PTASM_LINK_CC AND PTASM_ON_X86_64 AND PTASM_CLANG)
        ptasm_link_check(link-shared-amd64 shared AMD64 CC=${PTASM_LINK_CC} CLANG=${PTASM_CLANG})
    endif()
    # TESTCPU-0 (invented, e_machine 0) as ELFCLASS32 against its own -f bin.
    if(PTASM_OBJDUMP)
        ptasm_link_check(testcpu0-elf-matches-bin elf-vs-bin TESTCPU-0 OBJDUMP=${PTASM_OBJDUMP})
    endif()
    # i386: the ELFCLASS32 writer with REL relocations, linked with GNU ld and run.
    if(PTASM_CLANG AND PTASM_LD_HAS_I386 AND PTASM_ON_X86_64)
        ptasm_link_check(link-i386 i386 I386 CLANG=${PTASM_CLANG} LD=${PTASM_LD})
    endif()
    # MSP430: the ELFCLASS32 writer with LLVM's tools (nothing here runs MSP430 code).
    if(PTASM_CLANG_HAS_MSP430 AND PTASM_LLD AND PTASM_LLVM_NM AND PTASM_LLVM_OBJDUMP)
        ptasm_link_check(link-msp430 msp430 MSP430 CLANG=${PTASM_CLANG} LLD=${PTASM_LLD} NM=${PTASM_LLVM_NM}
                         OBJDUMP=${PTASM_LLVM_OBJDUMP})
    endif()

    # RV32I: linked statically with GNU ld and run under QEMU, against GCC.
    if(PTASM_RISCV_GCC AND PTASM_RISCV_LD AND PTASM_QEMU_RISCV32)
        # SPEC-ELF-27
        ptasm_link_check(link-rv32i rv32i RV32I GCC=${PTASM_RISCV_GCC} LD=${PTASM_RISCV_LD} QEMU=${PTASM_QEMU_RISCV32})
        # And GCC's position-independent code (plan 0.2:E2.A5).
        ptasm_link_check(link-pic-rv32i rv32i-pic RV32I GCC=${PTASM_RISCV_GCC} LD=${PTASM_RISCV_LD}
                         QEMU=${PTASM_QEMU_RISCV32})
    endif()
    # OR1K: big-endian ELF, linked statically with GNU ld and run under QEMU, against GCC.
    if(PTASM_OR1K_GCC AND PTASM_OR1K_LD AND PTASM_QEMU_OR1K)
        ptasm_link_check(link-or1k or1k OR1K GCC=${PTASM_OR1K_GCC} LD=${PTASM_OR1K_LD} QEMU=${PTASM_QEMU_OR1K})
        ptasm_link_check(link-pic-or1k or1k-pic OR1K GCC=${PTASM_OR1K_GCC} LD=${PTASM_OR1K_LD} QEMU=${PTASM_QEMU_OR1K})
    endif()
    # RV32I: every instruction form against GNU as, byte for byte.
    if(PTASM_RISCV_AS AND PTASM_RISCV_OBJCOPY)
        add_test(NAME isa-rv32i
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/RV32I-all.asm
                         -DAS=${PTASM_RISCV_AS}
                         "-DAS_FLAGS=-march=rv32i_zicsr_zifencei$<SEMICOLON>-mabi=ilp32$<SEMICOLON>-mno-relax"
                         -DOBJCOPY=${PTASM_RISCV_OBJCOPY}
                         -DREGISTER_PREFIX=x
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isa-rv32i
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
    endif()
    # The same against llvm-mc (plan 0.2:E3.A14).
    if(PTASM_LLVM_MC AND PTASM_RISCV_OBJCOPY)
        add_test(NAME isa-rv32i-llvm-mc
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/RV32I-all.asm
                         -DAS=${PTASM_LLVM_MC}
                         "-DAS_FLAGS=-triple=riscv32$<SEMICOLON>-mattr=+zicsr,+zifencei,-relax$<SEMICOLON>-filetype=obj"
                         -DOBJCOPY=${PTASM_RISCV_OBJCOPY}
                         -DREGISTER_PREFIX=x
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isa-rv32i-llvm-mc
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
    endif()

    # RV32I's M extension (plan 0.3:E20.T28), ptasm given the model that has
    # it, against both assemblers for rv32im.
    foreach(reference IN ITEMS as llvm-mc)
        if(reference STREQUAL "as")
            set(name isa-rv32i-m)
            set(tool ${PTASM_RISCV_AS})
            set(flags "-march=rv32im$<SEMICOLON>-mabi=ilp32$<SEMICOLON>-mno-relax")
        else()
            set(name isa-rv32i-m-llvm-mc)
            set(tool ${PTASM_LLVM_MC})
            set(flags "-triple=riscv32$<SEMICOLON>-mattr=+m,-relax$<SEMICOLON>-filetype=obj")
        endif()
        if(tool AND PTASM_RISCV_OBJCOPY)
            add_test(NAME ${name}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             -DMODEL=virt
                             -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/RV32I-m.asm
                             -DAS=${tool}
                             "-DAS_FLAGS=${flags}"
                             -DOBJCOPY=${PTASM_RISCV_OBJCOPY}
                             -DREGISTER_PREFIX=x
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
        endif()
    endforeach()

    # RV32I's ibex model against both references (0.3:E20.T30).
    foreach(reference as llvm-mc)
        set(name isa-rv32i-ibex-${reference})
        if(reference STREQUAL "as")
            set(tool ${PTASM_RISCV_AS})
            set(flags "-march=rv32imc_zicsr_zifencei$<SEMICOLON>-mabi=ilp32$<SEMICOLON>-mno-relax")
        else()
            set(tool ${PTASM_LLVM_MC})
            set(flags "-triple=riscv32$<SEMICOLON>-mattr=+m,+c,+zifencei,-relax$<SEMICOLON>-filetype=obj")
        endif()
        if(tool AND PTASM_RISCV_OBJCOPY)
            add_test(NAME ${name}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             -DMODEL=ibex
                             -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/RV32I-ibex.asm
                             -DAS=${tool}
                             "-DAS_FLAGS=${flags}"
                             -DOBJCOPY=${PTASM_RISCV_OBJCOPY}
                             -DREGISTER_PREFIX=x
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
        endif()
    endforeach()

    # OR1K: every ORBIS32 Class I instruction against GNU as, byte for byte.
    if(PTASM_OR1K_AS AND PTASM_OR1K_OBJCOPY)
        add_test(NAME isa-or1k
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/OR1K-class1.asm
                         -DAS=${PTASM_OR1K_AS}
                         -DOBJCOPY=${PTASM_OR1K_OBJCOPY}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isa-or1k
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
    endif()

    # The "c" model's bytes against llvm-mc, and its objects linked (0.3:E20.T106).
    find_program(PTASM_LLVM_READELF NAMES llvm-readelf llvm-readelf-21)
    find_program(PTASM_LLVM_OBJCOPY NAMES llvm-objcopy llvm-objcopy-21)
    if(Python3_FOUND AND PTASM_LLVM_MC AND PTASM_LLVM_OBJCOPY AND PTASM_LLVM_READELF AND PTASM_LLD)
        add_test(NAME rv32i-c-llvm
                 COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/riscv_c.py $<TARGET_FILE:ptasm>
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json ${PTASM_LLVM_MC} ${PTASM_LLVM_OBJCOPY}
                         ${PTASM_LLVM_READELF} ${PTASM_LLD} ${CMAKE_CURRENT_BINARY_DIR}/rv32i-c-llvm
                         $<$<BOOL:${PTASM_RISCV_AS}>:${PTASM_RISCV_AS}>)
    endif()
    # ptsim's 16-bit decoder against QEMU's own (plan 0.3:E20.T96): every C
    # form, as ptasm writes it.
    find_file(PTASM_QEMU_RISCV_DECODE16 insn16.decode
              PATHS ${PTASM_QEMU_SOURCE_DIR}/target/riscv ${PTASM_QEMU_DIR}/../target/riscv NO_DEFAULT_PATH)
    if(PTASM_QEMU_RISCV_DECODE16 AND Python3_FOUND)
        add_test(NAME ptsim-decode-qemu-rv32c
                 COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DPTSIM=$<TARGET_FILE:ptsim>
                         -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DQEMU_DECODE=${PTASM_QEMU_RISCV_DECODE16}
                         -DPython3_EXECUTABLE=${Python3_EXECUTABLE} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ptsim-decode-rv32c
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/decode_c.cmake)
        set_tests_properties(ptsim-decode-qemu-rv32c PROPERTIES LABELS "ptsim;qemu")
    endif()

    # The semantics tester (0.2:E5.T1): programs run from each machine
    # file's micro-ops, and programs that must fail.
    if(Python3_FOUND)
        foreach(cpu IN ITEMS rv32i or1k testcpu-0)
            string(TOUPPER ${cpu} machine)
            # SPEC-SEM-3, SPEC-SEM-4, SPEC-SEM-6, SPEC-SEM-7, SPEC-SEM-12, SPEC-SEM-17, SPEC-SEM-30, SPEC-SEM-31
            add_test(NAME semantics-${cpu}
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/ptsem.py
                             $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                             ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu})
            # SPEC-SEM-17
            add_test(NAME semantics-${cpu}-fail
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/ptsem.py
                             $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                             ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-fail --steps 1000 --fail)
            set_tests_properties(semantics-${cpu} semantics-${cpu}-fail PROPERTIES LABELS semantics)
            # SPEC-SEM-30: where a reference emulator departs from the spec
            # (plan 0.3:E18.T19), the spec's results; ptsim-qemu-model checks
            # each departure under QEMU.
            if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-known)
                add_test(NAME semantics-${cpu}-known
                         COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/ptsem.py
                                 $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-known)
                set_tests_properties(semantics-${cpu}-known PROPERTIES LABELS semantics)
            endif()
            # The 16-bit forms (RV32I's c): a folder of their own.
            if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-c)
                add_test(NAME semantics-${cpu}-c
                         COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/ptsem.py
                                 $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-c)
                set_tests_properties(semantics-${cpu}-c PROPERTIES LABELS semantics)
            endif()
            # The same programs under QEMU's system emulator: its state
            # at the end must equal the tester's.
            set(qemu "")
            if(cpu STREQUAL "rv32i")
                set(qemu ${PTASM_QEMU_SYSTEM_RISCV32})
                set(board riscv-virt)
            elseif(cpu STREQUAL "or1k")
                set(qemu ${PTASM_QEMU_SYSTEM_OR1K})
                set(board or1k-virt)
            endif()
            if(qemu)
                # SPEC-SEM-7, SPEC-SEM-18, SPEC-SEM-30, SPEC-SEM-31
                add_test(NAME semantics-qemu-${cpu}
                         COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/qemu_check.py
                                 $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                                 ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu} ${qemu}
                                 ${CMAKE_CURRENT_SOURCE_DIR}/machines/${board}.board.json)
                set_tests_properties(semantics-qemu-${cpu} PROPERTIES LABELS "semantics;qemu" TIMEOUT 300)
                if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-c)
                    add_test(NAME semantics-qemu-${cpu}-c
                             COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/qemu_check.py
                                     $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/${machine}.json
                                     ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${cpu}-c ${qemu}
                                     ${CMAKE_CURRENT_SOURCE_DIR}/machines/${board}.board.json)
                    set_tests_properties(semantics-qemu-${cpu}-c PROPERTIES LABELS "semantics;qemu" TIMEOUT 300)
                endif()
            endif()
        endforeach()
        # Ibex's programs (0.3:E20.T30): folders of their own, as its CSRs and
        # reset values aren't the other CPUs'. The known ones are where QEMU's
        # lowrisc-ibex departs from Ibex's documentation.
        foreach(folder IN ITEMS rv32i-ibex rv32i-ibex-known)
            string(REPLACE "rv32i-" "semantics-rv32i-" name ${folder})
            add_test(NAME ${name}
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/ptsem.py
                             $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/${folder})
            set_tests_properties(${name} PROPERTIES LABELS semantics)
        endforeach()
        if(PTASM_QEMU_SYSTEM_RISCV32)
            add_test(NAME semantics-qemu-rv32i-ibex
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/qemu_check.py
                             $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/rv32i-ibex ${PTASM_QEMU_SYSTEM_RISCV32}
                             ${CMAKE_CURRENT_SOURCE_DIR}/machines/riscv-virt.board.json)
            set_tests_properties(semantics-qemu-rv32i-ibex PROPERTIES LABELS "semantics;qemu" TIMEOUT 300)
        endif()
    endif()

    # The RV32I programs on Sail, RISC-V's formal specification, a fourth
    # reference (plan 0.3:E20.T110): downloaded and run, never part of
    # ptasm. The plant checks that the check catches a wrong rule.
    find_program(PTASM_SAIL_RISCV NAMES sail_riscv_sim)
    if(Python3_FOUND AND PTASM_SAIL_RISCV)
        set(sail_check ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/sail_check.py
                       $<TARGET_FILE:ptasm> ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json ${PTASM_SAIL_RISCV}
                       ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/rv32i
                       ${CMAKE_CURRENT_SOURCE_DIR}/tests/semantics/rv32i-known)
        # SPEC-SEM-7, SPEC-SEM-18, SPEC-SEM-30, SPEC-SEM-31
        add_test(NAME ptsim-sail COMMAND ${sail_check})
        add_test(NAME ptsim-sail-plant COMMAND ${sail_check} --plant)
        set_tests_properties(ptsim-sail ptsim-sail-plant PROPERTIES LABELS "ptsim;sail" TIMEOUT 300)
    endif()

    # MSP430's semantics against its RTL reference (0.3:E20.T103): each
    # program runs on the semantics tester, on openMSP430 under Verilator 5
    # and on Renode's CPU.MSP430X, instruction by instruction.
    set(PTASM_OPENMSP430_SOURCE "" CACHE PATH "A clone of openMSP430 at 92c883a, for rtl-msp430")
    if(Python3_FOUND AND PTASM_OPENMSP430_SOURCE AND PTASM_VERILATOR AND PTASM_RENODE AND PTASM_LLD)
        add_test(NAME rtl-msp430
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/rtl/rtl_msp430.py
                         --ptasm $<TARGET_FILE:ptasm> --machine ${CMAKE_CURRENT_SOURCE_DIR}/machines/MSP430.json
                         --verilator ${PTASM_VERILATOR} --source ${PTASM_OPENMSP430_SOURCE}
                         --renode ${PTASM_RENODE} --ld ${PTASM_LLD} --work ${CMAKE_CURRENT_BINARY_DIR}/rtl-msp430)
        set_tests_properties(rtl-msp430 PROPERTIES LABELS "rtl;msp430" TIMEOUT 600)
    else()
        message(STATUS "rtl-msp430 left out: it needs PTASM_OPENMSP430_SOURCE, PTASM_VERILATOR, Renode and ld.lld")
    endif()

    # ptasm's cost grows linearly with the source: 4N blocks of code cost
    # about 4 times N blocks, by callgrind's instruction count.
    if(PTASM_RELEASE_TESTS AND Python3_FOUND AND PTASM_VALGRIND AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        add_test(NAME perf-scaling-rv32i
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/perf/scaling.py
                         $<TARGET_FILE:ptasm> ${PTASM_VALGRIND} ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json)
        set_tests_properties(perf-scaling-rv32i PROPERTIES LABELS "release;perf" TIMEOUT 1800)
    endif()

    # The machine files' "abi" blocks against each CPU's GCC (0.2:E5.T1).
    if(Python3_FOUND AND PTASM_RISCV_GCC AND PTASM_RISCV_OBJDUMP)
        # SPEC-SEM-15
        add_test(NAME abi-rv32i
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/abi/check-abi.py
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json ${PTASM_RISCV_GCC} ${PTASM_RISCV_OBJDUMP}
                         -march=rv32i -mabi=ilp32)
        set_tests_properties(abi-rv32i PROPERTIES LABELS abi)
    endif()
    if(Python3_FOUND AND PTASM_OR1K_GCC AND PTASM_OR1K_OBJDUMP)
        # SPEC-SEM-15
        add_test(NAME abi-or1k
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/abi/check-abi.py
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json ${PTASM_OR1K_GCC} ${PTASM_OR1K_OBJDUMP})
        set_tests_properties(abi-or1k PROPERTIES LABELS abi)
    endif()

    # Compiler input (0.2:E2.T1): the same source through ptasm and
    # ptasm's I386 bytes on ao486 (RTL) and Bochs in lockstep, and against
    # llvm-mc's; the second test plants a wrong byte and needs it caught
    # (plan 0.3:E20.T104).
    if(PTASM_VERILATOR AND PTASM_AO486_SOURCE AND PTASM_BOCHS486_SOURCE AND Python3_FOUND
       AND PTASM_LLVM_MC AND PTASM_LLD AND PTASM_LLVM_OBJCOPY AND PTASM_LLVM_OBJDUMP)
        foreach(name IN ITEMS rtl-i386 rtl-i386-plant)
            set(plant)
            if(name STREQUAL "rtl-i386-plant")
                set(plant --plant)
            endif()
            add_test(NAME ${name}
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/rtl/ao486/run.py
                             --ptasm $<TARGET_FILE:ptasm> --llvm-mc ${PTASM_LLVM_MC}
                             --ld ${PTASM_LLD} --objcopy ${PTASM_LLVM_OBJCOPY}
                             --objdump ${PTASM_LLVM_OBJDUMP} --verilator ${PTASM_VERILATOR}
                             --ao486 ${PTASM_AO486_SOURCE} --bochs ${PTASM_BOCHS486_SOURCE}
                             --work ${CMAKE_CURRENT_BINARY_DIR}/${name} ${plant})
            set_tests_properties(${name} PROPERTIES LABELS "rtl;i386" TIMEOUT 900 PROCESSORS 2)
        endforeach()
    else()
        message(STATUS "rtl-i386 left out: it needs PTASM_VERILATOR, PTASM_AO486_SOURCE, "
                       "PTASM_BOCHS486_SOURCE, llvm-mc, ld.lld, llvm-objcopy and llvm-objdump")
    endif()

    # llvm-mc, the objects compared as the Ticket's decision 3 defines.
    if(Python3_FOUND AND PTASM_LLVM_MC)
        # SPEC-DIR-4, SPEC-DIR-25, SPEC-DIR-26, SPEC-DIR-27, SPEC-DIR-28, SPEC-DIR-30, SPEC-ELF-3, SPEC-ELF-7, SPEC-LIM-6
        add_test(NAME compiler-directives-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/directives.s
                         -DLLVM_MC=${PTASM_LLVM_MC}
                         -DTRIPLE=x86_64-linux-gnu
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-directives-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
        set_tests_properties(compiler-directives-amd64 PROPERTIES LABELS compiler)
        # Branch relaxation (0.2:E3.T2): jumps at the edge of rel8's reach.
        # SPEC-SRC-18, SPEC-ENC-4, SPEC-ENC-5
        add_test(NAME compiler-relaxation-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/relaxation.s
                         -DLLVM_MC=${PTASM_LLVM_MC}
                         -DTRIPLE=x86_64-linux-gnu
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-relaxation-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
        set_tests_properties(compiler-relaxation-amd64 PROPERTIES LABELS compiler)
        # Formulas (0.2:E2.A1), in both syntaxes.
        # SPEC-EXPR-1, SPEC-EXPR-3, SPEC-EXPR-5, SPEC-EXPR-6, SPEC-EXPR-9
        foreach(stem formulas formulas-intel)
            set(syntax att)
            if(stem STREQUAL "formulas-intel")
                set(syntax intel)
            endif()
            add_test(NAME compiler-${stem}-amd64
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                             -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/${stem}.s
                             -DSYNTAX=${syntax}
                             -DLLVM_MC=${PTASM_LLVM_MC}
                             -DTRIPLE=x86_64-linux-gnu
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-${stem}-amd64
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
            set_tests_properties(compiler-${stem}-amd64 PROPERTIES LABELS compiler)
        endforeach()
        # Unwind information (0.2:E4.T3).
        # SPEC-DIR-13, SPEC-DIR-29, SPEC-DIR-37, SPEC-DIR-38, SPEC-DIR-40, SPEC-DIR-41, SPEC-DIR-42, SPEC-DIR-43, SPEC-DIR-44, SPEC-DIR-45, SPEC-ELF-29
        add_test(NAME compiler-frames-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/frames.s
                         -DLLVM_MC=${PTASM_LLVM_MC}
                         -DTRIPLE=x86_64-linux-gnu
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-frames-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
        set_tests_properties(compiler-frames-amd64 PROPERTIES LABELS compiler)
        # Values known only later (0.2:E2.A2).
        # SPEC-ENC-10
        add_test(NAME compiler-deferred-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/deferred.s
                         -DLLVM_MC=${PTASM_LLVM_MC}
                         -DTRIPLE=x86_64-linux-gnu
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-deferred-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
        set_tests_properties(compiler-deferred-amd64 PROPERTIES LABELS compiler)
        # Every form of AMD64.json, one line each, from scripts/gen-amd64.py.
        # SPEC-EXPR-14, SPEC-EXPR-16, SPEC-MF-72, SPEC-MF-73, SPEC-MF-76, SPEC-MF-78
        add_test(NAME compiler-forms-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                         -DFORMS_GENERATOR=${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen-amd64.py
                         -DLLVM_MC=${PTASM_LLVM_MC}
                         -DTRIPLE=x86_64-linux-gnu
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-forms-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
        set_tests_properties(compiler-forms-amd64 PROPERTIES LABELS compiler)
    endif()
    # E2.T1's survey: clang's own output for these C files, unmodified, must
    # match llvm-mc's object; regenerated each run, as the link tests' is.
    if(Python3_FOUND AND PTASM_LLVM_MC AND PTASM_CLANG)
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls)
            get_filename_component(stem ${csource} NAME)
            # SPEC-ELF-1, SPEC-ELF-7, SPEC-ELF-8, SPEC-ELF-10
            add_test(NAME compiler-survey-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DCLANG=${PTASM_CLANG}
                             -DLLVM_MC=${PTASM_LLVM_MC}
                             -DTRIPLE=x86_64-linux-gnu
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-survey-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
            set_tests_properties(compiler-survey-${stem} PROPERTIES LABELS compiler)
        endforeach()
        # Position-independent code (plan 0.2:E2.A5): -fPIC, and -fno-plt's
        # calls through the GOT, likewise.
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls compiler/pic)
            get_filename_component(stem ${csource} NAME)
            foreach(variant IN ITEMS pic noplt)
                set(clang_flags "-fPIC")
                if(variant STREQUAL "noplt")
                    set(clang_flags "-fPIC|-fno-plt")
                endif()
                add_test(NAME compiler-${variant}-${stem}
                         COMMAND ${CMAKE_COMMAND}
                                 -DPTASM=$<TARGET_FILE:ptasm>
                                 -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/AMD64.json
                                 -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                                 -DCLANG=${PTASM_CLANG}
                                 "-DCLANG_FLAGS=${clang_flags}"
                                 -DLLVM_MC=${PTASM_LLVM_MC}
                                 -DTRIPLE=x86_64-linux-gnu
                                 -DPYTHON=${Python3_EXECUTABLE}
                                 -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                                 -DWORK=${CMAKE_CURRENT_BINARY_DIR}/compiler-${variant}-${stem}
                                 -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/compiler_reference.cmake)
                set_tests_properties(compiler-${variant}-${stem} PROPERTIES LABELS compiler)
            endforeach()
        endforeach()
    endif()
    # E2.T2's survey for OR1K: GCC's own output for the same C files,
    # unmodified, must match GNU as's object.
    if(Python3_FOUND AND PTASM_OR1K_GCC AND PTASM_OR1K_AS)
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls)
            get_filename_component(stem ${csource} NAME)
            # SPEC-MF-29
            add_test(NAME gcc-survey-or1k-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DGCC=${PTASM_OR1K_GCC}
                             -DAS=${PTASM_OR1K_AS}
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-survey-or1k-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-survey-or1k-${stem} PROPERTIES LABELS compiler)
        endforeach()
        # GCC's position-independent code (plan 0.2:E2.A5): the GOT's parts
        # and l.jal 8, as GNU as writes them.
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls compiler/pic)
            get_filename_component(stem ${csource} NAME)
            add_test(NAME gcc-pic-or1k-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DGCC=${PTASM_OR1K_GCC}
                             -DGCC_FLAGS=-fPIC
                             -DAS=${PTASM_OR1K_AS}
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-pic-or1k-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-pic-or1k-${stem} PROPERTIES LABELS compiler)
        endforeach()
    endif()
    # And for RV32I: GNU as with -mno-relax, as ptasm asks for no linker
    # relaxation; its relocations against local labels read as against
    # their sections (the known deviation, plan 0.2:E2.T2).
    if(Python3_FOUND AND PTASM_RISCV_GCC AND PTASM_RISCV_AS)
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls)
            get_filename_component(stem ${csource} NAME)
            # SPEC-MF-30, SPEC-MF-33, SPEC-SEM-25, SPEC-SEM-26
            add_test(NAME gcc-survey-rv32i-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DGCC=${PTASM_RISCV_GCC}
                             "-DGCC_FLAGS=-march=rv32i|-mabi=ilp32"
                             -DAS=${PTASM_RISCV_AS}
                             "-DAS_FLAGS=-march=rv32i|-mabi=ilp32|-mno-relax"
                             -DCOMPARE_FLAGS=--local-as-section
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-survey-rv32i-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-survey-rv32i-${stem} PROPERTIES LABELS compiler)
        endforeach()
    endif()
    # GCC's RV32I thread-local variables (plan 0.2:E3.A11): local-exec TLS,
    # its %tprel_add markers, .tbss and .tdata; the object is GNU as's.
    if(Python3_FOUND AND PTASM_RISCV_GCC AND PTASM_RISCV_AS)
        # SPEC-ELF-19
        add_test(NAME gcc-tls-rv32i
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                         -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/tls.c
                         -DGCC=${PTASM_RISCV_GCC}
                         "-DGCC_FLAGS=-march=rv32i|-mabi=ilp32|-ftls-model=local-exec"
                         -DAS=${PTASM_RISCV_AS}
                         "-DAS_FLAGS=-march=rv32i|-mabi=ilp32|-mno-relax"
                         -DPYTHON=${Python3_EXECUTABLE}
                         -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-tls-rv32i
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
        set_tests_properties(gcc-tls-rv32i PROPERTIES LABELS compiler)
    endif()
    # GCC's RV32I code for -mcmodel=medany (plan 0.2:E3.T1): lla, and loads
    # and stores of a symbol, as %pcrel_hi/%pcrel_lo pairs; jump tables as
    # ADD32/SUB32 pairs (E3.A12). Linked by GNU ld, ptasm's object makes GNU
    # as's executable. The objects are compared too, but for calls': its
    # -O0 lla of a function in its own section GNU as relocates, and llvm-mc
    # (and ptasm) resolve (E3.T1).
    if(Python3_FOUND AND PTASM_RISCV_GCC AND PTASM_RISCV_AS AND PTASM_RISCV_LD)
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls)
            get_filename_component(stem ${csource} NAME)
            set(objects ON)
            if(stem STREQUAL "calls")
                set(objects OFF)
            endif()
            # SPEC-ELF-27
            add_test(NAME gcc-medany-rv32i-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DGCC=${PTASM_RISCV_GCC}
                             "-DGCC_FLAGS=-march=rv32i|-mabi=ilp32|-mcmodel=medany"
                             -DAS=${PTASM_RISCV_AS}
                             "-DAS_FLAGS=-march=rv32i|-mabi=ilp32|-mno-relax"
                             -DLINKER=${PTASM_RISCV_LD}
                             -DLD_FLAGS=-melf32lriscv
                             -DOBJECTS=${objects}
                             -DCOMPARE_FLAGS=--local-as-section
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-medany-rv32i-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-medany-rv32i-${stem} PROPERTIES LABELS compiler)
        endforeach()
        # GCC's position-independent code (plan 0.2:E2.A5): .option pic's la
        # through the GOT, call f@plt; the objects, and linked, the
        # executables (calls': its lla of a function in its own section, as
        # for medany).
        foreach(csource IN ITEMS link/program compiler/loops compiler/data compiler/calls compiler/pic)
            get_filename_component(stem ${csource} NAME)
            set(objects ON)
            if(stem STREQUAL "calls")
                set(objects OFF)
            endif()
            add_test(NAME gcc-pic-rv32i-${stem}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/${csource}.c
                             -DGCC=${PTASM_RISCV_GCC}
                             "-DGCC_FLAGS=-march=rv32i|-mabi=ilp32|-fPIC"
                             -DAS=${PTASM_RISCV_AS}
                             "-DAS_FLAGS=-march=rv32i|-mabi=ilp32|-mno-relax"
                             -DLINKER=${PTASM_RISCV_LD}
                             -DLD_FLAGS=-melf32lriscv
                             -DOBJECTS=${objects}
                             -DCOMPARE_FLAGS=--local-as-section
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-pic-rv32i-${stem}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-pic-rv32i-${stem} PROPERTIES LABELS compiler)
        endforeach()
    endif()
    # GCC's unwind information for RV32I and OR1K (plan 0.2:E2.T2, from
    # E4.T3): it assembles, the rest of the object matches GNU as's, and
    # the frames verify. .eh_frame itself is llvm-mc's form (E4.T3), where
    # GNU as's RISC-V port writes CIE version 3 and ADD32/SUB32 ranges and
    # its OR1K port def_cfa_register.
    if(Python3_FOUND AND PTASM_LLVM_DWARFDUMP)
        foreach(target IN ITEMS rv32i or1k)
            if(target STREQUAL "rv32i")
                if(NOT (PTASM_RISCV_GCC AND PTASM_RISCV_AS))
                    continue()
                endif()
                set(arguments -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json -DGCC=${PTASM_RISCV_GCC}
                    "-DGCC_FLAGS=-march=rv32i|-mabi=ilp32|-fasynchronous-unwind-tables" -DAS=${PTASM_RISCV_AS}
                    "-DAS_FLAGS=-march=rv32i|-mabi=ilp32|-mno-relax" "-DCOMPARE_FLAGS=--local-as-section|--without|.eh_frame")
            else()
                if(NOT (PTASM_OR1K_GCC AND PTASM_OR1K_AS))
                    continue()
                endif()
                set(arguments -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json -DGCC=${PTASM_OR1K_GCC}
                    -DGCC_FLAGS=-fasynchronous-unwind-tables -DAS=${PTASM_OR1K_AS} "-DCOMPARE_FLAGS=--without|.eh_frame")
            endif()
            # SPEC-ELF-29
            add_test(NAME gcc-unwind-${target}
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm> ${arguments}
                             -DCSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/calls.c
                             -DDWARFDUMP=${PTASM_LLVM_DWARFDUMP}
                             -DPYTHON=${Python3_EXECUTABLE}
                             -DCOMPARE=${CMAKE_CURRENT_SOURCE_DIR}/tests/compiler/compare_elf.py
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/gcc-unwind-${target}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/gcc_reference.cmake)
            set_tests_properties(gcc-unwind-${target} PROPERTIES LABELS compiler)
        endforeach()
    endif()
    # The man pages are what scripts/gen-man.py writes from each tool's SPEC
    # section 1 (plan 0.2:E4.A8, 0.3:E18.T69), and groff reads each without a
    # warning.
    if(Python3_FOUND)
        # SPEC-CLI-32, SPEC-BSP-11, SPEC-SIM-24
        add_test(NAME man-page-generated
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen-man.py --check)
    endif()
    find_program(PTASM_GROFF groff)
    if(PTASM_GROFF)
        add_test(NAME man-page-lint
                 COMMAND ${PTASM_GROFF} -man -ww -z ${CMAKE_CURRENT_SOURCE_DIR}/docs/ptasm.1)
        set_tests_properties(man-page-lint PROPERTIES FAIL_REGULAR_EXPRESSION "warning|error")
        foreach(tool ptbsp ptsim)
            # SPEC-BSP-11, SPEC-SIM-24
            add_test(NAME man-page-lint-${tool}
                     COMMAND ${PTASM_GROFF} -man -ww -z ${CMAKE_CURRENT_SOURCE_DIR}/docs/${tool}.1)
            set_tests_properties(man-page-lint-${tool} PROPERTIES FAIL_REGULAR_EXPRESSION "warning|error|can't open")
        endforeach()
    endif()
    # AMD64.json is what scripts/gen-amd64.py writes.
    if(Python3_FOUND)
        add_test(NAME amd64-json-generated
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen-amd64.py --check)
    endif()

    # Randomized encoder tests (0.2:E9.T2): every form of RV32I and OR1K,
    # random operands and each field's edges, against GNU as. A fixed
    # seed here; fresh seeds in the release tier.
    if(Python3_FOUND)
        set(isa_random_seeds 1)
        if(PTASM_RELEASE_TESTS)
            list(APPEND isa_random_seeds random)
        endif()
        foreach(seed IN LISTS isa_random_seeds)
            set(suffix "")
            if(seed STREQUAL "random")
                set(suffix "-fresh")
            endif()
            if(PTASM_RISCV_AS AND PTASM_RISCV_OBJCOPY)
                add_test(NAME isa-rv32i-random${suffix}
                         COMMAND ${CMAKE_COMMAND}
                                 -DPTASM=$<TARGET_FILE:ptasm>
                                 -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                                 -DGENERATOR=${CMAKE_CURRENT_SOURCE_DIR}/tests/isa_random.py
                                 -DPYTHON=${Python3_EXECUTABLE}
                                 -DSEED=${seed}
                                 -DAS=${PTASM_RISCV_AS}
                                 "-DAS_FLAGS=-march=rv32i_zicsr_zifencei$<SEMICOLON>-mabi=ilp32$<SEMICOLON>-mno-relax"
                                 -DOBJCOPY=${PTASM_RISCV_OBJCOPY}
                                 -DREGISTER_PREFIX=x
                                 -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isa-rv32i-random${suffix}
                                 -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
            endif()
            if(PTASM_OR1K_AS AND PTASM_OR1K_OBJCOPY)
                add_test(NAME isa-or1k-random${suffix}
                         COMMAND ${CMAKE_COMMAND}
                                 -DPTASM=$<TARGET_FILE:ptasm>
                                 -DCONFIG=${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json
                                 -DGENERATOR=${CMAKE_CURRENT_SOURCE_DIR}/tests/isa_random.py
                                 -DPYTHON=${Python3_EXECUTABLE}
                                 -DSEED=${seed}
                                 -DAS=${PTASM_OR1K_AS}
                                 -DOBJCOPY=${PTASM_OR1K_OBJCOPY}
                                 -DWORK=${CMAKE_CURRENT_BINARY_DIR}/isa-or1k-random${suffix}
                                 -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/isa_reference.cmake)
            endif()
            if(suffix AND TEST isa-rv32i-random-fresh)
                set_tests_properties(isa-rv32i-random-fresh PROPERTIES LABELS release)
            endif()
            if(suffix AND TEST isa-or1k-random-fresh)
                set_tests_properties(isa-or1k-random-fresh PROPERTIES LABELS release)
            endif()
        endforeach()
    endif()

    # -g (0.2:E4.T1): the line table GNU as -g writes for the same RISC
    # sources, and llvm-dwarfdump --verify on every example's -g object.
    if(Python3_FOUND)
        set(debug_dwarfdump "")
        if(PTASM_LLVM_DWARFDUMP)
            set(debug_dwarfdump --dwarfdump ${PTASM_LLVM_DWARFDUMP})
        endif()
        if(PTASM_RISCV_AS AND PTASM_RISCV_OBJDUMP)
            foreach(source RV32I-all RV32I-sections)
                # SPEC-ELF-24
                add_test(NAME debug-line-${source}
                         COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_line_reference.py
                                 --ptasm $<TARGET_FILE:ptasm> --machine ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                                 --source ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/${source}.asm
                                 --as ${PTASM_RISCV_AS} --as-flag=-march=rv32i_zicsr_zifencei --as-flag=-mabi=ilp32
                                 --as-flag=-mno-relax --objdump ${PTASM_RISCV_OBJDUMP} --register-prefix x
                                 ${debug_dwarfdump} --work ${CMAKE_CURRENT_BINARY_DIR}/debug-line-${source})
            endforeach()
        endif()
        if(PTASM_OR1K_AS AND PTASM_OR1K_OBJDUMP)
            add_test(NAME debug-line-OR1K-class1
                     COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug_line_reference.py
                             --ptasm $<TARGET_FILE:ptasm> --machine ${CMAKE_CURRENT_SOURCE_DIR}/machines/OR1K.json
                             --source ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/OR1K-class1.asm
                             --as ${PTASM_OR1K_AS} --objdump ${PTASM_OR1K_OBJDUMP}
                             ${debug_dwarfdump} --work ${CMAKE_CURRENT_BINARY_DIR}/debug-line-OR1K-class1)
        endif()
    endif()
    if(PTASM_LLVM_DWARFDUMP)
        # SPEC-ELF-24
        add_test(NAME debug-info-verifies
                 COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DDWARFDUMP=${PTASM_LLVM_DWARFDUMP}
                         -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/debug-info-verifies
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/debug_verify.cmake)
    endif()

    # A ptasm -g program debugged in LLDB under QEMU and Renode (0.2:E11.T1).
    if(Python3_FOUND AND PTASM_LLDB AND PTASM_RISCV_LD)
        foreach(emulator qemu renode)
            string(TOUPPER "${emulator}" upper)
            set(tool "${PTASM_${upper}}")
            if(emulator STREQUAL "qemu")
                set(tool "${PTASM_QEMU_SYSTEM_RISCV32}")
            endif()
            if(NOT tool)
                continue()
            endif()
            add_test(NAME debug-lldb-${emulator}
                     COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug/debug_session.py
                             --ptasm $<TARGET_FILE:ptasm> --ld ${PTASM_RISCV_LD} --lldb ${PTASM_LLDB}
                             --${emulator} ${tool} --work ${CMAKE_CURRENT_BINARY_DIR}/debug-lldb-${emulator})
            set_tests_properties(debug-lldb-${emulator} PROPERTIES LABELS debug TIMEOUT 300)
            # A backtrace through a call chain, by ptasm's .eh_frame (plan
            # 0.2:E2.T2): under QEMU only. Under Renode, LLDB doesn't unwind
            # past frame 0 even for GNU as's object of the same source.
            if(NOT emulator STREQUAL "qemu")
                continue()
            endif()
            add_test(NAME debug-lldb-backtrace-${emulator}
                     COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug/debug_session.py
                             --ptasm $<TARGET_FILE:ptasm> --ld ${PTASM_RISCV_LD} --lldb ${PTASM_LLDB}
                             --${emulator} ${tool} --scenario backtrace
                             --work ${CMAKE_CURRENT_BINARY_DIR}/debug-lldb-backtrace-${emulator})
            set_tests_properties(debug-lldb-backtrace-${emulator} PROPERTIES LABELS debug TIMEOUT 300)
        endforeach()
    endif()
    # The same sessions in GDB (plan 0.3:E18.T62's F13): count under QEMU
    # and Renode, the backtrace under QEMU.
    if(Python3_FOUND AND PTASM_GDB AND PTASM_RISCV_LD)
        foreach(emulator qemu renode)
            string(TOUPPER "${emulator}" upper)
            set(tool "${PTASM_${upper}}")
            if(emulator STREQUAL "qemu")
                set(tool "${PTASM_QEMU_SYSTEM_RISCV32}")
            endif()
            if(NOT tool)
                continue()
            endif()
            set(scenarios count)
            if(emulator STREQUAL "qemu")
                list(APPEND scenarios backtrace)
            endif()
            foreach(scenario IN LISTS scenarios)
                set(name debug-gdb-${emulator})
                if(scenario STREQUAL "backtrace")
                    set(name debug-gdb-backtrace-${emulator})
                endif()
                add_test(NAME ${name}
                         COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug/debug_session.py
                                 --ptasm $<TARGET_FILE:ptasm> --ld ${PTASM_RISCV_LD} --gdb ${PTASM_GDB}
                                 --${emulator} ${tool} --scenario ${scenario}
                                 --work ${CMAKE_CURRENT_BINARY_DIR}/${name})
                set_tests_properties(${name} PROPERTIES LABELS debug TIMEOUT 300)
            endforeach()
        endforeach()
    endif()

    # The generated Renode CPU debugged through Renode's GDB server, in LLDB
    # and in GDB (plan 0.3:E19.T26): the library ptsim-renode-build made, the
    # registers read by their ABI names.
    if(Python3_FOUND AND PTASM_RISCV_LD AND PTASM_RENODE_SOURCE AND PTASM_QEMU_DECODETREE AND PTASM_RENODE_PORTABLE)
        foreach(debugger lldb gdb)
            string(TOUPPER "${debugger}" upper)
            if(NOT PTASM_${upper})
                continue()
            endif()
            foreach(scenario count backtrace)
                set(name debug-${debugger}-renode-model)
                if(scenario STREQUAL "backtrace")
                    set(name debug-${debugger}-backtrace-renode-model)
                endif()
                # SPEC-SIM-26
                add_test(NAME ${name}
                         COMMAND ${Python3_EXECUTABLE} -B ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug/debug_session.py
                                 --ptasm $<TARGET_FILE:ptasm> --ld ${PTASM_RISCV_LD} --${debugger} ${PTASM_${upper}}
                                 --renode ${PTASM_RENODE_PORTABLE}/renode
                                 --renode-cpu ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-build
                                 --scenario ${scenario} --work ${CMAKE_CURRENT_BINARY_DIR}/${name})
                set_tests_properties(${name} PROPERTIES LABELS debug TIMEOUT 300
                                     FIXTURES_REQUIRED ptsim-renode-library)
            endforeach()
        endforeach()
    endif()

    # Round trips through a disassembler (0.2:E9.T1): every instruction of
    # a generated source (seed 1; fresh seeds in the release tier) and of
    # the RISC fixtures must disassemble as written.
    if(Python3_FOUND)
        function(ptasm_roundtrip name cpu tool)
            if(NOT tool)
                return()
            endif()
            set(seeds 1)
            if(PTASM_RELEASE_TESTS)
                list(APPEND seeds random)
            endif()
            foreach(seed IN LISTS seeds)
                set(test roundtrip-${name})
                if(seed STREQUAL "random")
                    set(test roundtrip-${name}-fresh)
                endif()
                add_test(NAME ${test}
                         COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/isa_roundtrip.py
                                 --ptasm $<TARGET_FILE:ptasm>
                                 --machine ${CMAKE_CURRENT_SOURCE_DIR}/machines/${cpu}.json
                                 --cpu ${cpu} --disassembler ${tool} --generate ${seed}
                                 --work ${CMAKE_CURRENT_BINARY_DIR}/${test})
                if(seed STREQUAL "random")
                    set_tests_properties(${test} PROPERTIES LABELS release)
                endif()
            endforeach()
            if(ARGN)
                add_test(NAME roundtrip-${name}-fixture
                         COMMAND Python3::Interpreter -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/isa_roundtrip.py
                                 --ptasm $<TARGET_FILE:ptasm>
                                 --machine ${CMAKE_CURRENT_SOURCE_DIR}/machines/${cpu}.json
                                 --cpu ${cpu} --disassembler ${tool}
                                 --source ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/${ARGN}
                                 --work ${CMAKE_CURRENT_BINARY_DIR}/roundtrip-${name}-fixture)
            endif()
        endfunction()
        ptasm_roundtrip(rv32i RV32I "${PTASM_RISCV_OBJDUMP}" RV32I-all.asm)
        ptasm_roundtrip(or1k OR1K "${PTASM_OR1K_OBJDUMP}" OR1K-class1.asm)
        # AMD64 (plan 0.2:E1.T2): every form is checked byte for byte against
        # llvm-mc instead, by compiler-forms-amd64.
        ptasm_roundtrip(i386 I386 "${PTASM_OBJDUMP}")
        ptasm_roundtrip(msp430 MSP430 "${PTASM_LLVM_OBJDUMP}")
    endif()

    # Every example, assembled in every format: Valgrind, determinism and
    # ELF lint (tests/cmake/example_checks.cmake). The standard tier runs
    # determinism and ELF lint on AMD64 alone (its Valgrind run is above);
    # the release tier runs all three on every example.
    if(PTASM_READELF)
        # SPEC-OUT-14
        add_test(NAME example-checks-amd64
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         -DEXAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/AMD64.asm
                         -DMACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines
                         "-DCHECKS=determinism$<SEMICOLON>elf-lint"
                         -DREADELF=${PTASM_READELF}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/example-checks-amd64
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/example_checks.cmake)
    endif()
    if(PTASM_RELEASE_TESTS AND PTASM_READELF AND PTASM_VALGRIND AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize")
        file(GLOB PTASM_ALL_EXAMPLES "${CMAKE_CURRENT_SOURCE_DIR}/examples/*.asm"
                                     "${CMAKE_CURRENT_SOURCE_DIR}/examples/*.s")
        string(REPLACE ";" "$<SEMICOLON>" PTASM_ALL_EXAMPLES_ARG "${PTASM_ALL_EXAMPLES}")
        add_test(NAME example-checks-all
                 COMMAND ${CMAKE_COMMAND}
                         -DPTASM=$<TARGET_FILE:ptasm>
                         "-DEXAMPLES=${PTASM_ALL_EXAMPLES_ARG}"
                         -DMACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines
                         "-DCHECKS=determinism$<SEMICOLON>elf-lint$<SEMICOLON>valgrind"
                         -DREADELF=${PTASM_READELF}
                         -DVALGRIND=${PTASM_VALGRIND}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/example-checks-all
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/example_checks.cmake)
        set_tests_properties(example-checks-all PROPERTIES LABELS release TIMEOUT 1800)
    endif()

    # The libFuzzer harnesses (tests/fuzz/), built by the fuzz preset and
    # run by scripts/fuzz.sh: not ctests.
    option(PTASM_FUZZ "Build the libFuzzer harnesses in tests/fuzz/" OFF)
    if(PTASM_FUZZ)
        foreach(harness IN ITEMS fuzz_source fuzz_cpu_json)
            add_executable(${harness} tests/fuzz/${harness}.cpp)
            target_link_libraries(${harness} PRIVATE ptasm-core nlohmann_json::nlohmann_json)
            target_compile_definitions(${harness} PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
            target_compile_options(${harness} PRIVATE -fsanitize=fuzzer)
            target_link_options(${harness} PRIVATE -fsanitize=fuzzer)
        endforeach()
        # Each input of the committed corpus, the regressions and the seeds,
        # run once (-runs=0): an old finding coming back fails.
        set(PTASM_FUZZ_SEEDS_fuzz_source examples tests/fixtures)
        set(PTASM_FUZZ_SEEDS_fuzz_cpu_json machines tests/fixtures)
        foreach(harness IN ITEMS fuzz_source fuzz_cpu_json)
            # The corpus is git-ignored and may not exist yet (scripts/fuzz.sh builds it).
            file(MAKE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/tests/fuzz/corpus/${harness}")
            set(inputs "")
            foreach(folder IN ITEMS tests/fuzz/corpus/${harness} tests/fuzz/regressions/${harness} ${PTASM_FUZZ_SEEDS_${harness}})
                list(APPEND inputs "${CMAKE_CURRENT_SOURCE_DIR}/${folder}")
            endforeach()
            add_test(NAME fuzz-replay-${harness} COMMAND ${harness} -runs=0 ${inputs})
            set_tests_properties(fuzz-replay-${harness} PROPERTIES LABELS fuzz)
        endforeach()
    endif()

    # A private overlay of CPUs that aren't part of ptasm: a git-ignored
    # folder (usually a symlink) with machines/, examples/ and golden/. Each
    # of its golden files is a test, as tests/golden's are for the public
    # examples (tests/cmake/prototype_golden.cmake);
    # `update-prototype-goldens` rewrites them through the real CLI.
    set(PTASM_PROTOTYPE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/prototype" CACHE PATH
        "Private overlay of machine files, examples and golden files")
    if(IS_DIRECTORY "${PTASM_PROTOTYPE_DIR}/golden")
        file(GLOB PTASM_PROTOTYPE_GOLDENS CONFIGURE_DEPENDS "${PTASM_PROTOTYPE_DIR}/golden/*")
        set(update_commands "")
        foreach(golden IN LISTS PTASM_PROTOTYPE_GOLDENS)
            get_filename_component(golden_name "${golden}" NAME)
            set(prototype_args -DPTASM=$<TARGET_FILE:ptasm> -DPROTOTYPE=${PTASM_PROTOTYPE_DIR}
                               -DGOLDEN=${golden} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/prototype)
            add_test(NAME prototype-${golden_name}
                     COMMAND ${CMAKE_COMMAND} ${prototype_args}
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/prototype_golden.cmake)
            set_tests_properties(prototype-${golden_name} PROPERTIES LABELS prototype)
            list(APPEND update_commands COMMAND ${CMAKE_COMMAND} ${prototype_args} -DUPDATE=ON
                                        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/prototype_golden.cmake)
        endforeach()
        add_custom_target(update-prototype-goldens ${update_commands} DEPENDS ptasm VERBATIM)
        if(PTASM_RELEASE_TESTS AND PTASM_READELF AND PTASM_VALGRIND AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize")
            file(GLOB PTASM_PROTOTYPE_EXAMPLES "${PTASM_PROTOTYPE_DIR}/examples/*.asm" "${PTASM_PROTOTYPE_DIR}/examples/*.s")
            string(REPLACE ";" "$<SEMICOLON>" PTASM_PROTOTYPE_EXAMPLES_ARG "${PTASM_PROTOTYPE_EXAMPLES}")
            add_test(NAME example-checks-prototype
                     COMMAND ${CMAKE_COMMAND}
                             -DPTASM=$<TARGET_FILE:ptasm>
                             "-DEXAMPLES=${PTASM_PROTOTYPE_EXAMPLES_ARG}"
                             -DMACHINES=${PTASM_PROTOTYPE_DIR}/machines
                             "-DCHECKS=determinism$<SEMICOLON>elf-lint$<SEMICOLON>valgrind"
                             -DREADELF=${PTASM_READELF}
                             -DVALGRIND=${PTASM_VALGRIND}
                             -DWORK=${CMAKE_CURRENT_BINARY_DIR}/example-checks-prototype
                             -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/example_checks.cmake)
            set_tests_properties(example-checks-prototype PROPERTIES LABELS "release;prototype" TIMEOUT 1800)
        endif()
    endif()

    # Repo consistency, no build needed: every machine file matches
    # machines/machine_schema.json, and each plan/<V.R>/README.md's table matches its plan files.
    if(Python3_FOUND)
        # SPEC-MF-1
        add_test(NAME cpu-json-schema
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/check-cpu-json.py")
        set_tests_properties(cpu-json-schema PROPERTIES SKIP_RETURN_CODE 77)
        add_test(NAME ticket-tracker-in-sync
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/scripts/update-tracker.py" --check)
        add_test(NAME sbom-in-sync
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/scripts/gen-sbom.py" --check)
        # SPEC's requirement IDs, each tested or marked inspection, and the
        # trace table current (plan 0.2:E13.T2); then trace.py's own tests.
        add_test(NAME spec-trace
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/scripts/trace.py" --check)
        add_test(NAME trace-self-test
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_trace.py")
        # The validation kit, scripts/validate.py (plan 0.2:E13.T3), on a
        # made-up ctest result, on programs of its own, and on the shipped
        # boards (plan 0.3:E6.T4).
        add_test(NAME validate-kit
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_validate.py"
                         $<TARGET_FILE:ptasm> "${PTASM_LLVM_MC}" ${CMAKE_CURRENT_BINARY_DIR} $<TARGET_FILE:ptbsp>)
        # The change record (plan 0.2:E14.T5): every closed item's fields, and
        # docs/qualification/CHANGES.md current. Only where the plan's Ticket
        # files and issue logs are, which the published tree doesn't have.
        file(GLOB PTASM_ISSUE_LOGS "${CMAKE_CURRENT_SOURCE_DIR}/plan/*/ISSUES*")
        if(PTASM_ISSUE_LOGS)
            add_test(NAME change-record
                     COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/scripts/records.py" --check)
        endif()
        # The compliance map: every clause and practice in scope mapped once,
        # every document it names there (plan 0.2:E14.T4).
        add_test(NAME compliance-map
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/scripts/compliance.py")
        add_test(NAME records-self-test
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_records.py")
        add_test(NAME test-archive-self-test
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_test_archive.py")
        # The register scripts write over no folder but ptsim's (plan 0.3:E19.T109).
        add_test(NAME register-self-test
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_register.py")
        # The release's verification report, scripts/verification-report.py
        # (plan 0.2:E14.T3), on a made-up build folder.
        add_test(NAME verification-report-kit
                 COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_verification_report.py"
                         $<TARGET_FILE:ptasm>)
    endif()
endif()

# --- ANTLR parser: committed as source under src/grammar/generated/, not regenerated
# at build time. Java is therefore NOT required to configure or build this
# project normally -- only to run the `regen-parser` target below, which a
# developer runs explicitly after editing src/grammar/ptasm.g4. ---

set(ANTLR_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/grammar/generated")
# Two grammars: ptasm.g4, the source language; ptasmMachine.g4, the small
# languages inside a machine file's strings (plan 0.2:E5.T3).
set(ANTLR_GRAMMARS ptasm ptasmMachine)
set(ANTLR_GENERATED_SOURCES
    "${ANTLR_GENERATED_DIR}/ptasmLexer.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmParser.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmBaseVisitor.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmVisitor.cpp"
)
set(ANTLR_MACHINE_GENERATED_SOURCES
    "${ANTLR_GENERATED_DIR}/ptasmMachineLexer.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmMachineParser.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmMachineBaseVisitor.cpp"
    "${ANTLR_GENERATED_DIR}/ptasmMachineVisitor.cpp"
)

add_library(ptasm-asm-generated STATIC ${ANTLR_GENERATED_SOURCES})
target_include_directories(ptasm-asm-generated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/grammar")
target_link_libraries(ptasm-asm-generated PUBLIC antlr4_static)

target_link_libraries(ptasm-core PUBLIC ptasm-asm-generated)

add_library(ptasm-machine-generated STATIC ${ANTLR_MACHINE_GENERATED_SOURCES})
target_include_directories(ptasm-machine-generated PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/grammar")
target_link_libraries(ptasm-machine-generated PUBLIC antlr4_static)

target_link_libraries(ptasm-lib PRIVATE ptasm-machine-generated)

# Non-fatal staleness check: warn (don't block the build) if a grammar has
# changed since src/grammar/generated/ was last regenerated.
foreach(grammar IN LISTS ANTLR_GRAMMARS)
    set(grammar_file "${CMAKE_CURRENT_SOURCE_DIR}/src/grammar/${grammar}.g4")
    set(hash_file "${ANTLR_GENERATED_DIR}/.${grammar}.g4.sha256")
    file(SHA256 "${grammar_file}" current_hash)
    if(EXISTS "${hash_file}")
        file(STRINGS "${hash_file}" recorded_hash LIMIT_COUNT 1)
    else()
        set(recorded_hash "")
    endif()
    if(NOT current_hash STREQUAL recorded_hash)
        message(WARNING "src/grammar/${grammar}.g4 has changed since src/grammar/generated/ was last regenerated. Run `cmake --build <build-dir> --target regen-parser` and commit the result.")
    endif()
endforeach()

# --- regen-parser: explicit, developer-triggered regeneration. Requires Java. ---

find_package(Java QUIET COMPONENTS Runtime)
set(ANTLR_JAR_VERSION "4.13.2")
set(ANTLR_JAR_SHA256 "eae2dfa119a64327444672aff63e9ec35a20180dc5b8090b7a6ab85125df4d76")
set(ANTLR_JAR "${CMAKE_CURRENT_BINARY_DIR}/antlr-${ANTLR_JAR_VERSION}-complete.jar")

if(Java_JAVA_EXECUTABLE)
    set(regen_commands
        COMMAND ${CMAKE_COMMAND} -E make_directory "${ANTLR_GENERATED_DIR}"
        COMMAND ${CMAKE_COMMAND}
            -D "ANTLR_JAR=${ANTLR_JAR}"
            -D "ANTLR_JAR_VERSION=${ANTLR_JAR_VERSION}"
            -D "ANTLR_JAR_SHA256=${ANTLR_JAR_SHA256}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FetchAntlrJar.cmake")
    foreach(grammar IN LISTS ANTLR_GRAMMARS)
        # Relative paths, from the source folder: the generated files'
        # "Generated from" line then names src/grammar/<grammar>.g4, not a
        # path on this machine.
        list(APPEND regen_commands
            COMMAND ${Java_JAVA_EXECUTABLE} -jar "${ANTLR_JAR}" -Dlanguage=Cpp -visitor -no-listener
                    -Xexact-output-dir "src/grammar/${grammar}.g4" -o "src/grammar/generated"
            COMMAND ${CMAKE_COMMAND}
                -D "ANTLR_GRAMMAR=${CMAKE_CURRENT_SOURCE_DIR}/src/grammar/${grammar}.g4"
                -D "ANTLR_GRAMMAR_HASH_FILE=${ANTLR_GENERATED_DIR}/.${grammar}.g4.sha256"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/UpdateGrammarHash.cmake")
    endforeach()
    add_custom_target(regen-parser
        ${regen_commands}
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Regenerating the ANTLR parsers from ${ANTLR_GRAMMARS} (writes into ${ANTLR_GENERATED_DIR}; review and commit the diff)"
        VERBATIM
    )
else()
    add_custom_target(regen-parser
        COMMAND ${CMAKE_COMMAND} -E echo "Java is required to regenerate the parser. Install a JRE (e.g. \`sudo apt install default-jre-headless\`) and reconfigure."
        COMMAND ${CMAKE_COMMAND} -E false
        COMMENT "regen-parser: Java not found"
    )
endif()

add_executable(ptasm src/cli/main.cpp)
target_link_libraries(ptasm PRIVATE ptasm::core nlohmann_json::nlohmann_json)

# ptbsp (plan 0.3:E6): board support from a board file; its own tool,
# sharing libptasm.
add_executable(ptbsp src/ptbsp/main.cpp src/ptbsp/LinkerScript.cpp src/ptbsp/StartCode.cpp
               src/ptbsp/RenodePlatform.cpp)
target_link_libraries(ptbsp PRIVATE ptasm::lib nlohmann_json::nlohmann_json CLI11::CLI11)
target_compile_definitions(ptbsp PRIVATE PTASM_VERSION="${PTASM_VERSION}")

# ptsim (plan 0.3:E18): emulator models from the machine file; its own
# tool, sharing libptasm.
add_library(ptsim-core STATIC src/ptsim/DecodeTree.cpp src/ptsim/QemuTarget.cpp src/ptsim/Translate.cpp
                              src/ptsim/Emulator.cpp src/ptsim/CpuFiles.cpp src/ptsim/BoardFiles.cpp
                              src/ptsim/SystemParts.cpp src/ptsim/InterruptParts.cpp src/ptsim/DeviceFiles.cpp
                              src/ptsim/RenodeTarget.cpp)
target_link_libraries(ptsim-core PUBLIC ptasm::lib nlohmann_json::nlohmann_json)
add_executable(ptsim src/ptsim/main.cpp)
target_link_libraries(ptsim PRIVATE ptsim-core CLI11::CLI11)
if(BUILD_TESTING)
    # ptsim's writers called directly (plan 0.3:E19.T25).
    add_executable(test_ptsim tests/test_ptsim.cpp)
    target_link_libraries(test_ptsim PRIVATE ptsim-core doctest::doctest)
    target_include_directories(test_ptsim PRIVATE src/ptsim)
    target_compile_definitions(test_ptsim PRIVATE PTASM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME test_ptsim COMMAND test_ptsim)
    set_tests_properties(test_ptsim PROPERTIES LABELS ptsim)
endif()
target_compile_definitions(ptsim PRIVATE PTASM_VERSION="${PTASM_VERSION}")

# `cmake --install <build> --component ptasm`: the assembler, the machine
# files a bare -m name finds (share/ptasm/machines, beside bin/), and the
# licenses. (Without --component, the fetched dependencies' own install
# rules add their headers and libraries, which ptasm doesn't need.)
include(GNUInstallDirs)
install(TARGETS ptasm ptbsp ptsim RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT ptasm)
install(DIRECTORY machines/ DESTINATION ${CMAKE_INSTALL_DATADIR}/ptasm/machines COMPONENT ptasm
        FILES_MATCHING PATTERN "*.json" PATTERN "*.start.asm" PATTERN "*.trap.asm"
        PATTERN "my-cpu.json" EXCLUDE)
install(FILES LICENSE THIRD_PARTY_NOTICES.md README.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/ptasm COMPONENT ptasm)
# The archive's own README, with the version filled in (plan 0.3:E21.T77).
configure_file(packaging/README-linux.md.in ${CMAKE_CURRENT_BINARY_DIR}/README-linux.md @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/README-linux.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/ptasm COMPONENT ptasm)
install(FILES examples/SAP-1.asm examples/RV32I.asm DESTINATION ${CMAKE_INSTALL_DATADIR}/ptasm/examples COMPONENT ptasm)
install(FILES docs/ptasm.1 docs/ptbsp.1 docs/ptsim.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1 COMPONENT ptasm)
# The step that puts ptsim's target into a QEMU tree (plan 0.3:E18.T69).
install(PROGRAMS scripts/register_qemu.py scripts/register_renode.py DESTINATION ${CMAKE_INSTALL_DATADIR}/ptasm COMPONENT ptasm)
if(BUILD_TESTING)
    # SPEC-BSP-1, SPEC-BSP-2, SPEC-BSP-12, SPEC-BSP-13
    add_test(NAME ptbsp-cli
             COMMAND ${CMAKE_COMMAND} -DPTBSP=$<TARGET_FILE:ptbsp> -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ptbsp-cli
                     -DMACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines
                     -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/golden
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/cli.cmake)
    set_tests_properties(ptbsp-cli PROPERTIES LABELS ptbsp)
    # SPEC-BSP-3, SPEC-BSP-4, SPEC-BSP-5, SPEC-BSP-6: a program linked with
    # ptbsp's script; RISC-V with both linkers, OR1K with GNU ld (ld.lld has
    # no OR1K).
    function(ptbsp_link_check name board cpu origin length text linker)
        add_test(NAME ${name}
                 COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DPTBSP=$<TARGET_FILE:ptbsp>
                         -DREADELF=${PTASM_READELF} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}
                         -DBOARD=${board} -DCPU=${cpu}
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/programs/${cpu}.asm
                         -DORIGIN=${origin} -DLENGTH=${length} -DTEXT=${text} -DLINKER=${linker} ${ARGN}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/link.cmake)
        set_tests_properties(${name} PROPERTIES LABELS ptbsp)
    endfunction()
    if(PTASM_READELF AND PTASM_LLD)
        ptbsp_link_check(ptbsp-link-rv32i-lld riscv-virt RV32I 0x80000000 0x8000000 0x80000000 ${PTASM_LLD}
                         "-DGLOBAL_POINTER=__global_pointer$")
    endif()
    if(PTASM_READELF AND PTASM_RISCV_LD)
        ptbsp_link_check(ptbsp-link-rv32i-gnu riscv-virt RV32I 0x80000000 0x8000000 0x80000000 ${PTASM_RISCV_LD}
                         "-DGLOBAL_POINTER=__global_pointer$" -DLINKER_FLAGS=-melf32lriscv)
    endif()
    # SPEC-BSP-7, SPEC-BSP-8: start-up code run on QEMU from reset: a main
    # checking .data was copied and .bss cleared (linked so .data must be
    # copied), and one returning 3, QEMU's exit status.
    function(ptbsp_run_check name board cpu main status qemu machine linker flags compile)
        set(expect_output "")
        if(ARGN)
            set(expect_output "${ARGV10}")
        endif()
        add_test(NAME ${name}
                 COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DPTBSP=$<TARGET_FILE:ptbsp>
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name} -DBOARD=${board} -DCPU=${cpu}
                         -DMAIN=${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/programs/${main}
                         -DSTATUS=${status} -DQEMU=${qemu} "-DMACHINE=${machine}" -DLINKER=${linker}
                         "-DLINKER_FLAGS=${flags}" "-DCOMPILE=${compile}" "-DEXPECT_OUTPUT=${expect_output}"
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/run.cmake)
        set_tests_properties(${name} PROPERTIES LABELS "ptbsp;qemu" TIMEOUT 60)
    endfunction()
    if(PTASM_OR1K_LD AND PTASM_QEMU_SYSTEM_OR1K)
        ptbsp_run_check(ptbsp-run-or1k or1k-virt OR1K OR1K-main.asm 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} --defsym=__data_source=source "")
        ptbsp_run_check(ptbsp-run-or1k-exit3 or1k-virt OR1K OR1K-exit3.asm 3 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "")
        # SPEC-BSP-8: a status with bits above the exit code's width exits 255.
        foreach(status 256 4608)
            ptbsp_run_check(ptbsp-run-or1k-exit${status} or1k-virt OR1K OR1K-exit${status}.asm 255
                            ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt" ${PTASM_OR1K_LD} "" "")
        endforeach()
        # SPEC-BSP-9, SPEC-BSP-10: a tick interrupt reaches its handler (plan 0.3:E6.T3).
        ptbsp_run_check(ptbsp-run-or1k-timer or1k-virt OR1K OR1K-timer.asm 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "")
        # SPEC-BSP-9: an unhandled illegal instruction exits 128 + 7; SPEC-BSP-10: a syscall
        # handler's change to the frame comes back.
        ptbsp_run_check(ptbsp-run-or1k-illegal or1k-virt OR1K OR1K-illegal.asm 135 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "")
        ptbsp_run_check(ptbsp-run-or1k-syscall or1k-virt OR1K OR1K-syscall.asm 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "")
        # SPEC-BSP-9: the UART's interrupt reaches its handler through the PIC (plan 0.3:E18.T63).
        ptbsp_run_check(ptbsp-run-or1k-uart or1k-virt OR1K OR1K-uart.asm 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "")
    endif()
    # The same with a main in C, built freestanding: a compiler's code started
    # by ptbsp's start-up code.
    if(PTASM_OR1K_GCC AND PTASM_OR1K_LD AND PTASM_QEMU_SYSTEM_OR1K)
        ptbsp_run_check(ptbsp-run-or1k-c or1k-virt OR1K main.c 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} --defsym=__data_source=source "${PTASM_OR1K_GCC};-ffreestanding;-O2")
        # SPEC-BSP-9, SPEC-BSP-10: a handler in C takes the frame.
        ptbsp_run_check(ptbsp-run-or1k-c-syscall or1k-virt OR1K syscall.c 0 ${PTASM_QEMU_SYSTEM_OR1K} "-M;virt"
                        ${PTASM_OR1K_LD} "" "${PTASM_OR1K_GCC};-ffreestanding;-O2")
    endif()
    if(PTASM_RISCV_LD AND PTASM_QEMU_SYSTEM_RISCV32)
        ptbsp_run_check(ptbsp-run-rv32i riscv-virt RV32I RV32I-main.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} "-melf32lriscv;--defsym=__data_source=source" "")
        ptbsp_run_check(ptbsp-run-rv32i-exit3 riscv-virt RV32I RV32I-exit3.asm 3 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        # SPEC-BSP-8: a status with bits above the exit code's width exits 255.
        foreach(status 256 4608)
            ptbsp_run_check(ptbsp-run-rv32i-exit${status} riscv-virt RV32I RV32I-exit${status}.asm 255
                            ${PTASM_QEMU_SYSTEM_RISCV32} "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        endforeach()
        # SPEC-BSP-9, SPEC-BSP-10: a machine timer interrupt reaches its handler (plan 0.3:E6.T3).
        ptbsp_run_check(ptbsp-run-rv32i-timer riscv-virt RV32I RV32I-timer.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        # SPEC-BSP-9: an unhandled illegal instruction exits 128 + 2; SPEC-BSP-10: a syscall
        # handler's changes to the frame, its PC too, come back.
        ptbsp_run_check(ptbsp-run-rv32i-illegal riscv-virt RV32I RV32I-illegal.asm 130 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        ptbsp_run_check(ptbsp-run-rv32i-syscall riscv-virt RV32I RV32I-syscall.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        # SPEC-BSP-9: the UART's interrupt through the PLIC, and a software interrupt from the
        # CLINT, reach their handlers (plan 0.3:E18.T63).
        ptbsp_run_check(ptbsp-run-rv32i-uart riscv-virt RV32I RV32I-uart.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        ptbsp_run_check(ptbsp-run-rv32i-software riscv-virt RV32I RV32I-software.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv "")
        # SPEC-BSP-8: a line through the UART, read from QEMU's serial.
        ptbsp_run_check(ptbsp-run-rv32i-hello riscv-virt RV32I RV32I-hello.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_RISCV_LD} -melf32lriscv ""
                        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/programs/RV32I-hello.txt)
    endif()
    # SPEC-BSP-12: the same programs in Renode with ptbsp's board.repl and the
    # stock CPU, each ending with its QEMU check's exit status (plan 0.3:E19.T86).
    if(PTASM_RENODE_PORTABLE AND PTASM_RISCV_LD AND Python3_FOUND)
        add_test(NAME ptbsp-renode-riscv-virt
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/renode_run.py
                         $<TARGET_FILE:ptbsp> $<TARGET_FILE:ptasm> ${PTASM_RISCV_LD}
                         ${PTASM_RENODE_PORTABLE}/renode ${CMAKE_CURRENT_BINARY_DIR}/ptbsp-renode-riscv-virt
                         ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/programs)
        set_tests_properties(ptbsp-renode-riscv-virt PROPERTIES LABELS "ptbsp;renode" TIMEOUT 900)
    endif()
    if(PTASM_LLD AND PTASM_QEMU_SYSTEM_RISCV32)
        ptbsp_run_check(ptbsp-run-rv32i-lld riscv-virt RV32I RV32I-main.asm 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_LLD} --defsym=__data_source=source "")
    endif()
    if(PTASM_CLANG_TARGETS MATCHES "riscv32" AND PTASM_LLD AND PTASM_QEMU_SYSTEM_RISCV32)
        ptbsp_run_check(ptbsp-run-rv32i-c riscv-virt RV32I main.c 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_LLD} --defsym=__data_source=source
                        "${PTASM_CLANG};--target=riscv32-unknown-elf;-march=rv32i;-mabi=ilp32;-ffreestanding;-O2")
        ptbsp_run_check(ptbsp-run-rv32i-c-syscall riscv-virt RV32I syscall.c 0 ${PTASM_QEMU_SYSTEM_RISCV32}
                        "-M;virt;-bios;none" ${PTASM_LLD} ""
                        "${PTASM_CLANG};--target=riscv32-unknown-elf;-march=rv32i;-mabi=ilp32;-ffreestanding;-O2")
    endif()
    if(PTASM_READELF AND PTASM_OR1K_LD)
        ptbsp_link_check(ptbsp-link-or1k or1k-virt OR1K 0x0 0x8000000 0xF00 ${PTASM_OR1K_LD}
                         -DRESET=0x100)
    endif()
    # SPEC-CLI-2
    add_test(NAME install-finds-machines
             COMMAND ${CMAKE_COMMAND}
                     -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}
                     -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/examples/SAP-1.asm
                     -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/SAP-1.bin.expected
                     -DVERSION=${PTASM_VERSION}
                     -DWORK=${CMAKE_CURRENT_BINARY_DIR}/install-check
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/install_check.cmake)
    # No path of the build machine in the installed binaries (plan 0.3:E21.T76):
    # only where the source-tree lookup is off, as a release build has it.
    if(NOT PTASM_SOURCE_TREE_LOOKUP)
        add_test(NAME install-no-build-paths
                 COMMAND ${CMAKE_COMMAND}
                         -DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}
                         -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/install-no-build-paths
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/install_no_build_paths.cmake)
        set_tests_properties(install-no-build-paths PROPERTIES LABELS release)
    endif()
    # A tree without git names its release from RELEASE (plan 0.3:E21.T79).
    # The test makes that tree with `git archive`, so it needs a repository
    # (`.git` is a file in a git worktree).
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
        add_test(NAME version-without-git
                 COMMAND ${CMAKE_COMMAND}
                         -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/version-without-git
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/version_without_git.cmake)
        set_tests_properties(version-without-git PROPERTIES LABELS release)
    else()
        message(STATUS "version-without-git left out: it needs a git repository")
    endif()
    # The citation names the version being built (plan 0.3:E9.T1).
    add_test(NAME citation-version
             COMMAND ${CMAKE_COMMAND} -DFILE=${CMAKE_CURRENT_SOURCE_DIR}/CITATION.cff
                     -DVERSION=${PTASM_VERSION}
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/citation.cmake)

    # SPEC-SIM-1, SPEC-SIM-2, SPEC-SIM-3, SPEC-SIM-4, SPEC-SIM-5, SPEC-SIM-6,
    # SPEC-SIM-7, SPEC-SIM-9, SPEC-SIM-10, SPEC-SIM-11, SPEC-SIM-12,
    # SPEC-SIM-13, SPEC-SIM-14, SPEC-SIM-15, SPEC-SIM-16, SPEC-SIM-17,
    # SPEC-SIM-18, SPEC-SIM-19, SPEC-SIM-20, SPEC-SIM-21, SPEC-SIM-26: ptsim's
    # command line and the target's files, as recorded.
    add_test(NAME ptsim-cli
             COMMAND ${CMAKE_COMMAND} -DPTSIM=$<TARGET_FILE:ptsim> -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ptsim-cli
                     -DMACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines
                     -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/golden
                     -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/cli.cmake)
    set_tests_properties(ptsim-cli PROPERTIES LABELS ptsim)
    # SPEC-SIM-3, SPEC-SIM-4, SPEC-SIM-5: the decoder against QEMU's own
    # (plan 0.3:E18.T57): decodetree.py
    # accepts it, and every word ptasm writes for the OR1K examples decodes
    # to the same instruction under both. Needs a QEMU source tree.
    if(PTASM_QEMU_DECODETREE AND Python3_FOUND)
        add_test(NAME ptsim-decodetree
                 COMMAND ${Python3_EXECUTABLE} ${PTASM_QEMU_DECODETREE}
                         -o ${CMAKE_CURRENT_BINARY_DIR}/ptsim-decodetree.c.inc
                         ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/golden/or1ka/insns.decode)
        set_tests_properties(ptsim-decodetree PROPERTIES LABELS "ptsim;qemu")
    endif()
    if(PTASM_QEMU_OR1K_DECODE AND Python3_FOUND)
        add_test(NAME ptsim-decode-qemu
                 COMMAND ${CMAKE_COMMAND} -DPTASM=$<TARGET_FILE:ptasm> -DPYTHON=${Python3_EXECUTABLE}
                         -DWORK=${CMAKE_CURRENT_BINARY_DIR}/ptsim-decode-qemu
                         -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}
                         -DTHEIRS=${PTASM_QEMU_OR1K_DECODE}
                         -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/decode.cmake)
        set_tests_properties(ptsim-decode-qemu PROPERTIES LABELS "ptsim;qemu")
    endif()
    # SPEC-SIM-25: the Renode target's tlib library builds (plan
    # 0.3:E19.T25), copied beside a Renode's own.
    if(PTASM_RENODE_SOURCE AND PTASM_QEMU_DECODETREE AND Python3_FOUND)
        add_test(NAME ptsim-renode-build
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/renode_build.py
                         $<TARGET_FILE:ptsim> ${CMAKE_CURRENT_SOURCE_DIR}/scripts/register_renode.py
                         ${PTASM_RENODE_SOURCE} ${PTASM_QEMU_DECODETREE}
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json
                         ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-build
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/riscv-virt.board.json)
        set_tests_properties(ptsim-renode-build PROPERTIES LABELS "ptsim;renode" TIMEOUT 3600
                             FIXTURES_SETUP ptsim-renode-library)
    endif()
    # SPEC-SIM-25: the generated CPU in Renode beside the stock RiscV32
    # (plan 0.3:E19.T25): count.asm ends with the same PC and registers.
    if(PTASM_RENODE_SOURCE AND PTASM_QEMU_DECODETREE AND PTASM_RENODE_PORTABLE AND PTASM_RISCV_LD AND Python3_FOUND)
        add_test(NAME ptsim-renode-run
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/renode_run.py
                         $<TARGET_FILE:ptsim> ${CMAKE_CURRENT_SOURCE_DIR}/scripts/register_renode.py
                         ${PTASM_RENODE_SOURCE} ${PTASM_QEMU_DECODETREE}
                         ${CMAKE_CURRENT_SOURCE_DIR}/machines/RV32I.json ${PTASM_RENODE_PORTABLE}/renode
                         $<TARGET_FILE:ptasm> ${PTASM_RISCV_LD}
                         ${CMAKE_CURRENT_SOURCE_DIR}/tests/debug/count.asm
                         ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-run)
        set_tests_properties(ptsim-renode-run PROPERTIES LABELS "ptsim;renode" TIMEOUT 3600)
    endif()
    # SPEC-BSP-12: board.repl with --renode-cpu Riscva loads in Renode, and
    # programs run on the generated CPU end as on QEMU (plan 0.3:E19.T109).
    if(TEST ptsim-renode-build AND PTASM_RENODE_PORTABLE AND PTASM_RISCV_LD)
        add_test(NAME ptbsp-renode-riscva
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/renode_run.py
                         $<TARGET_FILE:ptbsp> $<TARGET_FILE:ptasm> ${PTASM_RISCV_LD}
                         ${PTASM_RENODE_PORTABLE}/renode ${CMAKE_CURRENT_BINARY_DIR}/ptbsp-renode-riscva
                         ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptbsp/programs
                         ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-build)
        set_tests_properties(ptbsp-renode-riscva PROPERTIES LABELS "ptbsp;renode" TIMEOUT 900
                             FIXTURES_REQUIRED ptsim-renode-library)
    endif()
    # The three-way check (plans 0.3:E18.T60, T24): ptsim's or1ka and riscv32a
    # built in QEMU beside its own or1k and riscv32, and each CPU's semantics
    # programs (and GCC's output, for OR1K) run on both and on the semantics
    # tester, all equal but for the known differences: exceptions, privilege
    # and the SPRs included. Then the debugger hooks (plan 0.3:E18.T18): GDB's remote
    # protocol, a GDB session with GDB for OpenRISC 1000 when it is found
    # (PTASM_OR1K_GDB), and a GDB session (PTASM_GDB, plan 0.3:E18.T62's F13)
    # and an LLDB session on RV32I's. Then the
    # interrupts (plan 0.3:E18.T63): a
    # timer and a UART interrupt on each CPU and RISC-V's software interrupt,
    # each program on both emulators. A QEMU build is slow: at release, or
    # with PTASM_QEMU_MODEL.
    if((PTASM_RELEASE_TESTS OR PTASM_QEMU_MODEL) AND PTASM_QEMU_DECODETREE AND Python3_FOUND)
        cmake_path(GET PTASM_QEMU_DECODETREE PARENT_PATH qemu_scripts)
        cmake_path(GET qemu_scripts PARENT_PATH qemu_source)
        set(model_gcc "-")
        if(PTASM_OR1K_GCC)
            set(model_gcc ${PTASM_OR1K_GCC})
        endif()
        set(model_gdb "-")
        if(PTASM_OR1K_GDB)
            set(model_gdb ${PTASM_OR1K_GDB})
        endif()
        set(model_lldb "-")
        if(PTASM_LLDB)
            set(model_lldb ${PTASM_LLDB})
        endif()
        # The interrupt programs (plan 0.3:E18.T63), linked as ptbsp's run checks link them.
        set(model_or1k_ld "-")
        if(PTASM_OR1K_LD)
            set(model_or1k_ld ${PTASM_OR1K_LD})
        endif()
        set(model_riscv_ld "-")
        if(PTASM_RISCV_LD)
            set(model_riscv_ld ${PTASM_RISCV_LD})
        endif()
        set(model_riscv_gdb "-")
        if(PTASM_GDB)
            set(model_riscv_gdb ${PTASM_GDB})
        endif()
        # SPEC-SIM-19, SPEC-SIM-20, SPEC-SIM-21, SPEC-SIM-23
        add_test(NAME ptsim-qemu-model
                 COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/qemu_model.py
                         $<TARGET_FILE:ptasm> $<TARGET_FILE:ptsim> ${CMAKE_CURRENT_SOURCE_DIR} ${qemu_source}
                         ${CMAKE_CURRENT_BINARY_DIR}/ptsim-qemu-model ${model_gcc} ${model_gdb} ${model_lldb}
                         $<TARGET_FILE:ptbsp> ${model_or1k_ld} ${model_riscv_ld} ${model_riscv_gdb})
        set_tests_properties(ptsim-qemu-model PROPERTIES LABELS "ptsim;qemu-model" TIMEOUT 7200
                             FIXTURES_SETUP ptsim-qemu-emulators)
        # The Renode model against the stock models (plan 0.3:E19.T87): every
        # RV32I program of the check above on the generated Renode CPU, Renode's
        # stock RiscV32 and the QEMU model's riscv32a (the build the test above
        # leaves), end states equal but for the listed splits.
        if(PTASM_RENODE_SOURCE AND PTASM_RENODE_PORTABLE)
            # SPEC-SIM-25
            add_test(NAME ptsim-renode-stock
                     COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/ptsim/renode_model.py
                             $<TARGET_FILE:ptasm> $<TARGET_FILE:ptsim> ${CMAKE_CURRENT_SOURCE_DIR}
                             ${PTASM_RENODE_PORTABLE}/renode
                             ${CMAKE_CURRENT_BINARY_DIR}/ptsim-qemu-model/build/qemu-system-riscv32a
                             ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-stock
                             --built ${CMAKE_CURRENT_BINARY_DIR}/ptsim-renode-build)
            set_tests_properties(ptsim-renode-stock PROPERTIES LABELS "ptsim;renode" TIMEOUT 1800
                                 FIXTURES_REQUIRED "ptsim-renode-library;ptsim-qemu-emulators")
        endif()
    endif()
endif()

# --- run-my-source: fast-iteration build mode. Builds only the `ptasm`
# executable (no doctest suites, no ANTLR regen) and runs it against
# a dedicated scratch pair meant for iterating purely on a machine file --
# examples/my-source.asm + machines/my-cpu.json, not any of the named CPU
# targets (SAP-1, AMD64, TESTCPU-0, ...). Edit those two files freely; also
# wired into ctest (see tests/test_examples.cpp) as a golden-file check.
add_custom_target(run-my-source
    COMMAND ptasm "${CMAKE_CURRENT_SOURCE_DIR}/examples/my-source.asm" -m "${CMAKE_CURRENT_SOURCE_DIR}/machines/my-cpu.json" -f bin
    DEPENDS ptasm
    COMMENT "Assembling examples/my-source.asm against machines/my-cpu.json only -- skips the test suite and parser regen"
    VERBATIM
)

# clang-tidy: scoped to our own hand-written targets only. Deliberately NOT
# ptasm-asm-generated (ANTLR-generated code) or any CPM-fetched dependency
# (antlr4_static/antlr4_shared, doctest, gtest) -- those aren't ours to lint,
# and linting them made a from-scratch clang-tidy run grind through hundreds
# of vendored files. Setting CMAKE_CXX_CLANG_TIDY as a cache variable would
# apply to every target in the whole build tree, which is exactly that
# mistake; setting the property only on these targets avoids it.
set(PTASM_OWN_TARGETS ptasm-lib ptasm-core ptasm test_examples test_source test_encoding test_elf test_errors
    test_frames test_machine_file test_semantics test_cli test_diagnostics test_instruction_set ptbsp ptsim ptsim-core test_ptsim)
if(DEFINED PTASM_CLANG_TIDY)
    set_target_properties(${PTASM_OWN_TARGETS} PROPERTIES CXX_CLANG_TIDY "${PTASM_CLANG_TIDY}")
endif()

# The compiler's warnings on the same targets, and only those (plan
# 0.3:E26.T66): generated and fetched code keeps its own flags, and the
# ANTLR runtime's headers are system headers, so their warnings aren't ours.
# The `test` preset makes them errors. -Wmissing-field-initializers is off:
# GCC warns on a designated initializer that leaves fields to their default
# member initializers, the way ptasm's structs are meant to be made, where
# Clang doesn't.
option(PTASM_WERROR "Make the compiler's warnings errors on ptasm's own targets" OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    foreach(own IN LISTS PTASM_OWN_TARGETS)
        if(TARGET ${own}) # the test suites only with BUILD_TESTING
            target_compile_options(${own} PRIVATE -Wall -Wextra -Wpedantic -Wno-missing-field-initializers
                                                  $<$<BOOL:${PTASM_WERROR}>:-Werror>)
        endif()
    endforeach()
    get_target_property(antlr_includes antlr4_static INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(antlr4_static PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${antlr_includes}")
endif()

# Labels for a user's minimum check of a ptasm build (the safety manual's
# AoU-2): `standalone` on the tests that need nothing beyond the built
# binaries, and one label per CPU on the tests named for it, so that
# `ctest -L standalone` and `ctest -L rv32i` (say) run that minimum. Which
# tests are standalone is reviewed with each release (GETTING_STARTED).
if(BUILD_TESTING)
    get_property(ptasm_all_tests DIRECTORY PROPERTY TESTS)
    # Without the source-tree lookup (the release preset) a test's bare -m
    # name still finds the tree's machines/, through $PTASM_MACHINES.
    if(NOT PTASM_SOURCE_TREE_LOOKUP)
        foreach(ptasm_test IN LISTS ptasm_all_tests)
            if(ptasm_test STREQUAL "install-finds-machines" OR ptasm_test STREQUAL "install-no-build-paths")
                continue() # these test the installed folder alone
            endif()
            set_property(TEST ${ptasm_test} APPEND PROPERTY ENVIRONMENT
                         "PTASM_MACHINES=${CMAKE_CURRENT_SOURCE_DIR}/machines")
        endforeach()
    endif()
    foreach(ptasm_test IN LISTS ptasm_all_tests)
        set(ptasm_labels "")
        if(ptasm_test MATCHES "^(test_[a-z_]+|cli-[a-z-]+|ident-[a-z0-9-]+|machine-file-includes|att-twins-match-intel)$")
            list(APPEND ptasm_labels standalone)
        endif()
        # The checks of the repository's own files, which need no build:
        # scripts/verify.sh runs them first.
        if(ptasm_test MATCHES "^(cpu-json-schema|ticket-tracker-in-sync|sbom-in-sync|spec-trace|trace-self-test|change-record|compliance-map|records-self-test|man-page-generated|man-page-lint|man-page-lint-ptbsp|man-page-lint-ptsim|amd64-json-generated|citation-version)$")
            list(APPEND ptasm_labels static)
        endif()
        string(TOLOWER "${ptasm_test}" ptasm_lower)
        foreach(ptasm_cpu IN ITEMS rv32i or1k amd64 i386 msp430 testcpu-0 sap-1)
            if(ptasm_lower MATCHES "(^|-)${ptasm_cpu}(-|$)")
                list(APPEND ptasm_labels ${ptasm_cpu})
            endif()
        endforeach()
        # Named for what they compile, not the CPU: clang's x86-64 output,
        # and the RV32I program the LLDB sessions debug.
        if(ptasm_lower MATCHES "^compiler-(survey|pic|noplt)-" AND NOT ptasm_lower MATCHES "amd64")
            list(APPEND ptasm_labels amd64)
        elseif(ptasm_lower MATCHES "^testcpu0-")
            list(APPEND ptasm_labels testcpu-0)
        elseif(ptasm_lower MATCHES "^debug-(lldb|gdb)-")
            list(APPEND ptasm_labels rv32i)
        endif()
        if(ptasm_labels)
            get_test_property(${ptasm_test} LABELS ptasm_existing)
            if(NOT ptasm_existing)
                set(ptasm_existing "")
            endif()
            set_tests_properties(${ptasm_test} PROPERTIES LABELS "${ptasm_existing};${ptasm_labels}")
        endif()
    endforeach()
endif()

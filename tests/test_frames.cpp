// .cfi_*: unwind information (plan 0.2:E4.T3). AMD64 is compared with
// llvm-mc whole (compiler-frames-amd64, the survey); here, RV32I's and
// OR1K's frames against their reference assemblers' bytes, the CIE's
// facts as each machine file gives or implies them, and the errors.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Abi.h"
#include "ptasm/writers/Dwarf.h"

#include "harness.h"

namespace {

std::vector<char> bytesOf(const std::string& hex) {
    std::vector<char> bytes;
    for (size_t at = 0; at + 1 < hex.size(); at += 2) {
        constexpr int kHex = 16;
        bytes.push_back(static_cast<char>(std::stoi(hex.substr(at, 2), nullptr, kHex)));
    }
    return bytes;
}

std::string machineFile(const std::string& name) {
    return std::string(PTASM_SOURCE_DIR) + "/machines/" + name + ".json";
}

} // namespace

// SPEC-DIR-40, SPEC-DIR-41, SPEC-DIR-42, SPEC-ELF-29
TEST_CASE("RV32I's .eh_frame is llvm-mc's for the same function") {
    std::string diagnosticsText;
    Bom const bom = assembleText(".TEXT\n.EXTERN puts\ngoodbye:\n.cfi_startproc\nADDI R2, R2, -16\n"
                                 ".cfi_def_cfa_offset 16\nSW R1, [R2 + 12]\n.cfi_offset R1, -4\nJAL R1, puts\n"
                                 "LW R1, [R2 + 12]\n.cfi_restore R1\nADDI R2, R2, 16\n.cfi_def_cfa_offset 0\nRET\n"
                                 ".cfi_endproc\n",
                                 machineFile("RV32I"), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<DebugSection> const sections = buildFrames(bom, 0);
    REQUIRE(sections.size() == 1);
    CHECK(sections[0].name == ".eh_frame");
    CHECK(sections[0].allocated);
    // llvm-mc -triple=riscv32 -mattr=-relax, readelf -x .eh_frame.
    CHECK(sections[0].bytes == bytesOf("1000000000000000017a5200017c01011b0c02001800000018000000000000001800000000"
                                       "440e1044810148c1440e00"));
    REQUIRE(sections[0].references.size() == 1);
    CHECK(sections[0].references[0].pcRelative);
    CHECK(sections[0].references[0].offset == 0x1c);
}

// SPEC-DIR-40, SPEC-ELF-29
TEST_CASE("OR1K's .eh_frame is GNU as's, but for the CIE's def_cfa (the same rule, written as def_cfa_register)") {
    std::string diagnosticsText;
    Bom const bom = assembleText(".TEXT\n.EXTERN sink\nf:\n.cfi_startproc\nl.addi r1, r1, -16\n.cfi_def_cfa_offset 16\n"
                                 "l.sw [r1 + 12], r9\n.cfi_offset r9, -4\nl.jal sink\nl.nop\nl.lwz r9, [r1 + 12]\n"
                                 "l.jr r9\nl.addi r1, r1, 16\n.cfi_def_cfa_offset 0\n.cfi_restore 9\n.cfi_endproc\n",
                                 machineFile("OR1K"), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<DebugSection> const sections = buildFrames(bom, 0);
    REQUIRE(sections.size() == 1);
    // or1k-elf-as, with its CIE's 0d 01 (def_cfa_register r1) as 0c 01 00 (def_cfa r1, 0) in its nop's place.
    CHECK(sections[0].bytes == bytesOf("0000001000000000017a5200047c09011b0c01000000001800000018000000000000001c00"
                                       "410e10418901450e00c900"));
}

// SPEC-DIR-40, SPEC-SEM-14, SPEC-SEM-16
TEST_CASE("The CIE's facts: worked out from abi where left out, as written where given") {
    std::string diagnosticsText;
    struct Expected {
        const char* machine = nullptr;
        int cfa{};
        int64_t cfaOffset{};
        int returnColumn{};
        std::optional<int64_t> returnAt;
        int64_t codeAlign{};
        int64_t dataAlign{};
    };
    for (const Expected& expected :
         {Expected{.machine = "AMD64", .cfa = 7, .cfaOffset = 8, .returnColumn = 16, .returnAt = 8, .codeAlign = 1,
                   .dataAlign = -8},
          Expected{.machine = "RV32I", .cfa = 2, .cfaOffset = 0, .returnColumn = 1, .returnAt = std::nullopt,
                   .codeAlign = 1, .dataAlign = -4},
          Expected{.machine = "OR1K", .cfa = 1, .cfaOffset = 0, .returnColumn = 9, .returnAt = std::nullopt,
                   .codeAlign = 4, .dataAlign = -4},
          Expected{.machine = "TESTCPU-0", .cfa = 7, .cfaOffset = 2, .returnColumn = 6, .returnAt = 2, .codeAlign = 1,
                   .dataAlign = -2}}) {
        CAPTURE(expected.machine);
        Bom const bom = assembleText("", machineFile(expected.machine), diagnosticsText);
        std::string problem;
        std::optional<ptasm::UnwindRules> const rules = ptasm::unwindRules(bom.machine, problem);
        REQUIRE(rules.has_value());
        if (rules) {
            CHECK(rules->cfa == expected.cfa);
            CHECK(rules->cfaOffset == expected.cfaOffset);
            CHECK(rules->returnColumn == expected.returnColumn);
            CHECK(rules->returnAt == expected.returnAt);
            CHECK(rules->codeAlign == expected.codeAlign);
            CHECK(rules->dataAlign == expected.dataAlign);
        }
    }
}

// SPEC-DIR-46, SPEC-MF-45
TEST_CASE("A frame's rules sit at the line after them, by DWARF number; AMD64's numbers are LLVM's") {
    std::string diagnosticsText;
    Bom const bom = assembleText(".cfi_startproc\n.BYTE 1, 2\n.cfi_def_cfa_offset 4\n.BYTE 3\n.cfi_offset R3, -4\n"
                                 ".cfi_remember_state\n.cfi_endproc\n",
                                 machineFile("TESTCPU-0"), diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.frames.size() == 1);
    CHECK(bom.frames[0].start == 0);
    CHECK(bom.frames[0].end == 3);
    REQUIRE(bom.frames[0].rules.size() == 3);
    CHECK(bom.frames[0].rules[0].offset == 2);
    CHECK(bom.frames[0].rules[0].value == 4);
    CHECK(bom.frames[0].rules[1].offset == 3);
    CHECK(bom.frames[0].rules[1].reg == 3);
    CHECK(bom.frames[0].rules[2].op == FrameRule::Op::rememberState);
    Bom const amd64 = assembleText(".TEXT\nf:\n.cfi_startproc\n.cfi_offset %rcx, -16\n.cfi_offset R2, -24\n"
                                   ".cfi_offset %rip, -8\n.cfi_endproc\n",
                                   machineFile("AMD64"), diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(amd64.frames.size() == 1);
    REQUIRE(amd64.frames[0].rules.size() == 3);
    CHECK(amd64.frames[0].rules[0].reg == 2); // rcx: encoding 1, DWARF 2
    CHECK(amd64.frames[0].rules[1].reg == 1); // R2 is rdx: DWARF 1
    CHECK(amd64.frames[0].rules[2].reg == 16);
}

// SPEC-DIR-40, SPEC-DIR-46, SPEC-MF-45
TEST_CASE(".cfi_* errors") {
    std::string diagnosticsText;
    auto const errorsOf = [&](const std::string& source, const std::string& machine) {
        assembleText(source, machineFile(machine), diagnosticsText);
        return diagnosticsText;
    };
    CHECK(errorsOf(".cfi_def_cfa_offset 8\n", "TESTCPU-0") ==
          "test.asm:1: error: '.cfi_def_cfa_offset' is outside a .cfi_startproc ... .cfi_endproc\n");
    CHECK(errorsOf(".cfi_startproc\n.BYTE 0\n", "TESTCPU-0") == "test.asm:1: error: '.cfi_startproc' has no .cfi_endproc\n");
    CHECK(errorsOf(".cfi_startproc\n.cfi_startproc\n.cfi_endproc\n", "TESTCPU-0") ==
          "test.asm:2: error: '.cfi_startproc' inside another: no .cfi_endproc since line 1\n");
    CHECK(errorsOf(".cfi_startproc\n.cfi_offset R3, -3\n.cfi_endproc\n", "TESTCPU-0") ==
          "test.asm:2: error: offset -3 isn't a multiple of the data alignment (-2)\n");
    CHECK(errorsOf(".cfi_startproc\n.cfi_escape 0\n.cfi_endproc\n", "TESTCPU-0").find(
              "'.cfi_escape' isn't one ptasm writes") != std::string::npos);
    CHECK(errorsOf(".cfi_startproc\n.cfi_offset R3\n.cfi_endproc\n", "TESTCPU-0") ==
          "test.asm:2: error: .cfi_offset takes a register and an offset\n");
    CHECK(errorsOf(".TEXT\nf:\n.cfi_startproc\n.cfi_offset %eax, -16\n.cfi_endproc\n", "AMD64") ==
          "test.asm:4: error: 'eax' has no DWARF register number (the machine file's \"dwarf\" for it)\n");
    CHECK(errorsOf(".cfi_startproc\n.cfi_endproc\n.cfi_startproc\n.cfi_endproc\n", "SAP-1") ==
          "test.asm:1: error: .cfi_startproc: the machine file's abi names no stack register (abi.stack, or "
          "abi.unwind.cfa)\n");
    assembleText(".cfi_startproc\n.cfi_endproc\n", machineFile("TESTCPU-0"), diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find("'pcrel32', for .eh_frame's pointer") != std::string::npos);
}

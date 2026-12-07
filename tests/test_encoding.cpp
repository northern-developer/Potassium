// Encoding: forms, fields, PC-relative distances, byte order, address checks, -f bin layout.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/assembler/Syntax.h"

#include "ptasm/writers/BinWriter.h"

#include "harness.h"

// SPEC-EXPR-14
TEST_CASE("[RIP + label] encodes the distance from the next instruction, not the label's address") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // start at 0x10; the first LEA ends at 0x18, the second at 0x1F.
    const Bom bom = assembleText(".ORG 0x10\nstart: RET\nLEA R6, [RIP + start]\nLEA R6, [RIP + start]\n",
                                 base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    const std::vector<Statement>& lines = bom.sections.front().lines;
    CHECK(lines[1].bytes == std::vector<std::uint8_t>{0x48, 0x8d, 0x35, 0xf8, 0xff, 0xff, 0xff}); // 0x10 - 0x18
    CHECK(lines[2].bytes == std::vector<std::uint8_t>{0x48, 0x8d, 0x35, 0xf1, 0xff, 0xff, 0xff}); // 0x10 - 0x1F
}

// SPEC-SEC-3, SPEC-SEC-4, SPEC-ENC-6, SPEC-OUT-1
TEST_CASE("-f bin lays sections out in order, each aligned, after any .ORG content") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    Bom bom = assembleText(".TEXT\nRET\n.DATA\n.ALIGN 4\nv: .LONG 7\n", base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    std::ostringstream bin;
    BinWriter().write(bom, bin);
    CHECK(bin.str() == std::string("\xC3\x00\x00\x00\x07\x00\x00\x00", 8));

    bom = assembleText(".ORG 0x10\nRET\n.DATA\nv: .BYTE 0x01\n", base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.symbols.values().at("V") == 0x11);
}

TEST_CASE("A rel field to the same section is resolved by the assembler, with no relocation") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nLEA R6, [RIP + here]\nhere: RET\n", base + "/machines/AMD64.json", diagnosticsText,
                                 {.format = "elf"});
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    CHECK(sectionRelocations(bom.sections.front()).empty());
    CHECK(bom.sections.front().lines.front().bytes == std::vector<std::uint8_t>{0x48, 0x8d, 0x35, 0x00, 0x00, 0x00, 0x00});
}

TEST_CASE("A jump target encodes as a distance, to a local or a .GLOBAL label") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\n.GLOBAL gfn\nCALL lfn\nCALL gfn\nlfn: RET\ngfn: RET\n",
                                 base + "/machines/AMD64.json", diagnosticsText, {.format = "bin"});
    CHECK(diagnosticsText.empty());
    const std::vector<Statement>& lines = bom.sections.front().lines;
    CHECK(lines[0].bytes == std::vector<std::uint8_t>{0xe8, 0x05, 0x00, 0x00, 0x00}); // lfn at 10, field ends at 5
    CHECK(lines[1].bytes == std::vector<std::uint8_t>{0xe8, 0x01, 0x00, 0x00, 0x00}); // gfn at 11, field ends at 10
}

// SPEC-MF-23, SPEC-ENC-2
TEST_CASE("Big-endian instructions are stored most significant byte first, as GAS does") {
    std::string diagnosticsText;
    const Bom bom = assembleText("start: MOVEL 0x12345678\nBRAS start\nNOP\n",
                                 bigEndianCpu(), diagnosticsText);
    CHECK(diagnosticsText.empty());
    const std::vector<Statement>& lines = bom.sections.front().lines;
    REQUIRE(lines.size() == 3);
    CHECK(lines[0].bytes == std::vector<std::uint8_t>{0x20, 0x3c, 0x12, 0x34, 0x56, 0x78}); // llvm-mc -triple=m68k
    CHECK(lines[1].bytes == std::vector<std::uint8_t>{0x60, 0xf8}); // start - (6 + 2)
    CHECK(lines[2].bytes == std::vector<std::uint8_t>{0x4e, 0x71});
}

// SPEC-MF-23
TEST_CASE("Big-endian data directives are stored most significant byte first") {
    std::string diagnosticsText;
    const Bom bom = assembleText(".WORD 0x2233\n.LONG 0x44556677\n.QUAD 0x8899aabbccddeeff\n",
                                 bigEndianCpu(), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0xcc,
                                               0xdd, 0xee, 0xff}); // or1k-elf-as .short/.long/.quad
}

// SPEC-MF-24
TEST_CASE("machine.description.relOffset: a pcrel distance counts from the branch itself or from the next instruction") {
    std::string diagnosticsText;
    const std::string source = ".ORG 0x10\nstart: B fwd\nfwd: B start\n";
    Bom bom = assembleText(source, branchCpu("before"), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.machine.description.relOffset == RelOffset::before);
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x10, 0x03, 0xaa, 0x10, 0xfd, 0xaa}); // 0x13 - 0x10, 0x10 - 0x13
    bom = assembleText(source, branchCpu("after"), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.machine.description.relOffset == RelOffset::after);
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x10, 0x00, 0xaa, 0x10, 0xfa, 0xaa}); // 0x13 - 0x13, 0x10 - 0x16
}

// SPEC-DIR-17, SPEC-ENC-9
TEST_CASE(".ADDR is addressBits rounded up to a power of two bytes, and may refer forward") {
    std::string diagnosticsText;
    Bom bom = assembleText(".ORG 0x10\n.ADDR here\nhere: NOP\n", dataCpu(kAddress16), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x12, 0x00, 0x00});
    bom = assembleText(".ORG 0x10\n.ADDR here\nhere: NOP\n", dataCpu(kAddress24), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x14, 0x00, 0x00, 0x00, 0x00});
    bom = assembleText(".ORG 0x10\n.ADDR here\nhere: NOP\n", dataCpu(kAddress64), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x18, 0, 0, 0, 0, 0, 0, 0, 0x00});
    bom = assembleText(".ORG 0x10\n.ADDR here\nhere: NOP\n", dataCpu(kAddress32, "big"), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x00, 0x00, 0x00, 0x14, 0x00});
}

// SPEC-DIR-21
TEST_CASE(".ADDR's values lie in the address range, a one-byte slot too (KD-12)") {
    const std::string sap1 = std::string(PTASM_SOURCE_DIR) + "/machines/SAP-1.json"; // 4-bit addresses, 1-byte slots
    std::string diagnosticsText;
    Bom const bom = assembleText(".ORG 0\n.ADDR 15\n", sap1, diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x0F});
    assembleText(".ORG 0\n.ADDR 16\n.ADDR -1\n", sap1, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: 16 doesn't fit a 4-bit address\n"
                             "test.asm:3: error: -1 doesn't fit a 4-bit address\n");
}

// SPEC-EXPR-17, SPEC-MF-61
TEST_CASE("AT&T scaled-index operand encodes base, index, displacement and log2 scale into separate fields") {
    const std::array<ScaledIndexCase, 8> cases{{
        {.operand = "8(%R1,%R2,1)", .byte1 = 0b00'010'001, .byte2 = 8},
        {.operand = "8(%R1,%R2,2)", .byte1 = 0b01'010'001, .byte2 = 8},
        {.operand = "8(%R1,%R2,4)", .byte1 = 0b10'010'001, .byte2 = 8},
        {.operand = "8(%R1,%R2,8)", .byte1 = 0b11'010'001, .byte2 = 8},
        {.operand = "-4(%R3,%R5,8)", .byte1 = 0b11'101'011, .byte2 = 0xFC}, // negative displacement, two's complement
        {.operand = "5(%R6,%R1,4)", .byte1 = 0b10'001'110, .byte2 = 5},     // swapped registers of the case below
        {.operand = "5(%R1,%R6,4)", .byte1 = 0b10'110'001, .byte2 = 5},
        {.operand = "0(%R0,%R7,2)", .byte1 = 0b01'111'000, .byte2 = 0},
    }};
    for (const ScaledIndexCase& scaledIndexCase : cases) {
        checkScaledIndex(scaledIndexCase);
    }
}

TEST_CASE("AT&T scaled-index operand: other operand shapes do not match the scaled-index rule") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/TESTCPU-0.json";
    const AssembleOptions att{.syntax = Syntax::att};
    std::string diagnosticsText;

    // Plain base+displacement isn't the scaled-index mode.
    assembleText(".ORG 0\n    AAZ 4(%R1)\n", cpu, diagnosticsText, att);
    CHECK(diagnosticsText ==
          "test.asm:2: error: AAZ has no '[reg + imm]' form\n"
          "test.asm:2: note: AAZ accepts: [reg + reg * imm + imm|local|reloc]\n");

    // An extra operand changes the rule key.
    assembleText(".ORG 0\n    AAZ 4(%R1,%R2,2), %R3\n", cpu, diagnosticsText, att);
    CHECK(diagnosticsText == "test.asm:2: error: AAZ has no 'reg, [reg + reg * imm + imm]' form\n"
                             "test.asm:2: note: AAZ accepts: [reg + reg * imm + imm|local|reloc]\n");

    // The scale must be a number, not a register.
    assembleText(".ORG 0\n    AAZ 4(%R1,%R2,%R3)\n", cpu, diagnosticsText, att);
    CHECK(!diagnosticsText.empty());
}

// SPEC-EXPR-10, SPEC-MF-56, SPEC-MF-64
TEST_CASE("Address parts: %hi rounds, %lo sign-extends, and SW's %lo is split, as GNU as encodes them") {
    std::string diagnosticsText;
    const Bom bom = assembleText(kAddressPartsSource, addressPartsCpu(), diagnosticsText);
    CHECK(diagnosticsText.empty());
    const std::vector<Statement>& lines = bom.sections.front().lines;
    REQUIRE(lines.size() == 6);
    // riscv64-unknown-elf-as -march=rv32i: lui a0, %hi(0x12345fff); addi a0, a0, %lo(...); sw a1, %lo(0x12345678)(a0)
    CHECK(lines[0].bytes == std::vector<std::uint8_t>{0x37, 0x65, 0x34, 0x12});
    CHECK(lines[1].bytes == std::vector<std::uint8_t>{0x13, 0x05, 0xf5, 0xff});
    CHECK(lines[2].bytes == std::vector<std::uint8_t>{0x23, 0x2c, 0xb5, 0x66});
}

// SPEC-EXPR-10, SPEC-MF-64
TEST_CASE("An address part checks the whole address, not the field; a part with no form is reported") {
    std::string diagnosticsText;
    assembleText(".TEXT\nLUI R10, %hi(0x100000000)\n", addressPartsCpu(), diagnosticsText);
    CHECK(diagnosticsText.find("%hi(4294967296) isn't a 32-bit address") != std::string::npos);
    assembleText(".TEXT\nLUI R10, %lo(0x10)\n", addressPartsCpu(), diagnosticsText);
    CHECK(diagnosticsText.find("LUI has no 'reg, %lo(imm)' form\ntest.asm:2: note: LUI accepts: reg, "
                               "%hi(imm|local|reloc); reg, imm") != std::string::npos);
    assembleText(".DATA\n.LONG %lo(0x10)\n", addressPartsCpu(), diagnosticsText);
    CHECK_FALSE(diagnosticsText.empty()); // a part is an operand's, not data's
}

// SPEC-EXPR-10
TEST_CASE("Address parts in AT&T syntax: $%hi(x) and %lo(x)(%reg)") {
    std::string diagnosticsText;
    const Bom bom = assembleText(".TEXT\nLUI $%hi(0x12345fff), %R10\nADDI $%lo(0x12345fff), %R10, %R10\n"
                                 "SW %lo(0x12345678)(%R10), %R11\n",
                                 addressPartsCpu(), diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) ==
          std::vector<std::uint8_t>{0x37, 0x65, 0x34, 0x12, 0x13, 0x05, 0xf5, 0xff, 0x23, 0x2c, 0xb5, 0x66});
}

// SPEC-MF-72, SPEC-MF-73, SPEC-MF-81
TEST_CASE("A form chosen by operand width and value range, as llvm-mc chooses (plan 0.2:E1.T2)") {
    const std::string machine = std::string(PTASM_SOURCE_DIR) + "/tests/fixtures/widths-cpu.json";
    auto const bytesOf = [&](const std::string& source, Syntax syntax, std::string& diagnosticsText) {
        Bom const bom = assembleText(source, machine, diagnosticsText, {.syntax = syntax});
        std::vector<std::uint8_t> bytes;
        for (const Section& section : bom.sections) {
            for (const Statement& line : section.lines) {
                bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
            }
        }
        return bytes;
    };
    std::string diagnosticsText;
    // llvm-mc 21's bytes for the same lines.
    std::vector<std::uint8_t> const expected = {
        0x48, 0x83, 0xc1, 0x08,                                     // addq $8, %rcx: imm8
        0x48, 0x81, 0xc1, 0xe8, 0x03, 0x00, 0x00,                   // addq $1000, %rcx: imm32
        0x83, 0xc1, 0x08,                                           // addl $8, %ecx
        0x81, 0xc1, 0xc8, 0x00, 0x00, 0x00,                         // addl $200, %ecx: 200 isn't a signed 8 bits
        0x83, 0x41, 0x08, 0xff,                                     // addl $-1, 8(%rcx): disp8, imm8
        0x83, 0x81, 0xe8, 0x03, 0x00, 0x00, 0x01,                   // addl $1, 1000(%rcx): disp32
        0x81, 0x41, 0x08, 0xe8, 0x03, 0x00, 0x00,                   // addl $1000, 8(%rcx)
        0x81, 0x81, 0xe8, 0x03, 0x00, 0x00, 0xe8, 0x03, 0x00, 0x00, // addl $1000, 1000(%rcx)
    };
    CHECK(bytesOf("addq $8, %rcx\naddq $1000, %rcx\naddl $8, %ecx\naddl $200, %ecx\naddl $-1, 8(%rcx)\n"
                  "addl $1, 1000(%rcx)\naddl $1000, 8(%rcx)\naddl $1000, 1000(%rcx)\n",
                  Syntax::att, diagnosticsText) == expected);
    CHECK(diagnosticsText.empty());
    // Intel: the width from the registers, or `dword ptr`; a constant from .EQU.
    CHECK(bytesOf("N .EQU 8\nadd rcx, N\nadd dword ptr [rcx + 8], -1\n", Syntax::intel, diagnosticsText) ==
          std::vector<std::uint8_t>{0x48, 0x83, 0xc1, 0x08, 0x83, 0x41, 0x08, 0xff});
    // An alias gives a memory operand's width.
    CHECK(bytesOf("addlong $-1, 8(%rcx)\n", Syntax::att, diagnosticsText) ==
          std::vector<std::uint8_t>{0x83, 0x41, 0x08, 0xff});

    bytesOf("addl $1, %rcx\n", Syntax::att, diagnosticsText);
    CHECK(diagnosticsText.find("the suffix says 32 bits, and no register operand is 32-bit") != std::string::npos);
    bytesOf("add [rcx + 8], 1\n", Syntax::intel, diagnosticsText);
    CHECK(diagnosticsText.find("ADD has no '[reg64 + imm], imm' form (the memory operand's width isn't given") !=
          std::string::npos);
    bytesOf("add rcx, eax\n", Syntax::intel, diagnosticsText);
    CHECK(diagnosticsText.find("ADD has no 'reg64, reg32' form") != std::string::npos);
    bytesOf("add tbyte ptr [rcx + 8], 1\n", Syntax::intel, diagnosticsText);
    CHECK(diagnosticsText.find("'tbyte ptr' isn't a width this machine file names") != std::string::npos);
}

// SPEC-MF-76, SPEC-MF-77
TEST_CASE("A form naming a register beats the general ones; an error form is reported (plan 0.2:E1.A2)") {
    const std::string machine = std::string(PTASM_SOURCE_DIR) + "/tests/fixtures/widths-cpu.json";
    std::string diagnosticsText;
    auto const bytesOf = [&](const std::string& source) {
        Bom const bom = assembleText(source, machine, diagnosticsText, {.syntax = Syntax::att});
        std::vector<std::uint8_t> bytes;
        for (const Section& section : bom.sections) {
            for (const Statement& line : section.lines) {
                bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
            }
        }
        return bytes;
    };
    // llvm-mc 21's bytes: the accumulator's short form, its general imm8
    // form (smaller still), [rsp] with a SIB byte, and [rcx] without.
    CHECK(bytesOf("addq $1000, %rax\naddq $8, %rax\naddl $1, 8(%rsp)\naddl $1, 8(%rcx)\n") ==
          std::vector<std::uint8_t>{0x48, 0x05, 0xe8, 0x03, 0x00, 0x00, 0x48, 0x83, 0xc0, 0x08, 0x83, 0x44, 0x24,
                                    0x08, 0x01, 0x83, 0x41, 0x08, 0x01});
    CHECK(diagnosticsText.empty());
    // The general [reg + imm] form would encode %rsp wrongly; the named one is an error.
    bytesOf("addl $1, 1000(%rsp)\n");
    CHECK(diagnosticsText.find("ADD: the test fixture has no [rsp + disp32] form") != std::string::npos);
    // A name that is no register is the machine file's error.
    nlohmann::json bad = nlohmann::json::parse(readFile(machine));
    bad["instructions"]["ADD"]["forms"]["rbx, imm8"] = bad["instructions"]["ADD"]["forms"]["rax, imm8"];
    std::vector<std::string> const problems = loadProblems(bad);
    CHECK(std::ranges::any_of(problems, [](const std::string& problem) {
        return problem.find("'rbx' isn't a mode word (reg, imm, local, reloc, pc), a register in the list or a register space") !=
               std::string::npos;
    }));
}

// SPEC-MF-65
TEST_CASE("An optional prefix byte, left out when it holds only its fixed bits (x86's REX, plan 0.2:E1.T2)") {
    const std::string machine = std::string(PTASM_SOURCE_DIR) + "/tests/fixtures/rex-cpu.json";
    std::string diagnosticsText;
    Bom const bom = assembleText("addq $8, %r8\naddl $8, %r8d\naddl $8, %ecx\naddq $8, %rcx\naddl $1, 8(%r9)\n"
                                 "addl $1, 8(%rcx)\naddb $1, %sil\naddb $1, %cl\naddb $1, %r8b\n",
                                 machine, diagnosticsText, {.syntax = Syntax::att});
    REQUIRE(diagnosticsText.empty());
    std::vector<std::uint8_t> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
        }
    }
    // llvm-mc 21's bytes: REX.W, REX.B from a register's fourth bit, no REX
    // at all for %ecx, %cl and 8(%rcx), and a bare REX for %sil.
    std::vector<std::uint8_t> const expected = {
        0x49, 0x83, 0xc0, 0x08, 0x41, 0x83, 0xc0, 0x08, 0x83, 0xc1, 0x08, 0x48, 0x83, 0xc1, 0x08,
        0x41, 0x83, 0x41, 0x08, 0x01, 0x83, 0x41, 0x08, 0x01, 0x40, 0x80, 0xc6, 0x01, 0x80, 0xc1, 0x01,
        0x41, 0x80, 0xc0, 0x01,
    };
    CHECK(bytes == expected);

    nlohmann::json bad = nlohmann::json::parse(readFile(machine));
    bad["fields"]["rex"]["build"] = "imm";
    CHECK(std::ranges::any_of(loadProblems(bad), [](const std::string& problem) {
        return problem.find("an \"optional\" field is a \"con\" field within one byte") != std::string::npos;
    }));
    bad = nlohmann::json::parse(readFile(machine));
    constexpr int kNotAName = 5;
    bad["registers"]["sil"]["requires"] = kNotAName;
    CHECK(std::ranges::any_of(loadProblems(bad), [](const std::string& problem) {
        return problem.find("\"requires\" names an optional field, as a string") != std::string::npos;
    }));
}

// SPEC-EXPR-16, SPEC-EXPR-17, SPEC-EXPR-18, SPEC-MF-81
TEST_CASE("A scaled index with no displacement or scale, *%reg, and Intel's [base + index*scale], as llvm-mc") {
    const std::string machine = std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json";
    auto const bytesOf = [&](const std::string& source, Syntax syntax) {
        std::string diagnosticsText;
        Bom const bom = assembleText(source, machine, diagnosticsText, {.syntax = syntax});
        CHECK_MESSAGE(diagnosticsText.empty(), diagnosticsText);
        std::vector<std::uint8_t> bytes;
        for (const Section& section : bom.sections) {
            for (const Statement& line : section.lines) {
                bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
            }
        }
        return bytes;
    };
    // llvm-mc 21's bytes, for both syntaxes.
    std::vector<std::uint8_t> const expected = {0x03, 0x04, 0x8f, 0x48, 0x8d, 0x04, 0x0f, 0xff, 0xe0,
                                                0x03, 0x44, 0x8f, 0x08, 0x8b, 0x44, 0x4d, 0x00};
    CHECK(bytesOf("addl (%rdi,%rcx,4), %eax\nleaq (%rdi,%rcx), %rax\njmpq *%rax\naddl 8(%rdi,%rcx,4), %eax\n"
                  "movl (%rbp,%rcx,2), %eax\n",
                  Syntax::att) == expected);
    CHECK(bytesOf("add eax, dword ptr [rdi + rcx*4]\nlea rax, [rdi + rcx]\njmp rax\n"
                  "add eax, dword ptr [rdi + 4*rcx + 8]\nmov eax, dword ptr [rbp + rcx*2]\n",
                  Syntax::intel) == expected);
}

// SPEC-MF-78
TEST_CASE("A value word, imm=1, takes only that constant and beats the general forms (plan 0.2:E1.T2)") {
    const std::string machine = std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json";
    std::string diagnosticsText;
    Bom const bom = assembleText("shrl $1, %eax\nshrq $1, %r9\nshrl $2, %eax\nshll $1, 8(%rbx)\nN .EQU 1\nshrl $N, %eax\n",
                                 machine, diagnosticsText, {.syntax = Syntax::att});
    REQUIRE(diagnosticsText.empty());
    std::vector<std::uint8_t> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
        }
    }
    // llvm-mc 21's bytes: D1 for a shift by 1, C1 with the count otherwise.
    CHECK(bytes == std::vector<std::uint8_t>{0xd1, 0xe8, 0x49, 0xd1, 0xe9, 0xc1, 0xe8, 0x02, 0xd1, 0x63, 0x08, 0xd1, 0xe8});
    std::optional<ptasm::Form> const form = ptasm::parseForm("reg32, imm=1");
    REQUIRE(form.has_value());
    if (form) {
        CHECK(ptasm::formText(*form) == "reg32, imm=1");
        CHECK(ptasm::valueOf((*form)[1], 0) == 1);
    }
}


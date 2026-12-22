// The source language: expressions, directives, labels, comments, both grammars.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "ptasm/assembler/Assembler.h"
#include "ptasm/assembler/Bom.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/assembler/Diagnostics.h"

#include "ptasm/assembler/SourceMap.h"
#include "ptasm/assembler/Syntax.h"
#include "ptasm/writers/ElfWriter.h"
#include <nlohmann/json_fwd.hpp>

#include "harness.h"

// SPEC-EXPR-21
TEST_CASE("AT&T scaled-index operands keep both their entries, even past maxOperands") {
    const std::string base = PTASM_SOURCE_DIR;
    std::ifstream cpuConfigFile(base + "/machines/TESTCPU-0.json");
    nlohmann::json cpuConfigJson;
    cpuConfigFile >> cpuConfigJson;
    LoadedCpu loaded = loadQuietly(cpuConfigJson);
    Bom built{.machine = std::move(loaded.machine)};

    // 3 operands (within maxOperands 3), but two are scaled-index: 5 Operand entries.
    std::ostringstream diagnosticsText; // fmac has no rule; only its operands matter here
    Diagnostics diagnostics(diagnosticsText);
    Assembler assembler(loaded.cpu, built, diagnostics, Syntax::att);
    std::ostringstream const discard;
    CoutTo const redirect(discard);
    assembler.assemble("    fmac 8(%R1,%R2,4), %R5, 16(%R6,%R7,2)\n");
    redirect.restore();

    const Bom bom = assembler.getBom();
    REQUIRE(bom.sections.size() == 1);
    REQUIRE(bom.sections.front().lines.size() == 1);
    const std::vector<Operand>& args = instructionOf(bom.sections.front().lines.front())->operands;
    REQUIRE(args.size() == 5);
    CHECK(args[0].operand == 0);
    CHECK(args[1].operand == 0);
    CHECK(args[2].operand == 1);
    CHECK(args[3].operand == 2);
    CHECK(args[4].operand == 2);
    CHECK(args[4].value == 2); // src2 is AT&T's first term; R2 is its index
}

// SPEC-SRC-17, SPEC-DIR-2
TEST_CASE(".EQU does not allow redefinition -- errors instead of silently keeping the original value") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // Always an error, even with -w, so it can't be in the -w example TESTCPU-0-negative.asm.
    assembleText("VAR .EQU 5\nVAR .EQU 10\n", base + "/machines/TESTCPU-0.json", diagnosticsText, {.warnOnly = true});

    CHECK(diagnosticsText == "test.asm:2: error: 'VAR' is already defined; .EQU does not allow redefinition\n"
                             "test.asm:1: note: 'VAR' is first defined here\n");
}

// SPEC-MF-3
TEST_CASE("Non-ASCII input: fine in comments and strings, a syntax error elsewhere and if not UTF-8") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // TESTCPU-0.asm itself holds a UTF-8 comment and string; here the string's bytes are checked.
    const Bom bom = assembleText(".ORG 0\n-- \xCF\x80 in a comment\ns: .ASCIZ \"h\xC3\xA9\"\n", base + "/machines/TESTCPU-0.json",
                                 diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.sections.front().lines.back().bytes == std::vector<std::uint8_t>{'h', 0xC3, 0xA9, 0});
    // A character outside the source language is reported at its line and column.
    assembleText(".ORG 0\nAAB \xC3\xA9\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.find("test.asm:2:5: error: token recognition error at: '\xC3\xA9'") != std::string::npos);
    // Bytes that aren't UTF-8 are a syntax error at the first one (issue 37).
    assembleText(".ORG 0\nAAA\n\xFF\xFE\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3:1: error: byte 0xFF isn't valid UTF-8; source is read as UTF-8\n");
    // A machine file may name its CPU with non-ASCII text, which diagnostics show as is.
    std::ifstream cpuConfigFile(base + "/machines/TESTCPU-0.json");
    nlohmann::json cpuConfigJson;
    cpuConfigFile >> cpuConfigJson;
    cpuConfigJson["cpuName"] = "T\xC3\x89ST";
    assembleText("NOPE\n", cpuConfigJson, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1: error: 'NOPE' isn't an instruction of T\xC3\x89ST eMachine:0\n");
}

// SPEC-DIR-1
TEST_CASE(".ORG sums every term instead of keeping only the last number") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText("BASE .EQU 0x10\n.ORG BASE + 4\n    AAA\n", base + "/machines/TESTCPU-0.json",
                                 diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    CHECK(bom.sections.front().address == 0x14);
}

// SPEC-EXPR-4
TEST_CASE("Subtraction subtracts: in expressions and in bracketed [X - n] operands") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText(".ORG 0x10\n"
                                 "    AAD 0x10 - 4 - 2\n"   // 0x0A
                                 "    AAH [PC - 0x0004]\n"  // -4
                                 "    AAF [R2 - 4 + 8]\n",  // R2 + 4
                                 base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    const std::vector<Statement>& lines = bom.sections.front().lines;
    REQUIRE(lines.size() == 3);
    CHECK(lines[0].bytes == std::vector<std::uint8_t>{0x0d, 0x00, 0x00, 0x0a});
    CHECK(lines[1].bytes == std::vector<std::uint8_t>{0x1f, 0x00, 0xff, 0xfc});
    CHECK(lines[2].bytes == std::vector<std::uint8_t>{0x16, 0x02, 0x00, 0x04});
}

// SPEC-DIR-18, SPEC-SEC-5
TEST_CASE(".bss holds only zeros, .SPACE and .ALIGN") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".BSS\nbuffer: .SPACE 4\n.BYTE 0x01\n", base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText ==
          "test.asm:3: error: '.bss' holds no file bytes; only zeros, .SPACE and .ALIGN may go in it\n");
    // Zeros are reserved space, as GAS and llvm-mc take clang's .quad 0.
    Bom const zeros = assembleText(".BSS\n.p2align 3, 0x0\nv: .QUAD 0\n", base + "/machines/AMD64.json",
                                   diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(std::ranges::all_of(zeros.sections.front().lines, [](const Statement& line) { return isReserved(line); }));

    assembleText(".SPACE 0 - 1\n", base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1: error: .SPACE needs a size of 0 or more, got -1\n");
}

TEST_CASE("Zero-byte data lines assemble (they used to read past an empty operand list)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const Bom bom = assembleText("empty: .ASCII \"\"\nnone: .SPACE 0\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.symbols.values().contains("EMPTY"));
}

// SPEC-EXPR-4
TEST_CASE("Unary minus: any term may be negated, in operands, data and .EQU") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    Bom bom = assembleText(".TEXT\nN .EQU -5\nADDI R2, R2, -16\nADDI R2, R2, N - 1\nLW R1, [R2 - -4]\n"
                           "SW R1, [R2 + -8]\n.DATA\n.LONG -1, -N\n",
                           base + "/machines/RV32I.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    // riscv64-unknown-elf-as: addi sp,sp,-16; addi sp,sp,-6; lw ra,4(sp); sw ra,-8(sp)
    CHECK(bom.sections[0].lines[0].bytes == std::vector<std::uint8_t>{0x13, 0x01, 0x01, 0xff});
    CHECK(bom.sections[0].lines[1].bytes == std::vector<std::uint8_t>{0x13, 0x01, 0xa1, 0xff});
    CHECK(bom.sections[0].lines[2].bytes == std::vector<std::uint8_t>{0x83, 0x20, 0x41, 0x00});
    CHECK(bom.sections[0].lines[3].bytes == std::vector<std::uint8_t>{0x23, 0x2c, 0x11, 0xfe});
    CHECK(bom.sections[1].lines[0].bytes == std::vector<std::uint8_t>{0xff, 0xff, 0xff, 0xff, 0x05, 0x00, 0x00, 0x00});
    bom = assembleText(".TEXT\nADDI $-16, %R2, %R2\n", base + "/machines/RV32I.json", diagnosticsText,
                       {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x13, 0x01, 0x01, 0xff});
    // Two minuses cancel, as GNU as and llvm-mc read them (plan 0.2:E2.A1): addi sp,sp,16.
    bom = assembleText(".TEXT\nADDI R2, R2, - -16\n", base + "/machines/RV32I.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x13, 0x01, 0x01, 0x01});
}

// SPEC-DIR-9, SPEC-DIR-19, SPEC-DIR-20, SPEC-MF-62
TEST_CASE("Data directives take expressions; values follow the field-fit rule") {
    std::string diagnosticsText;
    const Bom bom = assembleText(".ORG 0\na: NOP\nb: .WORD b - a, 0 - 1, 0xFFFF, b + 2\n.LONG 0 - 2\n",
                                 dataCpu(kAddress16), diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x00, 0x01, 0x00, 0xff, 0xff, 0xff, 0xff, 0x03, 0x00, 0xfe, 0xff,
                                               0xff, 0xff});
    assembleText(".WORD 0x12345\n.ADDR 0x10000\n.ADDR 0 - 1\n", dataCpu(kAddress16), diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1: error: 74565 doesn't fit a 2-byte slot\n"
                             "test.asm:2: error: 65536 doesn't fit a 16-bit address\n"
                             "test.asm:3: error: -1 doesn't fit a 16-bit address\n");
    // 24-bit addresses in 4-byte slots: the slot would hold it, the address space doesn't.
    assembleText(".ADDR 0x1000000\n", dataCpu(kAddress24), diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1: error: 16777216 doesn't fit a 24-bit address\n");
}

// SPEC-SRC-2, SPEC-EXPR-17
TEST_CASE("AT&T: disp(%RIP) is Intel's [RIP + disp]") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string intelText;
    std::string attText;
    const Bom intel = assembleText(".TEXT\nLEA R6, [RIP + m]\nLEA R6, [RIP - 4]\nm: RET\n",
                                   base + "/machines/AMD64.json", intelText);
    const Bom att = assembleText(".TEXT\nLEA m(%RIP), %R6\nLEA -4(%rip), %R6\nm: RET\n", base + "/machines/AMD64.json",
                                 attText, {.syntax = Syntax::att});
    CHECK(intelText.empty());
    CHECK(attText.empty());
    CHECK(allBytes(att) == allBytes(intel));
}

// SPEC-EXPR-20
TEST_CASE("AT&T: a bare operand is a call's or jump's target, and a memory reference elsewhere (as GAS)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string intelText;
    std::string attText;
    const Bom intel = assembleText(".TEXT\nCALL f\nJE f\nf: RET\n", base + "/machines/AMD64.json", intelText);
    const Bom att = assembleText(".TEXT\nCALL f\nJE f\nf: RET\n", base + "/machines/AMD64.json", attText,
                                 {.syntax = Syntax::att});
    CHECK(intelText.empty());
    CHECK(attText.empty());
    CHECK(allBytes(att) == allBytes(intel));
    // GAS's `mov f, %eax` loads from f; AMD64.json has no such form (only [rip + f]).
    assembleText(".TEXT\nMOV f, %R0\nf: RET\n", base + "/machines/AMD64.json", attText, {.syntax = Syntax::att});
    CHECK(attText.find("MOV has no 'reg64, [local]:64' form") != std::string::npos);
}

// SPEC-DIR-17
TEST_CASE("AT&T's .dc.a is .ADDR") {
    std::string diagnosticsText;
    const Bom bom = assembleText(".ORG 0x10\nhere: .dc.a here\n", dataCpu(kAddress16), diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x10, 0x00});
}

// SPEC-SRC-3, SPEC-SRC-4
TEST_CASE("The last line needn't end with a newline, in both grammars") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    Bom bom = assembleText(".ORG 0\n    AAA", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom).size() == 2);

    bom = assembleText(".ORG 0\n    AAA", base + "/machines/TESTCPU-0.json", diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom).size() == 2);

    // Trailing comment, label-only, and whitespace-only last lines.
    assembleText(".ORG 0\n    AAA ; done", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    bom = assembleText(".ORG 0\nhere:", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.symbols.values().contains("HERE"));
    assembleText(".ORG 0\n    AAA\n   ", base + "/machines/TESTCPU-0.json", diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
}

// SPEC-SRC-6
TEST_CASE("A label may be indented; an indented mnemonic stays a mnemonic") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string source = ".ORG 0\n  y: AAA\n\tz: AAA\n    AAA\n";
    std::string diagnosticsText;
    Bom bom = assembleText(source, base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom).size() == 6);
    CHECK(bom.symbols.values().at("Y") == 0);
    CHECK(bom.symbols.values().at("Z") == 2);

    bom = assembleText(source, base + "/machines/TESTCPU-0.json", diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(bom.symbols.values().at("y") == 0);
    CHECK(bom.symbols.values().at("z") == 2);
}

// SPEC-EXPR-19
TEST_CASE("AT&T leading-minus displacements parse negative and encode as two's complement") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    const AssembleOptions att{.syntax = Syntax::att};
    Bom bom = assembleText(".ORG 0\n    AAF -4(%R2)\n", base + "/machines/TESTCPU-0.json", diagnosticsText, att);
    CHECK(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    const Operand& arg = operandsOf(bom.sections.front().lines.front())->at(0);
    CHECK(arg.type == ArgType::indexed);
    CHECK(arg.value == 2);
    REQUIRE(arg.terms.size() == 1);
    CHECK(arg.terms.front().value == -4);

    // Same bytes as Intel's [R2 - 4]; and hex, spaced and positive forms.
    const auto intel = allBytes(assembleText(".ORG 0\n    AAF [R2 - 4]\n", base + "/machines/TESTCPU-0.json", diagnosticsText));
    const auto neg = allBytes(bom);
    CHECK(neg == intel);
    CHECK(neg != allBytes(assembleText(".ORG 0\n    AAF 4(%R2)\n", base + "/machines/TESTCPU-0.json", diagnosticsText, att)));
    CHECK(allBytes(assembleText(".ORG 0\n    AAF -0x10(%R2)\n", base + "/machines/TESTCPU-0.json", diagnosticsText, att)) ==
          allBytes(assembleText(".ORG 0\n    AAF [R2 - 0x10]\n", base + "/machines/TESTCPU-0.json", diagnosticsText)));
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(assembleText(".ORG 0\n    AAF - 4 (%R2)\n", base + "/machines/TESTCPU-0.json", diagnosticsText, att)) == neg);
    CHECK(diagnosticsText.empty());
}

// SPEC-SRC-24
TEST_CASE("Symbol names: one symbol in any case in Intel syntax, case-sensitive in AT&T; ELF spells it as defined") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/AMD64.json";
    std::string diagnosticsText;
    Bom const intel = assembleText("Start: RET\nJMP START\n.GLOBAL START\n", cpu, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(!intel.symbols.isImplicitExtern("START"));
    std::ostringstream image;
    ElfWriter().write(intel, image);
    CHECK(image.str().find(std::string("Start") + '\0') != std::string::npos);
    CHECK(image.str().find("START") == std::string::npos);

    Bom const att = assembleText("Start: ret\njmp START\n", cpu, diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(att.symbols.isImplicitExtern("START")); // another name: external, for a linker
}

// SPEC-SRC-3, SPEC-SRC-7
TEST_CASE("# starts a comment in both grammars") {
    const std::string base = PTASM_SOURCE_DIR;
    for (const Syntax syntax : {Syntax::intel, Syntax::att}) {
        std::string diagnosticsText;
        const Bom bom = assembleText("# whole line\n.ORG 0\n    AAA # trailing\n  # indented\n    AAA\n",
                               base + "/machines/TESTCPU-0.json", diagnosticsText, {.syntax = syntax});
        CHECK(diagnosticsText.empty());
        CHECK(allBytes(bom).size() == 4);
    }
}

// SPEC-SRC-20, SPEC-DIR-3
TEST_CASE(".SET is redefinable and a use sees the value set before it") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // AAD takes a 16-bit immediate after the opcode; read the value back from the args.
    const std::string source = ".ORG 0\n"
                               "X .SET 5\n"
                               "    AAD X\n"
                               "X .SET X + 1\n"
                               "    AAD X\n"
                               "X .SET 0x20\n"
                               "    AAD x\n";
    Bom bom = assembleText(source, base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    const auto& lines = bom.sections.front().lines;
    REQUIRE(lines.size() == 3);
    CHECK(operandsOf(lines[0])->at(0).terms.front().value == 5);
    CHECK(operandsOf(lines[1])->at(0).terms.front().value == 6);
    CHECK(operandsOf(lines[2])->at(0).terms.front().value == 0x20); // Intel folds name case
    CHECK_FALSE(bom.symbols.values().contains("X"));

    // AT&T names are case-sensitive: x is not X, so x is undefined (external).
    Bom const att = assembleText(".ORG 0\nX .SET 5\n    AAD x\n", base + "/machines/TESTCPU-0.json", diagnosticsText,
                                 {.syntax = Syntax::att});
    CHECK(att.symbols.isImplicitExtern("x"));
    CHECK_FALSE(att.symbols.isImplicitExtern("X"));
}

namespace {

std::vector<std::uint8_t> bytesOf(const Bom& bom) {
    std::vector<std::uint8_t> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
        }
    }
    return bytes;
}

std::string amd64() { return std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json"; }

bool says(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

} // namespace

// SPEC-SRC-1, SPEC-SRC-8, SPEC-SRC-10
TEST_CASE("Register names: AMD64's names and R<n> give the same bytes, in any case; regEntry records the name") {
    std::string numberedText;
    std::string namedText;
    const Bom numbered = assembleText(".TEXT\nPUSH R3\nMOV R3, R7\nAND R0, R3\nPOP R3\n", amd64(), numberedText);
    const Bom named = assembleText(".TEXT\nPUSH rbx\nMOV RBX, rdi\nAND RAX, Rbx\nPOP RBX\n", amd64(), namedText);
    CHECK(numberedText.empty());
    CHECK(namedText.empty());
    CHECK(bytesOf(named) == bytesOf(numbered));
    const std::vector<Operand>& written = instructionOf(named.sections.front().lines[1])->operands;
    REQUIRE(written.size() == 2);
    std::optional<uint16_t> const entry = written[0].regEntry;
    REQUIRE(entry.has_value());
    if (entry) {
        CHECK(named.machine.registers[*entry].name == "rbx");
    }
    CHECK_FALSE(instructionOf(numbered.sections.front().lines[1])->operands[0].regEntry.has_value());
}

// SPEC-SRC-10, SPEC-MF-40
TEST_CASE("Register names: RIP is AMD64's program counter by its role, as PC is on every CPU") {
    std::string ripText;
    std::string pcText;
    std::string const data = ".DATA\nmsg: .QUAD 0\n";
    const Bom rip = assembleText(".TEXT\nLEA R6, [RIP + msg]\n" + data, amd64(), ripText, {.format = "elf"});
    const Bom pc = assembleText(".TEXT\nLEA R6, [PC + msg]\n" + data, amd64(), pcText, {.format = "elf"});
    const Bom any = assembleText(".TEXT\nLEA RSI, [msg + RIP]\n" + data, amd64(), pcText, {.format = "elf"});
    CHECK(ripText.empty());
    CHECK(pcText.empty());
    CHECK(bytesOf(rip) == bytesOf(pc));
    CHECK(bytesOf(any) == bytesOf(rip)); // terms in any order (decision 4)
}

// SPEC-SRC-2, SPEC-SRC-10
TEST_CASE("Register names: AT&T's %name, and disp(%rip)") {
    const AssembleOptions att{.syntax = Syntax::att, .format = "elf"};
    std::string numberedText;
    std::string namedText;
    const Bom numbered = assembleText(".TEXT\nmov %R7, %R3\nlea msg(%PC), %R6\n.DATA\nmsg: .QUAD 0\n", amd64(), numberedText, att);
    const Bom named = assembleText(".TEXT\nmov %rdi, %rbx\nlea msg(%rip), %rsi\n.DATA\nmsg: .QUAD 0\n", amd64(), namedText, att);
    CHECK(numberedText.empty());
    CHECK(namedText.empty());
    CHECK(bytesOf(named) == bytesOf(numbered));
    std::string unknownText;
    std::ignore = assembleText(".TEXT\nmov %rzz, %rbx\n", amd64(), unknownText, att);
    CHECK(says(unknownText, "'%rzz' isn't a register"));
}

// SPEC-SRC-11, SPEC-MF-37
TEST_CASE("Register names: a register can't be a label, a constant, a symbol or a value") {
    std::string text;
    std::ignore = assembleText(".TEXT\nRAX: RET\nRBX .EQU 4\n.GLOBAL RCX\nK .EQU RDX + 1\n.QUAD RSI\nMOV R0, RDI + 2\n",
                               amd64(), text);
    CHECK(says(text, "'RAX' is a register; it can't be a label"));
    CHECK(says(text, "'RBX' is a register; it can't be a constant"));
    CHECK(says(text, "'RCX' is a register; it can't be a symbol"));
    CHECK(says(text, "'RDX' is a register; it can't be a value"));
    CHECK(says(text, "'RSI' is a register; it can't be a value"));
    CHECK(says(text, "'RDI' is a register; it can't be part of a value"));
    CHECK_FALSE(says(text, "undefined symbol 'RDX'")); // reported once, as a register
    std::ignore = assembleText(".TEXT\nR3: RET\n", amd64(), text); // R<n> is never a name: a syntax error
    CHECK(says(text, "error"));
}

// SPEC-SRC-11, SPEC-EXPR-16
TEST_CASE("Register names: three registers, a subtracted register, [[reg]], and [[value]] are errors") {
    std::string text;
    // Two are a base and an index at scale 1 (plan 0.2:E1.T2), as GAS reads them.
    std::ignore = assembleText(".TEXT\nMOV R3, [RBX + RCX + RDX]\n", amd64(), text);
    CHECK(says(text, "too many registers in one operand"));
    std::ignore = assembleText(".TEXT\nMOV R3, [4 - RBX]\n", amd64(), text);
    CHECK(says(text, "'RBX' is a register; it can't be subtracted"));
    std::ignore = assembleText(".TEXT\nMOV R3, [[RBX]]\n", amd64(), text);
    CHECK(says(text, "[[RBX]] isn't an addressing mode"));
    std::ignore = assembleText(".TEXT\nMOV R3, [[8]]\n", amd64(), text);
    CHECK(says(text, "[[...]] needs a register or PC inside"));
}


// SPEC-SRC-9, SPEC-DIR-24, SPEC-DIR-27, SPEC-DIR-39
TEST_CASE("GAS's directives: what each takes, and the errors (plan 0.2:E2.T1)") {
    const std::string amd64 = std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json";
    auto const errors = [&](const std::string& source) {
        std::string diagnosticsText;
        assembleText(source, amd64, diagnosticsText, {});
        return diagnosticsText;
    };
    CHECK(errors(".frobnicate 1\n").find("unknown directive '.frobnicate'") != std::string::npos);
    CHECK(errors(".type f, @tls_object\nf:\n").find("'tls_object' isn't a symbol type ptasm writes") !=
          std::string::npos);
    CHECK(errors(".type f\n").find(".type takes a name and a type") != std::string::npos);
    CHECK(errors(".size f\n").find(".size takes a name and a size") != std::string::npos);
    CHECK(errors(".section .foo, \"aG\", @progbits\n").find("section flag 'G' isn't supported") != std::string::npos);
    CHECK(errors(".section .foo, \"a\", @init_array\n").find("section type '@init_array' isn't supported") !=
          std::string::npos);
    // DWARF's numbered .file 1 "a.c" (GCC's and clang's -g) isn't read yet:
    // one clear error, however it's spelled (plan 0.2:E14.T6).
    CHECK(errors(".file 1 \"a.c\"\n").find("test.asm:1: error: GCC's -g line directives") != std::string::npos);
    CHECK(errors(".file 1, \"a.c\"\n").find("test.asm:1: error: GCC's -g line directives") != std::string::npos);
    CHECK(errors(".p2align\n").find(".p2align takes an alignment") != std::string::npos);
    CHECK(errors(".p2align 63\n").find(".P2ALIGN needs a power of two from 0 to 62") != std::string::npos);
    CHECK(errors(".intel_syntax\n").find("read only as .intel_syntax noprefix") != std::string::npos);
    CHECK(errors(".byte 256\n").find(".BYTE value 256 doesn't fit in a byte") != std::string::npos);
    // Accepted, and nothing to say.
    CHECK(errors(".intel_syntax noprefix\n.cfi_startproc\n.cfi_offset rbx, -16\n.cfi_endproc\n.addrsig\n") == "");
}

// SPEC-SRC-9, SPEC-SRC-14, SPEC-EXPR-2, SPEC-DIR-26, SPEC-DIR-28
TEST_CASE("GAS's string escapes, dotted labels, .p2align's fill and .size after layout") {
    const std::string amd64 = std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json";
    std::string diagnosticsText;
    const Bom bom = assembleText(".data\n.LBB0_2:\n.asciz \"\\t\\\"\\101\\x42\\\\\"\n.p2align 3, 0x90\nend:\n"
                                 ".size .LBB0_2, end - .LBB0_2\n",
                                 amd64, diagnosticsText, {});
    REQUIRE(diagnosticsText.empty());
    REQUIRE(bom.sections.size() == 1);
    std::vector<std::uint8_t> bytes;
    for (const Statement& line : bom.sections[0].lines) {
        bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
    }
    std::vector<std::uint8_t> const expected = {'\t', '"', 'A', 'B', '\\', 0, 0x90, 0x90};
    CHECK(bytes == expected);
    CHECK(bom.symbols.sizes().at(bom.symbols.key(".LBB0_2")) == 8);
}

// SPEC-SRC-9
TEST_CASE("Names may hold '$' after their first character, in both syntaxes, as GNU as's do (plan 0.3:E6.T2)") {
    const std::string rv32i = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::string diagnosticsText;
    Bom const intel = assembleText(".GLOBAL a$b\n.TEXT\nLUI R10, %hi(a$b)\nLUI R3, %hi(__global_pointer$)\n"
                                   ".DATA\na$b: .LONG 0\n",
                                   rv32i, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(intel.symbols.values().contains(intel.symbols.key("a$b")));
    CHECK(intel.symbols.isImplicitExtern(intel.symbols.key("__global_pointer$")));
    std::ostringstream image;
    ElfWriter().write(intel, image);
    CHECK(image.str().find(std::string("a$b") + '\0') != std::string::npos);
    CHECK(image.str().find(std::string("__global_pointer$") + '\0') != std::string::npos);

    // In AT&T, '$' still opens an immediate: $a$b is the address of a$b.
    Bom const att = assembleText("a$b: ret\nmovq $a$b, %rax\n", amd64(), diagnosticsText, {.syntax = Syntax::att});
    CHECK(diagnosticsText.empty());
    CHECK(att.symbols.values().contains(att.symbols.key("a$b")));

    // A name can't start with '$' (GNU as's RISC-V names can): the error says so.
    std::ignore = assembleText(".DATA\n$x: .LONG 0\n", rv32i, diagnosticsText);
    CHECK(says(diagnosticsText, "a name can't start with '$'"));
}

// SPEC-SRC-8, SPEC-EXPR-15, SPEC-DIR-6, SPEC-DIR-11, SPEC-DIR-12, SPEC-DIR-13, SPEC-DIR-18, SPEC-DIR-32, SPEC-MF-34, SPEC-MF-80, SPEC-ELF-28
TEST_CASE("GNU as's RISC-V syntax, as GCC writes it (plan 0.2:E2.T2): GNU as's bytes") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    std::ifstream const file(base + "/tests/compiler/gcc-rv32i.s");
    std::stringstream source;
    source << file.rdbuf();
    Bom const bom = assembleText(source.str(), base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    std::map<std::string, std::vector<std::uint8_t>> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            bytes[section.sectionName].insert(bytes[section.sectionName].end(), line.bytes.begin(), line.bytes.end());
        }
    }
    // riscv64-unknown-elf-as -march=rv32i -mno-relax: sw ra,12(sp); lw a0,%lo(x)(a1); lw a0,0(a1);
    // bltu a5,a0,f; bge zero,a1,f; jalr ra,0(a5).
    CHECK(bytes[".text"] == std::vector<std::uint8_t>{0x23, 0x26, 0x11, 0x00, 0x03, 0xa5, 0x05, 0x00, 0x03, 0xa5,
                                                       0x05, 0x00, 0xe3, 0xea, 0xa7, 0xfe, 0xe3, 0x58, 0xb0, 0xfe,
                                                       0xe7, 0x80, 0x07, 0x00});
    // .word is 4 bytes, .align 2 is 4 bytes, .half 2, .zero 2, .string NUL-terminated.
    CHECK(bytes[".rodata"] == std::vector<std::uint8_t>{0x07, 0x00, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00,
                                                         0x68, 0x69, 0x00});
    CHECK(bom.symbols.sizes().at(bom.symbols.key("f")) == 24);
    // .riscv.attributes: GNU as leaves out unaligned_access 0 and sorts by tag.
    CHECK(bom.attributes.size() == 3);
    CHECK(std::get<uint64_t>(bom.attributes.at(4)) == 16);
    CHECK(std::get<std::string>(bom.attributes.at(5)) == "rv32i2p1");
    std::ostringstream object;
    ElfWriter().write(bom, object);
    // readelf -x .riscv.attributes on GNU as's object.
    std::string const expected("A\x1b\0\0\0riscv\0\x01\x11\0\0\0\x04\x10\x05rv32i2p1\0", 28);
    CHECK(object.str().find(expected) != std::string::npos);
    // OR1K: lo(x)(r3) and 12(r1).
    Bom const or1k = assembleText(".TEXT\n.EXTERN x\nl.sw 12(r1), r9\nl.lwz r3, lo(x)(r3)\nl.movhi r3, ha(x)\n",
                                  base + "/machines/OR1K.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(or1k.sections.front().lines.front().bytes == std::vector<std::uint8_t>{0xd4, 0x01, 0x48, 0x0c});
}

namespace {

// One section's bytes.
std::vector<std::uint8_t> sectionBytes(const Bom& bom, const std::string& name) {
    std::vector<std::uint8_t> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            if (section.sectionName == name) {
                bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
            }
        }
    }
    return bytes;
}

} // namespace

// SPEC-DIR-37
TEST_CASE("GCC's -g line directives, .file N and .loc, are a clear error, each at its line") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    (void)assembleText(".text\n.file \"a.c\"\n.file 1 \"a.c\"\n.loc 1 3 0\naddi a0, a0, 1\n",
                       base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find(":3: error: GCC's -g line directives (.file N, .loc) aren't read") !=
          std::string::npos);
    CHECK(diagnosticsText.find(":4: error: GCC's -g line directives (.file N, .loc) aren't read") !=
          std::string::npos);
    CHECK(diagnosticsText.find("no viable alternative") == std::string::npos);
    CHECK(diagnosticsText.find(":2:") == std::string::npos); // .file "name" is still read
}

// SPEC-SRC-20, SPEC-SRC-21
TEST_CASE("GAS's .equ redefined is .set's: a use sees the value before it; N .EQU stays fixed") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string rv32i = base + "/machines/RV32I.json";
    std::string diagnosticsText;
    // GNU as and llvm-mc: addi a1,a1,1; addi a2,a2,2; addi a0,a0,2 (.equ N, N + 1).
    Bom const twice = assembleText(".text\n.equ N, 1\naddi a1, a1, N\n.equ N, 2\naddi a2, a2, N\n"
                                   ".equ M, 1\n.equ M, M + 1\naddi a0, a0, M\n",
                                   rv32i, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(sectionBytes(twice, ".text") == std::vector<std::uint8_t>{0x93, 0x85, 0x15, 0x00, 0x13, 0x06, 0x26, 0x00,
                                                                     0x13, 0x05, 0x25, 0x00});
    // As in both references, a redefined name can't be used before its first .equ.
    diagnosticsText.clear();
    (void)assembleText(".text\naddi a0, a0, N\n.equ N, 1\n.equ N, 2\n", rv32i, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find("before") != std::string::npos);
    // Once only, a .equ still refers forward (SPEC-EXPR-5).
    diagnosticsText.clear();
    Bom const forward = assembleText(".text\n.equ N, K * 2\n.equ K, 3\naddi a0, a0, N\n", rv32i, diagnosticsText,
                                     {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(sectionBytes(forward, ".text") == std::vector<std::uint8_t>{0x13, 0x05, 0x65, 0x00});
    // ptasm's own N .EQU v stays a fixed constant, however it is redefined.
    diagnosticsText.clear();
    (void)assembleText(".text\nN .EQU 1\n.equ N, 2\n", rv32i, diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.find("already defined") != std::string::npos);
}

// SPEC-SRC-12, SPEC-MF-42, SPEC-MF-79
TEST_CASE("A register in a space, by name, where a form takes its space (plan 0.2:E1.A5)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // OR1K's SPRs: SR is 17, ESR 64, in any case; a label or .set of the
    // same name is a symbol everywhere else.
    Bom const or1k = assembleText(".text\nl.mfspr r3, r0, SR\nl.mfspr r3, r0, 17\nl.mtspr r0, r4, esr\n"
                                  "SR:\n.set ESR, 5\nl.addi r3, r0, ESR\n",
                                  base + "/machines/OR1K.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    // or1k-elf-as: l.mfspr r3,r0,17; l.mfspr r3,r0,17; l.mtspr r0,r4,64; l.addi r3,r0,5.
    CHECK(sectionBytes(or1k, ".text") == std::vector<std::uint8_t>{0xb4, 0x60, 0x00, 0x11, 0xb4, 0x60, 0x00, 0x11,
                                                                    0xc0, 0x00, 0x20, 0x40, 0x9c, 0x60, 0x00, 0x05});

    // RISC-V's CSRs (the zicsr model): a CSR's name may be a label, and
    // is the CSR only in a CSR operand, as in GNU as and llvm-mc.
    Bom const rv32i = assembleText(".text\n.globl time\ntime:\ncsrr a0, time\ncsrw mstatus, a1\ncsrw mstatus, 8\n"
                                   ".set mie, 4\naddi a0, a0, mie\ncsrr a0, mie\nrdcycleh a0\n",
                                   base + "/machines/RV32I.json", diagnosticsText, {.format = "elf"});
    CHECK(diagnosticsText.empty());
    // riscv64-unknown-elf-as -march=rv32i_zicsr: rdtime a0; csrw mstatus,a1; csrwi mstatus,8;
    // addi a0,a0,4; csrr a0,mie; rdcycleh a0.
    CHECK(sectionBytes(rv32i, ".text") ==
          std::vector<std::uint8_t>{0x73, 0x25, 0x10, 0xc0, 0x73, 0x90, 0x05, 0x30, 0x73, 0x50, 0x04, 0x30,
                                    0x13, 0x05, 0x45, 0x00, 0x73, 0x25, 0x40, 0x30, 0x73, 0x25, 0x00, 0xc8});

    // Where no form takes its space, it is a name like any other: here a
    // symbol left for the linker.
    Bom const symbol = assembleText(".text\nl.movhi r3, hi(SR)\n", base + "/machines/OR1K.json", diagnosticsText,
                                    {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(symbol.symbols.isExtern("SR"));
}

// SPEC-SEC-2
TEST_CASE("Lines before any section directive are .text's: .text resumes the file's first section") {
    std::string diagnosticsText;
    // As GNU as and llvm-mc read it: one .text of 2 bytes, then .data.
    Bom const bom = assembleText("a: retq\n.data\n.long 1\n.text\nretq\n",
                                 std::string(PTASM_SOURCE_DIR) + "/machines/AMD64.json", diagnosticsText,
                                 {.syntax = Syntax::att, .format = "elf"});
    CHECK(diagnosticsText.empty());
    std::vector<std::string> names;
    names.reserve(bom.sections.size());
    for (const Section& section : bom.sections) {
        names.push_back(section.sectionName);
    }
    CHECK(names == std::vector<std::string>{".text", ".data"});
    CHECK(sectionBytes(bom, ".text") == std::vector<std::uint8_t>{0xc3, 0xc3});
}

// SPEC-DIR-26, SPEC-DIR-35
TEST_CASE(".balign pads to a multiple of its own argument; GCC's .set name, . + 0 is a label, usable before it") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    Bom const bom = assembleText(".DATA\n.BYTE anchor\n.balign 4, 0xAA\n.BYTE 2\n.set anchor, . + 0\n.BYTE 3\n",
                                 base + "/machines/AMD64.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x05, 0xAA, 0xAA, 0xAA, 0x02, 0x03});
}

// SPEC-DIR-18
TEST_CASE(".SPACE size, fill (plan 0.2:E2.A9): the fill's low byte, as GNU as and llvm-mc write it") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const dataOf = [&](const std::string& source) {
        Bom const bom = assembleText(source, base + "/machines/AMD64.json", diagnosticsText, {.format = "elf"});
        return allBytes(bom);
    };
    CHECK(dataOf(".data\n.space 2, 0x90\n.space 2, 0x1ff\n.space 2, -200\n.space 0, 5\n.space 2, 1+1\n") ==
          std::vector<std::uint8_t>{0x90, 0x90, 0xff, 0xff, 0x38, 0x38, 0x02, 0x02});
    CHECK(diagnosticsText.empty());
    // A size known only later keeps its fill; a later constant as the size, too.
    CHECK(dataOf(".data\n.space N, 7\n.equ N, 3\n") == std::vector<std::uint8_t>{7, 7, 7});
    CHECK(diagnosticsText.empty());
    // .bss holds no bytes: the fill is ignored, as both do.
    Bom const bss = assembleText(".bss\n.space 4, 1\n", base + "/machines/AMD64.json", diagnosticsText,
                                 {.format = "elf"});
    CHECK(diagnosticsText.empty());
    CHECK(bss.sections.front().lines.front().size == 4);
    // A label isn't a fill, as llvm-mc says (GNU as takes one).
    dataOf(".data\nx: .space 3, x\n");
    CHECK(diagnosticsText == "test.asm:2: error: .SPACE's fill must be a constant\n");
}

// SPEC-CLI-23, SPEC-DIR-36, SPEC-DIAG-2
TEST_CASE(".include (plan 0.2:E2.A7): a file's lines in place, found as GNU as and llvm-mc find it") {
    const std::string base = PTASM_SOURCE_DIR;
    LoadedCpu loaded = loadQuietly(readJson(base + "/machines/RV32I.json"));
    auto const assembleWith = [&](const std::string& source, const std::vector<std::string>& directories,
                                  std::string& messages) {
        Bom built{.machine = loaded.machine};
        std::ostringstream text;
        {
            Diagnostics diagnostics(text);
            diagnostics.setSourceName("main.s");
            Assembler assembler(loaded.cpu, built, diagnostics, Syntax::intel);
            auto const map = std::make_shared<SourceMap>();
            assembler.setIncludes("main.s", directories, map);
            assembler.assemble(source);
            Bom const& bom = assembler.getBom();
            built.sections = bom.sections;
            diagnostics.flush();
        }
        messages = text.str();
        return allBytes(built);
    };
    std::string const directory = base + "/tests/fixtures/include";
    std::string messages;
    // addi a0, a0, 1; addi a1, a1, 2 (inner.s through --include-dir too, never from outer.s's own directory); addi a2, a2, 3.
    CHECK(assembleWith(".text\n.include \"outer.s\"\naddi a2, a2, 3\n", {directory}, messages) ==
          std::vector<std::uint8_t>{0x13, 0x05, 0x15, 0x00, 0x93, 0x85, 0x25, 0x00, 0x13, 0x06, 0x36, 0x00});
    CHECK(messages.empty());
    // An error in an included file names that file and its own line; the source's lines keep theirs.
    assembleWith(".text\n.include \"bad.s\"\nbogus2\n", {"/nonexistent", directory}, messages);
    CHECK(messages.find(directory + "/bad.s:3: error: unknown directive '.bogus'\n" + directory +
                        "/bad.s: note: included from main.s:2\n") != std::string::npos);
    CHECK(messages.find("main.s:3: error:") != std::string::npos);
    // A note for each .include on the way (plan 0.3:E7.A3).
    std::filesystem::path const nested = std::filesystem::temp_directory_path() / "ptasm-include-notes";
    std::filesystem::create_directories(nested);
    std::ofstream(nested / "middle.s") << "nop\n.include \"bad.s\"\n";
    assembleWith(".text\n.include \"middle.s\"\n", {nested.string(), directory}, messages);
    CHECK(messages.find(directory + "/bad.s:3: error: unknown directive '.bogus'\n" + directory +
                        "/bad.s: note: included from " + (nested / "middle.s").string() + ":2\n" +
                        (nested / "middle.s").string() + ": note: included from main.s:2\n") != std::string::npos);
    std::filesystem::remove_all(nested);
    // Not found: from the current directory, then each --include-dir only.
    assembleWith(".text\n.include \"outer.s\"\n", {}, messages);
    CHECK(messages == "main.s:2: error: can't find 'outer.s' to include (looked from the current directory, then in "
                      "each --include-dir)\n");
}

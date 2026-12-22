// Errors and warnings a source or machine file causes, and what -w does.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/Syntax.h"
#include "ptasm/assembler/SymbolTable.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/writers/BinWriter.h"
#include "ptasm/writers/ElfWriter.h"
#include "ptasm/writers/IntelHexWriter.h"
#include "ptasm/writers/ObjectWriter.h"
#include "ptasm/writers/SRecordWriter.h"

#include <nlohmann/json_fwd.hpp>

#include "harness.h"

// SPEC-DIAG-1, SPEC-DIAG-7
TEST_CASE("Syntax errors are reported with line and column") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\n    AAB R1 ,, R2\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.find("test.asm:2:13: error: no viable alternative at input '    AAB R1 ,,'") != std::string::npos);
}

// SPEC-MF-3, SPEC-DIAG-8
TEST_CASE("An unknown mnemonic is an error, or a warning with -w") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\n    NOPE R1\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: 'NOPE' isn't an instruction of TESTCPU-0 (coverage fixture -- not a real CPU, see examples/TESTCPU-0.asm) eMachine:0\n");

    assembleText(".ORG 0\n    NOPE R1\n", base + "/machines/TESTCPU-0.json", diagnosticsText, {.warnOnly = true});
    CHECK(diagnosticsText == "test.asm:2: warning: 'NOPE' isn't an instruction of TESTCPU-0 (coverage fixture -- not a real CPU, see examples/TESTCPU-0.asm) eMachine:0\n");
}

// SPEC-SRC-25, SPEC-ELF-22, SPEC-DIAG-7
TEST_CASE("An undefined symbol is external, as GAS makes it: an error in every format but ELF") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    Bom const bom = assembleText(".ORG 0\n    AAD NOSUCH\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.symbols.isImplicitExtern("NOSUCH"));
    auto const checked = [&](const ObjectWriter& writer) {
        std::ostringstream text;
        Diagnostics diagnostics(text);
        writer.check(bom, diagnostics);
        diagnostics.flush();
        return text.str();
    };
    std::string const unlinked = "<source>:2: error: undefined symbol 'NOSUCH'; only -f elf can leave it for a linker\n";
    CHECK(checked(BinWriter()) == unlinked);
    CHECK(checked(IntelHexWriter()) == unlinked);
    CHECK(checked(SRecordWriter()) == unlinked);
    // In ELF it is an undefined global, for the linker (AMD64: TESTCPU-0's
    // fields can't be relocated at all).
    Bom const amd64 = assembleText(".text\n    CALL nosuch\n", base + "/machines/AMD64.json", diagnosticsText);
    REQUIRE(diagnosticsText.empty());
    std::ostringstream elfText;
    Diagnostics elfDiagnostics(elfText);
    ElfWriter().check(amd64, elfDiagnostics);
    elfDiagnostics.flush();
    CHECK(elfText.str().empty());
    std::ostringstream object;
    ElfWriter().write(amd64, object);
    CHECK(object.str().find(std::string("nosuch") + '\0') != std::string::npos);

    // An undefined .L name is a local label: an error, as in GAS and llvm-mc.
    assembleText(".ORG 0\n    AAD .Lnowhere\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: undefined symbol '.Lnowhere'\n");
    // Where a value is needed now, it stays an error.
    assembleText("WIDTH .EQU NOSUCH\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1: error: undefined symbol 'NOSUCH'\n");

    assembleText(".ORG 0\n.EXTERN Elsewhere\n    AAD Elsewhere\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
}

// SPEC-ENC-9, SPEC-LIM-2
TEST_CASE(".ORG and .ALIGN can't refer forward: their value is needed while reading") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\n.ORG later\nlater: .BYTE 1\n", base + "/machines/SAP-1.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: undefined symbol 'later'\n");
    assembleText(".ORG 0\n.ALIGN N\nN .EQU 4\n", base + "/machines/SAP-1.json", diagnosticsText);
    CHECK(diagnosticsText.find("test.asm:2: error: undefined symbol 'N'\n") == 0);
}

// SPEC-SRC-23, SPEC-DIAG-7
TEST_CASE("A .EXTERN symbol can't be used where its value is needed now") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".EXTERN Elsewhere\nWIDTH .EQU Elsewhere\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: 'Elsewhere' is .EXTERN; its value isn't known in this file\n");
}

// SPEC-SRC-15, SPEC-DIAG-7
TEST_CASE("A duplicate label is an error") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\nhere:\n    AAA\nhere:\n    AAA\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:4: error: 'here' is already defined\ntest.asm:2: note: 'here' is first defined here\n");
}

// SPEC-SRC-13, SPEC-EXPR-22, SPEC-MF-4, SPEC-DIAG-7, SPEC-LIM-5
TEST_CASE("Too many operands, a bad .ALIGN and an oversized number are errors") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\n    AAY R1, R2, R3, R4\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText.find("test.asm:2: error: 'AAY' has 4 operands; this CPU allows at most 3 (maxOperands)") !=
          std::string::npos);

    assembleText(".ORG 0\n.ALIGN 0\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: .ALIGN needs a positive value, got 0\n");

    assembleText(".ORG 0\n    AAD 99999999999999999999\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: number '99999999999999999999' does not fit in 64 bits\n");
}

// SPEC-MF-1, SPEC-MF-26, SPEC-MF-35
TEST_CASE("The \"elf\" block needs elfClass and relocations; an old \"machine\" block is an unknown key") {
    nlohmann::json cpu = elf32Cpu();
    cpu["elf"].erase("elfClass");
    cpu["elf"].erase("relocations");
    cpu["elf"]["e_machine"] = cpu["elf"]["eMachine"]; // a misspelled key
    CHECK(loadProblems(cpu) == std::vector<std::string>{R"(elf: unknown key "e_machine")", R"(elf: missing "elfClass")",
                                                        R"(elf: missing "relocations")"});
    cpu = elf32Cpu();
    cpu["machine"] = cpu["description"];
    cpu.erase("description");
    cpu["elf"].erase("eMachine"); // optional: 0, as an invented CPU's
    CHECK(loadProblems(cpu) == std::vector<std::string>{R"(unknown key "machine")", R"(missing or non-object "description")"});
}

// SPEC-MF-1, SPEC-MF-48, SPEC-MF-93, SPEC-DIAG-3
TEST_CASE("machine file problems are collected with the key or field they belong to") {
    const nlohmann::json cpuJson = nlohmann::json::parse(R"({
        "cpuName": "bad", "CpuName": "old key", "maxOperands": 12,
        "description": { "regCount": 8, "byteOrder": "middle" },
        "fields": {
            "wide":     { "build": "con", "value": "0b1", "bits": 65, "lsb": 0 },
            "oldStyle": { "build": "i1", "bits": 8, "lsb": 0 },
            "noValue":  { "build": "con", "bits": 8, "lsb": 0 }
        },
        "instructions": { "X": { "forms": { "": { "size": 1, "fields": [ "noValue", "missing" ] } } } }
    })");

    const std::vector<std::string> expected = {
        R"(unknown key "CpuName")",
        R"("maxOperands" must be between 2 and 9, got 12 -- using 3)",
        R"(description: missing "addressBits")",
        R"(description: "addressBits" must be between 1 and 64)",
        R"(description: "byteOrder" must be "little" or "big")",
        R"(field 'noValue': a "con" field needs a "value" ("0b...", "0x..." or an integer))",
        R"(field 'oldStyle': "build" must be one of con, set, reg, imm, pcrel, addr, scl)",
        R"(field 'wide': needs 1-64 "bits", "lsb" >= 0, and "valueLsb" + "bits" <= 64)",
        R"(instruction 'X' override '': unknown field "missing")",
    };
    CHECK(loadProblems(cpuJson) == expected);
    CHECK(loadQuietly(cpuJson).cpu.maxOperands() == 3);
}

// SPEC-MF-63, SPEC-DIAG-7
TEST_CASE("A pcrel distance is signed: out of range is an error, never a jump the other way") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // A branch with only an 8-bit form (AMD64's JE now relaxes, plan
    // 0.2:E3.T2): 127 bytes ahead fits; 128 used to be stored as -128.
    nlohmann::json cpu = readJson(base + "/tests/fixtures/branch-cpu.json");
    cpu["description"]["relOffset"] = "after";
    assembleText(".ORG 0\nB far\n.SPACE 127\nfar: B far\n", cpu, diagnosticsText);
    CHECK(diagnosticsText.empty());
    assembleText(".ORG 0\nB far\n.SPACE 128\nfar: B far\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: relative offset 128 out of range for field 'disp8'\n");
    assembleText(".ORG 0\nback: .SPACE 125\nB back\n", cpu, diagnosticsText);
    CHECK(diagnosticsText.empty()); // -128: B is 3 bytes
}

// SPEC-OUT-4, SPEC-OUT-7, SPEC-DIAG-7, SPEC-LIM-7
TEST_CASE("hex and srec report an address beyond 32 bits") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/AMD64.json"; // 64-bit addresses: only the format limits them
    std::string diagnosticsText;
    assembleText(".ORG 0xFFFFFFFF\n.WORD 0x1234\n", cpu, diagnosticsText, {.format = "hex"});
    CHECK(diagnosticsText == "test.asm:2: error: -f hex has 32-bit addresses; this line reaches 0x100000000\n");
    assembleText(".ORG 0xFFFFFFFE\n.WORD 0x1234\n", cpu, diagnosticsText, {.format = "hex"});
    CHECK(diagnosticsText.empty());
    assembleText(".ORG 0xFFFFFFFF\n.WORD 0x1234\n", cpu, diagnosticsText, {.format = "srec"});
    CHECK(diagnosticsText == "test.asm:2: error: -f srec has 32-bit addresses; this line reaches 0x100000000\n");
}

// SPEC-MF-22
TEST_CASE("An address outside machine.description.addressBits is an error, reported once per section") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/TESTCPU-0.json"; // 16-bit addresses
    std::string diagnosticsText;
    assembleText(".ORG 0xFFFF\n.WORD 0x1234\nend:\n", cpu, diagnosticsText, {.format = "hex"});
    CHECK(diagnosticsText ==
          "test.asm:2: error: this line's bytes reach 0x10000, outside the CPU's 16-bit address space\n");
    assembleText(".ORG 0xFFF0\n.SPACE 0x20\n", cpu, diagnosticsText);
    CHECK(diagnosticsText ==
          "test.asm:2: error: this line's bytes reach 0x1000f, outside the CPU's 16-bit address space\n");
    assembleText(".ORG 0x10001\nstart:\n", cpu, diagnosticsText);
    CHECK(diagnosticsText ==
          "test.asm:2: error: this line is at 0x10001, outside the CPU's 16-bit address space\n");
    assembleText(".ORG 0 - 4\n.WORD 0x1234\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: this line is at a negative address (-4), outside the "
                             "CPU's 16-bit address space\n");
    // The last byte at 0xFFFF, and a label one past it, fit.
    assembleText(".ORG 0xFFFE\n.WORD 0x1234\nend:\n", cpu, diagnosticsText);
    CHECK(diagnosticsText.empty());
}

// SPEC-MF-24
TEST_CASE("machine.description.relOffset is required when the CPU has a pcrel field, and must be before or after") {
    CHECK(loadProblems(branchCpu("")) ==
          std::vector<std::string>{R"(description: missing "relOffset" ("before" or "after"), needed by pcrel field 'disp8')"});
    CHECK(loadProblems(branchCpu("during")) == std::vector<std::string>{R"(description: "relOffset" must be "before" or "after")"});
}

// SPEC-SRC-6, SPEC-SRC-15
TEST_CASE("An indented duplicate label is still a duplicate") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(".ORG 0\nhere: AAA\n  here: AAA\n", base + "/machines/TESTCPU-0.json", diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3: error: 'here' is already defined\ntest.asm:2: note: 'here' is first defined here\n");
}

// SPEC-MF-61, SPEC-DIAG-7
TEST_CASE("AT&T scaled-index operand: a scale other than 1, 2, 4 or 8 is an error") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/TESTCPU-0.json";
    const AssembleOptions att{.syntax = Syntax::att};
    std::string diagnosticsText;

    for (const char* scale : {"0", "3", "16"}) {
        CAPTURE(scale);
        assembleText(std::string(".ORG 0\n    AAZ 0(%R1,%R2,") + scale + ")\n", cpu, diagnosticsText, att);
        CHECK(diagnosticsText == std::string("test.asm:2: error: scale ") + scale +
                                     " is not a valid SIB scale; must be 1, 2, 4 or 8\n");
    }
}

// SPEC-MF-20, SPEC-DIAG-7
TEST_CASE("A register out of range is an error inside a memory operand too, not truncated") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/TESTCPU-0.json";
    const AssembleOptions att{.syntax = Syntax::att};
    std::string diagnosticsText;

    assembleText(".ORG 0\n    AAZ 0(%R1,%R9,2)\n", cpu, diagnosticsText, att);
    CHECK(diagnosticsText == "test.asm:2: error: register 'R9' is out of range; this CPU has R0-R7\n");
    assembleText(".ORG 0\n    AAZ 0(%R8,%R1,2)\n", cpu, diagnosticsText, att);
    CHECK(diagnosticsText == "test.asm:2: error: register 'R8' is out of range; this CPU has R0-R7\n");
    assembleText(".ORG 0\n    AAF 4(%R9)\n", cpu, diagnosticsText, att);
    CHECK(diagnosticsText == "test.asm:2: error: register 'R9' is out of range; this CPU has R0-R7\n");

    for (const char* line : {"AAK R1, [R9]", "AAF [R9 + 4]", "AAG [[R12 + 4]]", "AAC [R8]"}) {
        CAPTURE(line);
        assembleText(std::string(".ORG 0\n    ") + line + "\n", cpu, diagnosticsText);
        CHECK(diagnosticsText.find("is out of range; this CPU has R0-R7") != std::string::npos);
    }
}

// SPEC-SRC-21, SPEC-DIAG-7
TEST_CASE(".SET errors: use before the first .SET, and clashes with labels and .EQU") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/TESTCPU-0.json";
    std::string diagnosticsText;
    assembleText(".ORG 0\n    AAD X\nX .SET 5\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: undefined symbol 'X'\n");

    assembleText(".ORG 0\nX .SET X + 1\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2: error: undefined symbol 'X'\n");

    assembleText(".ORG 0\nX .SET 1\nX .EQU 2\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3: error: 'X' is already a .SET constant; a name can't be both\n"
                             "test.asm:2: note: 'X' is first defined here\n");

    assembleText(".ORG 0\nX .EQU 2\nX .SET 1\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3: error: 'X' is already defined as a label or .EQU constant; a name can't also be a .SET constant\n"
                             "test.asm:2: note: 'X' is first defined here\n");

    assembleText(".ORG 0\nhere: AAA\nhere .SET 1\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3: error: 'here' is already defined as a label or .EQU constant; a name can't also be a .SET constant\n"
                             "test.asm:2: note: 'here' is first defined here\n");

    assembleText(".ORG 0\nhere .SET 1\nhere: AAA\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:3: error: 'here' is already defined\ntest.asm:2: note: 'here' is first defined here\n");
}

TEST_CASE("disp(reg) cut short by the line's end is a syntax error, not a crash (issue 44)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    assembleText(readFile(base + "/tests/fuzz/regressions/fuzz_source/cut-base-memory.asm"),
                 base + "/machines/RV32I.json", diagnosticsText);
    CHECK(diagnosticsText == R"(test.asm:2:7: error: no viable alternative at input '\tjr\tr(\n')" "\n");
}

TEST_CASE("Source that isn't valid UTF-8 is a syntax error at its line and column (issue 37)") {
    const std::string base = PTASM_SOURCE_DIR;
    const std::string cpu = base + "/machines/AMD64.json";
    std::string diagnosticsText;
    assembleText(readFile(base + "/tests/fuzz/regressions/fuzz_source/invalid-utf8.asm"), cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1:16: error: byte 0xE9 isn't valid UTF-8; source is read as UTF-8\n");
    // Columns count characters: the 2-byte \u00e9 before the bad byte is one.
    assembleText("RET\n; caf\xc3\xa9 \xc0\x80\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:2:8: error: byte 0xC0 isn't valid UTF-8; source is read as UTF-8\n");
    assembleText("; surrogate \xed\xa0\x80\n", cpu, diagnosticsText);
    CHECK(diagnosticsText == "test.asm:1:13: error: byte 0xED isn't valid UTF-8; source is read as UTF-8\n");
    assembleText("RET ; caf\xc3\xa9, \xe2\x82\xac, \xf0\x9f\x98\x80\n", cpu, diagnosticsText);
    CHECK(diagnosticsText.empty()); // well-formed 2-, 3- and 4-byte characters are fine
}

// SPEC-MF-93, SPEC-DIAG-3
TEST_CASE("A machine file number too large for a double is invalid JSON, named by its file (issue 38)") {
    const std::string base = PTASM_SOURCE_DIR;
    std::ostringstream text;
    Diagnostics diagnostics(text);
    diagnostics.setConfigName("number-overflow.json");
    CHECK_FALSE(loadCpuFile(base + "/tests/fuzz/regressions/fuzz_cpu_json/number-overflow.json", diagnostics).has_value());
    diagnostics.flush();
    CHECK(text.str().starts_with("number-overflow.json: fatal error: invalid JSON: "));
    CHECK(text.str().find("number overflow") != std::string::npos);
}

// SPEC-MF-2
TEST_CASE("A machine file may name its schema with \"$schema\", a string (E2.A8)") {
    nlohmann::json cpu = elf32Cpu();
    cpu["$schema"] = "./machine_schema.json";
    CHECK(loadProblems(cpu).empty());
    cpu["$schema"] = 1;
    CHECK(loadProblems(cpu) ==
          std::vector<std::string>{R"("$schema" must be a string: the path or URL of the machine file schema)"});
}


// SPEC-SRC-19
TEST_CASE("--defsym: a constant as .EQU makes; the source can't define it again") {
    const std::string cpu = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::string diagnosticsText;
    const std::vector<std::pair<std::string, int64_t>> limit{{"LIMIT", 0x7ff}, {"NEG", -5}};
    Bom const bom = assembleText("start:\n    addi r1, r0, LIMIT\n    addi r2, r0, NEG\n", cpu, diagnosticsText,
                                 {.defsyms = limit});
    CHECK(diagnosticsText.empty());
    CHECK(allBytes(bom) == std::vector<std::uint8_t>{0x93, 0x00, 0xf0, 0x7f, 0x13, 0x01, 0xb0, 0xff});

    assembleText("LIMIT .EQU 4\n", cpu, diagnosticsText, {.defsyms = limit});
    CHECK(diagnosticsText == "test.asm:1: error: 'LIMIT' is already defined by --defsym\n");
    assembleText("limit .SET 4\n", cpu, diagnosticsText, {.defsyms = limit});
    CHECK(diagnosticsText == "test.asm:1: error: 'limit' is already defined by --defsym\n");
    assembleText("Limit:\n    nop\n", cpu, diagnosticsText, {.defsyms = limit});
    CHECK(diagnosticsText == "test.asm:1: error: 'Limit' is already defined by --defsym\n");

    assembleText("    nop\n", cpu, diagnosticsText, {.defsyms = {{"A", 1}, {"a", 2}}});
    CHECK(diagnosticsText == "ptasm: fatal error: --defsym 'a' is given more than once\n");
    // AT&T names keep their case, so A and a are two names there.
    assembleText("    nop\n", cpu, diagnosticsText, {.syntax = Syntax::att, .defsyms = {{"A", 1}, {"a", 2}}});
    CHECK(diagnosticsText.empty());
}

// SPEC-SRC-17, SPEC-EXPR-5, SPEC-ENC-10
TEST_CASE("Values known only later: a deferred .EQU and .SPACE on a CPU without widths; a cycle is an error") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    // SAP-1: .SPACE N with N defined later still lays out (plan 0.2:E2.A2).
    Bom const bom = assembleText(".ORG 0\n.SPACE N\nN .EQU 3\nhere: .BYTE 0x09\nLDA here\n",
                                 base + "/machines/SAP-1.json", diagnosticsText);
    CHECK(diagnosticsText.empty());
    std::vector<std::uint8_t> bytes;
    for (const Section& section : bom.sections) {
        for (const Statement& line : section.lines) {
            bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
        }
    }
    CHECK(bytes == std::vector<std::uint8_t>{0x00, 0x00, 0x00, 0x09, 0x13});
    assembleText("A .EQU B + 1\nB .EQU A + 1\n", base + "/machines/SAP-1.json", diagnosticsText);
    CHECK(diagnosticsText.find("'A' can't be worked out: it depends on itself") != std::string::npos);
}


// SPEC-SRC-18, SPEC-EXPR-1, SPEC-EXPR-6, SPEC-EXPR-7, SPEC-EXPR-8
TEST_CASE("Formulas (plan 0.2:E2.A1): a constant, with labels only in differences; what can't be worked out") {
    const std::string base = PTASM_SOURCE_DIR;
    std::string diagnosticsText;
    auto const errorsOf = [&](const std::string& source) {
        assembleText(source, base + "/machines/AMD64.json", diagnosticsText);
        return diagnosticsText;
    };
    CHECK(errorsOf(".DATA\n.QUAD 1/0\n") == "test.asm:2: error: division by zero in a formula\n");
    CHECK(errorsOf(".DATA\nmsg: .QUAD msg*2\n") ==
          "test.asm:2: error: a label in a formula must be in a difference (end - start), as GNU as and llvm-mc take it\n");
    CHECK(errorsOf(".DATA\n.QUAD 1<<64\n") == "test.asm:2: error: a shift by 64 in a formula: 0 to 63\n");
    CHECK(errorsOf(".DATA\n.QUAD rax*2\n") == "test.asm:2: error: 'rax' is a register; it can't be in a formula\n");
    CHECK(errorsOf(".DATA\n.QUAD NOSUCH*2\n") == "test.asm:2: error: undefined symbol 'NOSUCH'\n");
    // A forward constant's multiple, as GNU as works it out (llvm-mc drops the * 4): [rbp + 12].
    Bom const bom = assembleText(".TEXT\nMOV eax, dword ptr [rbp + N*4]\nN .EQU 3\n", base + "/machines/AMD64.json",
                                 diagnosticsText);
    CHECK(diagnosticsText.empty());
    CHECK(bom.sections.front().lines.front().bytes == std::vector<std::uint8_t>{0x8b, 0x45, 0x0c});
    // No output shows a formula's constant.
    for (const auto& [key, value] : bom.symbols.values()) {
        CHECK_FALSE(isFormulaName(key));
    }
}

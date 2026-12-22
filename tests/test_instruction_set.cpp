#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <cstdint>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ptasm/cpu/Form.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Problems.h"

namespace {

using Json = nlohmann::json;

Json readJson(const std::string& relativePath) {
    std::ifstream file(std::string(PTASM_SOURCE_DIR) + "/" + relativePath);
    return Json::parse(file);
}

ptasm::InstructionSet loadSet(const Json& json, std::vector<std::string>& problems) {
    ptasm::InstructionSet set;
    Problems found;
    set.load(json, found);
    for (const Problem& problem : found) {
        problems.push_back(problem.message);
    }
    return set;
}

std::string joined(const std::vector<std::string>& problems) {
    std::string text;
    for (const std::string& problem : problems) {
        text += problem + "\n";
    }
    return text;
}

// Today's ArgType numbering (Bom.h) and the E2.T2 mode it becomes.
// The parsed form, after the test's own REQUIRE(form.has_value()).
const ptasm::Form& formOf(const std::optional<ptasm::Form>& form) {
    if (!form.has_value()) {
        throw std::logic_error("no form parsed");
    }
    return *form;
}

constexpr int kNotARelocationType = 27; // a number where a relocation's type name belongs
constexpr int kNegativeLsb = -20;

} // namespace

// SPEC-MF-48, SPEC-MF-49, SPEC-MF-50, SPEC-MF-53, SPEC-MF-82, SPEC-MF-83, SPEC-MF-85, SPEC-MF-87, SPEC-MF-88
TEST_CASE("A family-based machine file loads with no problems") {
    std::vector<std::string> problems;
    ptasm::InstructionSet const set = loadSet(readJson("tests/fixtures/family-cpu.json"), problems);
    CHECK(joined(problems) == "");
    CHECK(set.formsOf("MOV").size() == 14);
    CHECK(set.find("POP", "imm") == nullptr);
    CHECK(set.find("PUSH", "imm") != nullptr);
    CHECK(set.find("JMP", "[reg + imm]") == nullptr);
    CHECK(set.find("BR", "[reg + imm]") != nullptr);
}

// The proof that the migration script says exactly what each of today's
// machine files says: every rule, several register/number samples,
// identical bytes. AMD64 isn't here: its `MOV r32, imm32` writes the
// register over the opcode's low bits (B8+r), which the script reports
// as an overlap rather than converting.
// SPEC-MF-55
TEST_CASE("A field's \"target\" is data, call or jump") {
    Json json = readJson("tests/fixtures/family-cpu.json");
    json["fields"]["imm16"]["target"] = "jump";
    std::vector<std::string> problems;
    loadSet(json, problems);
    CHECK(joined(problems) == "");
    json["fields"]["imm16"]["target"] = "code"; // the name before call/jump
    loadSet(json, problems);
    CHECK(joined(problems).find(R"("target" must be "data", "call" or "jump")") != std::string::npos);
}

// SPEC-MF-54
TEST_CASE("A field's \"signed\" is a boolean, on an imm or addr field only") {
    Json json = readJson("tests/fixtures/family-cpu.json");
    json["fields"]["imm16"]["signed"] = true;
    std::vector<std::string> problems;
    loadSet(json, problems);
    CHECK(joined(problems) == "");
    json["fields"]["imm16"]["signed"] = "yes";
    loadSet(json, problems);
    CHECK(joined(problems).find(R"("signed" must be true or false)") != std::string::npos);
    json["fields"]["imm16"].erase("signed");
    json["fields"]["src"]["signed"] = true;
    problems.clear();
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(only an "imm" or "addr" field can be "signed")") != std::string::npos);
}

// SPEC-MF-89, SPEC-MF-90
TEST_CASE("A form removed from a family can be added back as a hand-written override") {
    Json json = readJson("tests/fixtures/family-cpu.json");
    std::vector<std::string> problems;
    ptasm::InstructionSet const original = loadSet(json, problems);
    REQUIRE(problems.empty());

    json["instructions"]["ADD"]["remove"] = Json::array({"reg, reg"});
    ptasm::InstructionSet const removed = loadSet(json, problems);
    CHECK(joined(problems).empty());
    CHECK(removed.find("ADD", "reg, reg") == nullptr);

    // Spelled out as manually as possible: inline layout, every value and
    // every operand part stated, nothing inherited from a family.
    json["instructions"]["ADD"]["forms"] = Json::parse(R"({
        "reg, reg": {
            "size": 2,
            "fields": ["opcode", "mode", "dir", "src", "dst"],
            "set": { "opcode": "0b000110", "mode": "0b000", "dir": "0b0" },
            "from": { "dst": "op1.reg1", "src": "op2.reg1" } } })");
    ptasm::InstructionSet const restored = loadSet(json, problems);
    CHECK(joined(problems).empty());
    const ptasm::Encoding* family = original.find("ADD", "reg, reg");
    const ptasm::Encoding* manual = restored.find("ADD", "reg, reg");
    REQUIRE(family != nullptr);
    REQUIRE(manual != nullptr);
    std::vector<ptasm::OperandValues> const operands = {{.registers = {4}, .numbers = {}},
                                                        {.registers = {2}, .numbers = {}}};
    std::vector<uint8_t> familyBytes;
    std::vector<uint8_t> manualBytes;
    std::string problem;
    REQUIRE(original.encode(*family, operands, familyBytes, problem));
    REQUIRE(restored.encode(*manual, operands, manualBytes, problem));
    CHECK(familyBytes == manualBytes);
}

// SPEC-MF-48, SPEC-MF-66, SPEC-MF-84, SPEC-MF-87, SPEC-MF-89, SPEC-MF-91, SPEC-MF-93
TEST_CASE("Load-time checks name what's wrong") {
    Json const base = readJson("tests/fixtures/family-cpu.json");
    struct Case {
        const char* change;
        const char* expected;
    };
    std::vector<Case> const cases = {
        {R"({"formats": {"two": {"size": 2, "fields": ["opcode", "mode", "src", "dst"]}}})",
         "format 'two': bit 6 belongs to no field or reserved range"},
        {R"({"formats": {"one": {"size": 2, "fields": ["opcode", "mode", "dst"], "unused": ["6-2"]}}})",
         "format 'one': bit 2 is claimed twice"},
        {R"({"fields": {"dir": {"build": "con", "bits": 1, "lsb": 6}}})",
         R"(field 'dir': a "con" field needs a "value")"},
        {R"({"instructions": {"INC": {"modeSet": "reg", "set": {"opcode": "0b1000000"}}}})",
         "the value for 'opcode' doesn't fit; it would lose a 1 bit"},
        {R"({"instructions": {"INC": {"modeSet": "reg", "set": null}}})",
         "instruction 'INC' form 'reg': field 'opcode' is filled by nothing"},
        {R"({"instructions": {"POP": {"modeSet": "any", "set": {"opcode": 17}, "remove": ["[imm + reg]"]}}})",
         "lists '[imm + reg]', which isn't one of its modeSet's forms"},
        {R"({"modeSets": {"reg": {"op1": null}}})",
         "instruction 'INC' form 'reg': op1's reg1 isn't encoded by any field"},
        {R"({"modeSets": {"reg": {"formats": {"default": "one"}, "op1": {"reg1": "dst"},
             "patterns": {"reg": {"modeFrom": "op1"}, "reg|imm": {}}}}})",
         "matched by two patterns"},
        {R"({"modes": {"[regg]": {"mode": 1}}})", "mode '[regg]': isn't an operand mode"},
    };
    for (const Case& testCase : cases) {
        Json json = base;
        json.merge_patch(Json::parse(testCase.change));
        std::vector<std::string> problems;
        loadSet(json, problems);
        std::string const reported = joined(problems);
        CHECK_MESSAGE(reported.find(testCase.expected) != std::string::npos, std::string(testCase.expected), " -- got: ", reported);
    }
}

// SPEC-MF-66, SPEC-MF-97
TEST_CASE("Reserved bits: \"zeros\" must be zero, \"ignored\" don't matter, \"unused\" reads as \"zeros\"") {
    Json const base = readJson("tests/fixtures/family-cpu.json");
    using Ranges = std::vector<std::pair<int, int>>;
    std::vector<uint8_t> const expected = [&] {
        std::vector<std::string> problems;
        ptasm::InstructionSet const set = loadSet(base, problems);
        std::vector<uint8_t> bytes;
        std::string problem;
        REQUIRE(set.encode(*set.find("INC", "reg"), {{.registers = {5}, .numbers = {}}}, bytes, problem));
        return bytes;
    }();

    SUBCASE("both kinds, kept apart, encoded as 0") {
        Json json = base;
        json.merge_patch(Json::parse(R"({"formats": {"one": {"unused": null, "zeros": ["6-5"], "ignored": ["4-3"]}}})"));
        std::vector<std::string> problems;
        ptasm::InstructionSet const set = loadSet(json, problems);
        REQUIRE(joined(problems).empty());
        const ptasm::Encoding* encoding = set.find("INC", "reg");
        REQUIRE(encoding != nullptr);
        CHECK(encoding->format.zeros == Ranges{{5, 6}});
        CHECK(encoding->format.ignored == Ranges{{3, 4}});
        std::vector<uint8_t> bytes;
        std::string problem;
        REQUIRE(set.encode(*encoding, {{.registers = {5}, .numbers = {}}}, bytes, problem));
        CHECK(bytes == expected);
    }
    SUBCASE("\"unused\" is \"zeros\"") {
        std::vector<std::string> problems;
        ptasm::InstructionSet const set = loadSet(base, problems);
        REQUIRE(joined(problems).empty());
        const ptasm::Encoding* encoding = set.find("INC", "reg");
        REQUIRE(encoding != nullptr);
        CHECK(encoding->format.zeros == Ranges{{3, 6}});
        CHECK(encoding->format.ignored.empty());
    }
    SUBCASE("a bit is one kind or the other") {
        Json json = base;
        json.merge_patch(Json::parse(R"({"formats": {"one": {"unused": null, "zeros": ["6-4"], "ignored": ["4-3"]}}})"));
        std::vector<std::string> problems;
        loadSet(json, problems);
        CHECK(joined(problems).find("format 'one': bit 4 is claimed twice") != std::string::npos);
    }
    SUBCASE("a range written wrong names its key") {
        Json json = base;
        json.merge_patch(Json::parse(R"({"formats": {"one": {"unused": null, "zeros": ["6-5"], "ignored": ["3-4x"]}}})"));
        std::vector<std::string> problems;
        loadSet(json, problems);
        CHECK(joined(problems).find(R"("ignored" ranges are written "high-low")") != std::string::npos);
    }
}

// SPEC-MF-51, SPEC-MF-52, SPEC-MF-66, SPEC-ENC-1
TEST_CASE("A field in pieces: one value scattered, strict about dropped bits") {
    Json const json = Json::parse(R"({
        "fields": {
            "opcode":   { "build": "set", "bits": 7, "lsb": 0 },
            "b_offset": { "build": "imm", "pieces": [
                { "bits": 1, "lsb": 31, "valueLsb": 12 },
                { "bits": 6, "lsb": 25, "valueLsb": 5 },
                { "bits": 4, "lsb": 8,  "valueLsb": 1 },
                { "bits": 1, "lsb": 7,  "valueLsb": 11 } ] } },
        "formats": { "b": { "size": 4, "fields": ["opcode", "b_offset"], "unused": ["24-12"] } },
        "modeSets": { "imm": { "formats": { "default": "b" }, "op1": { "num1": "b_offset" },
                               "patterns": { "imm": {} } } },
        "instructions": { "BR": { "modeSet": "imm", "set": { "opcode": "0x63" } } } })");
    std::vector<std::string> problems;
    ptasm::InstructionSet const set = loadSet(json, problems);
    REQUIRE(joined(problems).empty());
    const ptasm::Encoding* encoding = set.find("BR", "imm");
    REQUIRE(encoding != nullptr);
    std::vector<uint8_t> bytes;
    std::string problem;

    REQUIRE(set.encode(*encoding, {{.registers = {}, .numbers = {0x812}}}, bytes, problem));
    // imm[12]=0 -> bit 31; imm[10:5]=0 -> 30:25; imm[4:1]=1001 -> 11:8; imm[11]=1 -> bit 7.
    CHECK(bytes == std::vector<uint8_t>{0xE3, 0x09, 0x00, 0x00});

    CHECK_FALSE(set.encode(*encoding, {{.registers = {}, .numbers = {3}}}, bytes, problem));
    CHECK(problem.find("doesn't fit") != std::string::npos);

    REQUIRE(set.encode(*encoding, {{.registers = {}, .numbers = {-2}}}, bytes, problem));
    CHECK(bytes == std::vector<uint8_t>{0xE3, 0x0F, 0x00, 0xFE});
}

// SPEC-MF-67, SPEC-MF-70
TEST_CASE("Mode parts, and the | shorthand") {
    CHECK(ptasm::partsOf("[reg + imm]").registers == 1);
    CHECK(ptasm::partsOf("[reg + imm]").numbers == 1);
    CHECK(ptasm::partsOf("[pc + reloc]").registers == 0);
    CHECK(ptasm::partsOf("[pc + reloc]").numbers == 1);
    CHECK(ptasm::expandAlternatives("[pc + imm|local|reloc]") ==
          std::vector<std::string>{"[pc + imm]", "[pc + local]", "[pc + reloc]"});
    CHECK(ptasm::expandAlternatives("reg, imm|reloc") == std::vector<std::string>{"reg, imm", "reg, reloc"});
}

// SPEC-MF-67, SPEC-MF-91
TEST_CASE("Forms: every machine file form parses, prints back as written, and finds its encoding") {
    for (const char* cpu : {"machines/AMD64.json", "machines/I386.json", "machines/MSP430.json",
                            "machines/SAP-1.json", "machines/TESTCPU-0.json", "machines/RV32I.json", "machines/OR1K.json",
                            "tests/fixtures/address-parts-cpu.json", "tests/fixtures/family-cpu.json"}) {
        CAPTURE(cpu);
        std::vector<std::string> problems;
        ptasm::InstructionSet const set = loadSet(readJson(cpu), problems);
        for (const std::string& mnemonic : set.mnemonics()) {
            for (const std::string& text : set.formsOf(mnemonic)) {
                CAPTURE(text);
                std::optional<ptasm::Form> const form = ptasm::parseForm(text);
                REQUIRE(form.has_value());
                CHECK(ptasm::formText(formOf(form)) == text);
                CHECK(set.find(mnemonic, formOf(form)) != nullptr);
            }
        }
    }
}

// SPEC-EXPR-10, SPEC-MF-69
TEST_CASE("Forms: an address part wraps a mode's number word") {
    using ptasm::Word;
    std::optional<ptasm::Form> const form = ptasm::parseForm("reg, [reg + %lo(local)]");
    REQUIRE(form.has_value());
    CHECK(formOf(form)[1] == ptasm::Mode{.depth = 1, .words = {Word::reg, Word::local}, .part = "%lo"});
    CHECK(ptasm::formText(formOf(form)) == "reg, [reg + %lo(local)]");
    CHECK(formOf(ptasm::parseForm("ha(reloc)")).front().part == "ha");
    CHECK(ptasm::parseForm("ha(reloc)") != ptasm::parseForm("reloc"));
    CHECK_FALSE(ptasm::parseForm("%hi(reg)").has_value());
    CHECK_FALSE(ptasm::parseForm("%hi(imm").has_value());
    CHECK_FALSE(ptasm::parseForm("%(imm)").has_value());
    CHECK_FALSE(ptasm::parseForm("[%lo(reg + imm)]").has_value());
    CHECK(ptasm::partsOf("[reg + %lo(local)]").registers == 1);
    CHECK(ptasm::partsOf("[reg + %lo(local)]").numbers == 1);
    CHECK(ptasm::expandAlternatives("reg, %hi(imm|reloc)") == std::vector<std::string>{"reg, %hi(imm)", "reg, %hi(reloc)"});
    // A part among a word's choices is one choice (plan 0.2:E2.A5).
    CHECK(ptasm::expandAlternatives("t:imm|local|@plt(local|reloc)") ==
          std::vector<std::string>{"t:imm", "t:local", "t:@plt(local)", "t:@plt(reloc)"});
    CHECK(ptasm::expandAlternatives("reg, [reg + imm|%lo(local)]") ==
          std::vector<std::string>{"reg, [reg + imm]", "reg, [reg + %lo(local)]"});
    CHECK_FALSE(ptasm::parseForm("imm|@plt(local)").has_value()); // a form is one choice
}

// SPEC-MF-56, SPEC-MF-58, SPEC-MF-59
TEST_CASE("A field's \"round\" needs a valueLsb; its \"relocation\" is a type, on an addr or pcrel field") {
    Json json = readJson("tests/fixtures/address-parts-cpu.json");
    std::vector<std::string> problems;
    loadSet(json, problems);
    CHECK(joined(problems) == "");
    json["fields"]["lo12_i"]["round"] = true;
    json["fields"]["imm12"]["relocation"] = kNotARelocationType;
    json["fields"]["hi20"]["relocation"] = -1;
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(field 'lo12_i': only an "imm", "addr" or "pcrel" field with a "valueLsb" can "round")") !=
          std::string::npos);
    CHECK(joined(problems).find(R"(field 'imm12': only an "addr" or "pcrel" field has a "relocation")") !=
          std::string::npos);
    CHECK(joined(problems).find(R"(field 'hi20': "relocation" must be an ELF relocation type)") != std::string::npos);
    // "parts" (plan 0.2:E3.T1): an addr field's, each with its relocation type.
    json = readJson("tests/fixtures/address-parts-cpu.json");
    json["fields"]["lo12_i"]["parts"] = Json::parse(R"({"%pcrel_lo": {"pairedWith": "%pcrel_hi"}})");
    problems.clear();
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(field 'lo12_i': part '%pcrel_lo' is {"relocation": an ELF relocation type)") !=
          std::string::npos);
    // A pairing may name several parts (plan 0.2:E2.A5), never none.
    json["fields"]["lo12_i"]["parts"] =
        Json::parse(R"({"%pcrel_lo": {"relocation": 24, "pairedWith": ["%pcrel_hi", "%got_pcrel_hi"]}})");
    problems.clear();
    ptasm::InstructionSet const paired = loadSet(json, problems);
    CHECK(paired.field("lo12_i")->parts.at("%pcrel_lo").pairedWith ==
          std::vector<std::string>{"%pcrel_hi", "%got_pcrel_hi"});
    CHECK(problems.empty());
    json["fields"]["lo12_i"]["parts"] = Json::parse(R"({"%pcrel_lo": {"relocation": 24, "pairedWith": []}})");
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(part '%pcrel_lo' is {"relocation": an ELF relocation type, "pairedWith": "%part" or)") !=
          std::string::npos);
    // "distance" (plan 0.2:E2.A5): a pcrel field's only.
    json = readJson("tests/fixtures/address-parts-cpu.json");
    json["fields"]["lo12_i"]["distance"] = true;
    problems.clear();
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(field 'lo12_i': "distance" is a "pcrel" field's true or false)") != std::string::npos);
    // "marker" (plan 0.2:E3.A11): an addr field with a relocation and no bits.
    json = readJson("tests/fixtures/address-parts-cpu.json");
    json["fields"]["lo12_i"]["marker"] = true;
    problems.clear();
    loadSet(json, problems);
    CHECK(joined(problems).find(R"(field 'lo12_i': a "marker" is an "addr" field with a "relocation" and no bits)") !=
          std::string::npos);
}

// SPEC-EXPR-13, SPEC-MF-68, SPEC-MF-71
TEST_CASE("Forms: modes by bracket depth and words; local -> reloc is a word swap") {
    using ptasm::Word;
    std::optional<ptasm::Form> const form = ptasm::parseForm("reg, [[pc + local]]");
    REQUIRE(form.has_value());
    CHECK(formOf(form) == ptasm::Form{{.depth = 0, .words = {Word::reg}}, {.depth = 2, .words = {Word::pc, Word::local}}});
    CHECK(ptasm::formText(ptasm::replaceWord(formOf(form), Word::local, Word::reloc)) == "reg, [[pc + reloc]]");
    std::optional<ptasm::Form> const scaled = ptasm::parseForm("[reg + reg * imm + local]");
    REQUIRE(scaled.has_value());
    CHECK(formOf(scaled).front().words == std::vector<Word>{Word::reg, Word::reg, Word::scale, Word::local});
    CHECK(formOf(ptasm::parseForm("")).empty());
    // Any other name is a register's (plan 0.2:E1.A2); the loader checks it is one.
    std::optional<ptasm::Form> const named = ptasm::parseForm("reg64, [RSP + imm8]:32");
    REQUIRE(named.has_value());
    CHECK(formOf(named)[1].named == std::vector<std::string>{"rsp", ""});
    CHECK(ptasm::formText(formOf(named)) == "reg64, [rsp + imm8]:32");
    CHECK_FALSE(ptasm::parseForm("reg, [sp * imm]").has_value()); // a scale is a number
    CHECK_FALSE(ptasm::parseForm("reg, %lo(cl)").has_value());    // an address part wraps a number
    CHECK_FALSE(ptasm::parseForm("[reg").has_value());
}

// SPEC-MF-79
TEST_CASE("Forms: a register space's name is a number word written as one of its registers (plan 0.2:E1.A5)") {
    using ptasm::Word;
    std::optional<ptasm::Form> const form = ptasm::parseForm("reg, reg, spr", {"spr"});
    REQUIRE(form.has_value());
    CHECK(formOf(form)[2].words == std::vector<Word>{Word::imm});
    CHECK(formOf(form)[2].spaces == std::vector<std::string>{"spr"});
    CHECK(ptasm::formText(formOf(form)) == "reg, reg, spr");
    std::optional<ptasm::Form> const number = ptasm::parseForm("reg, reg, imm", {"spr"});
    REQUIRE(number.has_value());
    CHECK(formOf(form) != formOf(number));
    // Not a space: a register's name, as before.
    std::optional<ptasm::Form> const named = ptasm::parseForm("reg, reg, spr");
    REQUIRE(named.has_value());
    CHECK(formOf(named).at(2).named == std::vector<std::string>{"spr"});
    CHECK_FALSE(ptasm::parseForm("reg, %lo(spr)", {"spr"}).has_value()); // a space's name is a whole number
    CHECK(ptasm::partsOf("spr", {"spr"}).numbers == 1);
}

TEST_CASE("A field with a negative lsb is reported and left out, not indexed (issue 40)") {
    Json json = readJson("tests/fixtures/family-cpu.json");
    json["fields"]["dst"]["lsb"] = kNegativeLsb;
    std::vector<std::string> problems;
    loadSet(json, problems); // under ASan, an out-of-bounds write before the fix
    CHECK(joined(problems).find(R"(field 'dst': needs 1-64 "bits", "lsb" >= 0)") != std::string::npos);
    CHECK(joined(problems).find("belongs to no field or reserved range") != std::string::npos);
}


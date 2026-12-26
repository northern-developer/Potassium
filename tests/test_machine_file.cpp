#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <stdexcept>
#include <stdlib.h> // NOLINT(modernize-deprecated-headers) -- setenv and unsetenv are POSIX, declared here
#include <system_error>
#include <tuple>
#include <unistd.h>
#include <utility>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cli/Cli.h"
#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Problems.h"
#include "ptasm/cpu/SystemFile.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/MachineGrammar.h"
#include "ptasm/cpu/FileKind.h"
#include "ptasm/cpu/TidyMachine.h"
#include "ptasm/util/Text.h"

#include "harness.h"

namespace {

// A fresh folder for one test's machine files, removed afterwards.
class Folder {
public:
    Folder() {
        static std::atomic<int> count{0};
        path = std::filesystem::temp_directory_path() /
               ("ptasm-machine-file-" + std::to_string(getpid()) + "-" + std::to_string(count++));
        std::filesystem::create_directories(path);
    }
    Folder(const Folder&) = delete;
    Folder(Folder&&) = delete;
    Folder& operator=(const Folder&) = delete;
    Folder& operator=(Folder&&) = delete;
    ~Folder() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    // Writes `json` as `name` and returns its path.
    [[nodiscard]] std::string write(const std::string& name, const nlohmann::json& json) const {
        std::filesystem::path const file = path / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file) << json.dump(2);
        return file.string();
    }

private:
    std::filesystem::path path;
};

// What loading `path` with -m reports, as text, the -m file named "top".
struct Loaded {
    std::optional<LoadedCpu> cpu;
    std::string text;
};

Loaded load(const std::string& path) {
    std::ostringstream text;
    std::optional<LoadedCpu> cpu;
    {
        Diagnostics diagnostics(text);
        diagnostics.setConfigName("top");
        cpu = loadCpuFile(path, diagnostics);
        diagnostics.flush();
    }
    return {.cpu = std::move(cpu), .text = text.str()};
}

bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

// The loaded CPU, after the test's own REQUIRE(loaded.cpu.has_value()).
const LoadedCpu& cpuOf(const Loaded& loaded) {
    if (!loaded.cpu.has_value()) {
        throw std::logic_error("no CPU loaded");
    }
    return *loaded.cpu;
}

constexpr int kBaseAddressBits = 16; // the elf32-cpu fixture's
constexpr int kWideAddressBits = 32;

} // namespace

// SPEC-MF-5
TEST_CASE("A file without includes loads as before") {
    Folder const folder;
    Loaded const loaded = load(folder.write("base.json", elf32Cpu()));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).machine.cpuName == "ELF32");
    CHECK(cpuOf(loaded).files.size() == 1);
}

// SPEC-MF-9, SPEC-MF-12
TEST_CASE("include: a superset adds to its subset, inherits cpuName, and replaces it") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json superset = {{"include", {"base.json"}}};
    superset["instructions"]["NOP2"] = elf32Cpu()["instructions"]["RET"];
    Loaded loaded = load(folder.write("plus.json", superset));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).machine.cpuName == "ELF32"); // inherited
    CHECK(cpuOf(loaded).cpu.isa().formsOf("NOP2").size() == 1);
    CHECK(cpuOf(loaded).cpu.isa().formsOf("MOV") == cpuOf(load(folder.write("base.json", elf32Cpu()))).cpu.isa().formsOf("MOV"));
    CHECK(cpuOf(loaded).files.size() == 2);

    superset["replace"] = {{"cpuName", "ELF32-PLUS"}, {"description", {{"addressBits", kWideAddressBits}}}};
    loaded = load(folder.write("plus.json", superset));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).machine.cpuName == "ELF32-PLUS");
    CHECK(cpuOf(loaded).machine.description.addressBits == kWideAddressBits);
}

// SPEC-MF-10
TEST_CASE("Changing an inherited value needs replace; repeating it as it is doesn't") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const same = {{"include", {"base.json"}}, {"description", {{"addressBits", kBaseAddressBits}}}};
    CHECK(load(folder.write("same.json", same)).text.empty());

    nlohmann::json const changed = {{"include", {"base.json"}}, {"description", {{"addressBits", kWideAddressBits}}}};
    Loaded const loaded = load(folder.write("changed.json", changed));
    CHECK(has(loaded.text, "top: error: 'description/addressBits' is inherited from"));
    CHECK(has(loaded.text, "base.json as 16; to change it, put it in \"replace\""));
}

// SPEC-MF-10
TEST_CASE("A value is written plainly or in replace, not both") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const both = {{"include", {"base.json"}},
                           {"cpuName", "X"},
                           {"replace", {{"cpuName", "X"}}}};
    CHECK(has(load(folder.write("both.json", both)).text,
              "'cpuName' is written both plainly and in \"replace\"; give it once"));
}

// SPEC-MF-10
TEST_CASE("null in replace removes an inherited key; replacing what isn't inherited is an error") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const removed = {{"include", {"base.json"}}, {"replace", {{"instructions", {{"CALL", nullptr}}}}}};
    Loaded const loaded = load(folder.write("removed.json", removed));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("CALL").empty());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("RET").size() == 1);

    nlohmann::json const missing = {{"include", {"base.json"}}, {"replace", {{"instructions", {{"JMP", nullptr}}}}}};
    CHECK(has(load(folder.write("missing.json", missing)).text,
              "'instructions/JMP' isn't inherited, so there's nothing to remove"));
    nlohmann::json const added = {{"include", {"base.json"}}, {"replace", {{"description", {{"relOffset", "after"}}}}}};
    CHECK(has(load(folder.write("added.json", added)).text,
              "'description/relOffset' isn't inherited, so there's nothing to replace"));
}

// SPEC-MF-8, SPEC-MF-11
TEST_CASE("Two includes: disjoint keys merge, a shared file is read once, different values are an error") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json left = {{"include", {"base.json"}}};
    left["instructions"]["LEFT"] = elf32Cpu()["instructions"]["RET"];
    nlohmann::json right = {{"include", {"base.json"}}};
    right["instructions"]["RIGHT"] = elf32Cpu()["instructions"]["RET"];
    std::ignore = folder.write("left.json", left);
    std::ignore = folder.write("right.json", right);
    Loaded loaded = load(folder.write("both.json", {{"include", {"left.json", "right.json"}}}));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("LEFT").size() == 1);
    CHECK(cpuOf(loaded).cpu.isa().formsOf("RIGHT").size() == 1);
    CHECK(cpuOf(loaded).files.size() == 4); // both.json, left.json, base.json once, right.json

    right["replace"] = {{"description", {{"addressBits", kWideAddressBits}}}};
    std::ignore = folder.write("right.json", right);
    loaded = load(folder.write("both.json", {{"include", {"left.json", "right.json"}}}));
    CHECK(has(loaded.text, "top: error: 'description/addressBits' is 16 in"));
    CHECK(has(loaded.text, "but 32 in"));
    CHECK(has(loaded.text, "both included here; set it in \"replace\""));
}

// SPEC-MF-7, SPEC-MF-14
TEST_CASE("Includes are relative to the file naming them; problems name the included file") {
    Folder const folder;
    std::ignore = folder.write("lib/base.json", elf32Cpu());
    nlohmann::json const middle = {{"include", {"base.json"}}, {"description", {{"addressBits", kWideAddressBits}}}};
    std::ignore = folder.write("lib/middle.json", middle);
    Loaded const loaded = load(folder.write("top.json", {{"include", {"lib/middle.json"}}}));
    CHECK(has(loaded.text, "lib/middle.json: error: 'description/addressBits' is inherited from"));
    CHECK(has(loaded.text, "lib/base.json as 16"));
}

// SPEC-MF-8, SPEC-MF-13
TEST_CASE("An include cycle, a missing include and a fragment are reported") {
    Folder const folder;
    std::ignore = folder.write("a.json", {{"include", {"b.json"}}, {"cpuName", "A"}});
    std::ignore = folder.write("b.json", {{"include", {"a.json"}}});
    Loaded loaded = load(folder.write("a.json", {{"include", {"b.json"}}, {"cpuName", "A"}}));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, "include cycle: "));
    CHECK(has(loaded.text, "a.json -> "));

    loaded = load(folder.write("lost.json", {{"include", {"nowhere.json"}}, {"cpuName", "L"}}));
    CHECK(has(loaded.text, "nowhere.json: fatal error: file not found"));

    nlohmann::json fragment = elf32Cpu();
    fragment.erase("cpuName");
    loaded = load(folder.write("fragment.json", fragment));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, "no \"cpuName\", so this is a fragment"));
}

// SPEC-MF-94
TEST_CASE("schemaVersion: a file at version 2 loads; version 1, another kind and a later version are refused first") {
    Folder const folder;
    nlohmann::json current = elf32Cpu();
    current["kind"] = "machine";
    current["schemaVersion"] = 2;
    Loaded loaded = load(folder.write("top.json", current));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK_FALSE(cpuOf(loaded).json.contains("kind"));
    CHECK_FALSE(cpuOf(loaded).json.contains("schemaVersion"));

    nlohmann::json old = elf32Cpu();
    old["format"] = 1;
    old["someOldKey"] = true;
    loaded = load(folder.write("top.json", old));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, "top: fatal error: written in machine file version 1; ptasm "));
    CHECK(has(loaded.text, R"(reads "kind": "machine", "schemaVersion": 2: ptasm --tidy-machine FILE rewrites it)"));
    CHECK_FALSE(has(loaded.text, "someOldKey"));

    nlohmann::json later = elf32Cpu();
    later["schemaVersion"] = 3;
    later["someLaterKey"] = true;
    loaded = load(folder.write("top.json", later));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, "top: fatal error: written in machine file version 3; ptasm "));
    CHECK(has(loaded.text, " reads version 2 and earlier, so it needs a later ptasm"));
    CHECK_FALSE(has(loaded.text, "someLaterKey"));

    for (const nlohmann::json& bad : {nlohmann::json(1), nlohmann::json(-1), nlohmann::json(1.5), nlohmann::json("2")}) {
        nlohmann::json file = elf32Cpu();
        file["schemaVersion"] = bad;
        loaded = load(folder.write("top.json", file));
        CHECK_FALSE(loaded.cpu.has_value());
        CHECK(has(loaded.text, R"("schemaVersion" must be 2: the machine file version this ptasm reads)"));
    }

    nlohmann::json board = elf32Cpu();
    board["kind"] = "board";
    loaded = load(folder.write("top.json", board));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, R"("kind" is "board", but this is read as a machine file: "kind": "machine")"));

    // Each file says its own version: an included file's is checked at that file.
    std::ignore = folder.write("base.json", later);
    loaded = load(folder.write("top.json", {{"schemaVersion", 2}, {"include", {"base.json"}}}));
    CHECK_FALSE(loaded.cpu.has_value());
    CHECK(has(loaded.text, "base.json: fatal error: written in machine file version 3"));

    // Not a key of a model.
    nlohmann::json const inModel = {{"include", {"base.json"}}, {"models", {{"m", {{"schemaVersion", 2}}}}}, {"defaultModel", "m"}};
    std::ignore = folder.write("base.json", elf32Cpu());
    loaded = load(folder.write("top.json", inModel));
    CHECK(has(loaded.text, "schemaVersion"));
}

// SPEC-MF-94, SPEC-SYS-1, SPEC-BRD-1
TEST_CASE("schemaVersion: a version-1 system, board or catalogue is refused naming its renamed keys; tidyFile rewrites it") {
    nlohmann::ordered_json const system = nlohmann::ordered_json::parse(R"({
      "$schema": "./system_schema.json", "format": 1, "cpu": "OR1K",
      "registers": {
        "VR": { "space": "spr", "index": 0, "readOnly": true, "access": { "read": "supervisor" },
                "fields": { "VER": { "bits": [31, 24] }, "FO": { "bits": [15, 15], "readOnly": true, "fixed": 1 } } },
        "SR": { "readOnly": false }
      }
    })");
    std::optional<std::string> const problem = ptasm::versionProblem(nlohmann::json::parse(system.dump()),
                                                                     ptasm::FileKind::system);
    REQUIRE(problem.has_value());
    CHECK(has(problem.value_or(""), R"("cpu" is "machine", a field's "bits": [hi, lo] is "bits": width with "lsb": lo)"));
    CHECK(has(problem.value_or(""), "ptasm --tidy-system FILE rewrites it"));
    // Without "format", the old key alone says it.
    nlohmann::json noFormat = nlohmann::json::parse(system.dump());
    noFormat.erase("format");
    CHECK(ptasm::versionProblem(noFormat, ptasm::FileKind::system).has_value());

    nlohmann::ordered_json const upgraded = ptasm::upgraded(system, ptasm::FileKind::system);
    CHECK(upgraded.dump() ==
          nlohmann::ordered_json::parse(R"({
      "$schema": "./system_schema.json", "kind": "system", "schemaVersion": 2, "machine": "OR1K",
      "registers": {
        "VR": { "space": "spr", "index": 0, "access": "r", "privilege": { "read": "supervisor" },
                "fields": { "VER": { "bits": 8, "lsb": 24 }, "FO": { "bits": 1, "lsb": 15, "access": "r", "fixed": 1 } } },
        "SR": {}
      }
    })").dump());
    CHECK(ptasm::upgraded(upgraded, ptasm::FileKind::system) == upgraded);
    CHECK_FALSE(ptasm::versionProblem(nlohmann::json::parse(upgraded.dump()), ptasm::FileKind::system).has_value());

    nlohmann::ordered_json const board = nlohmann::ordered_json::parse(R"({
      "format": 1, "processor": "RV32I",
      "devices": { "uart0": { "type": "ns16550a", "irq": { "to": "plic", "line": 10 }, "props": { "clockHz": 1 } } }
    })");
    CHECK(ptasm::upgraded(board, ptasm::FileKind::board).dump() ==
          nlohmann::ordered_json::parse(R"({
      "kind": "board", "schemaVersion": 2, "machine": "RV32I",
      "devices": { "uart0": { "type": "ns16550a", "interrupts": { "to": "plic", "line": 10 }, "properties": { "clockHz": 1 } } }
    })").dump());
    CHECK(has(ptasm::versionProblem(nlohmann::json::parse(board.dump()), ptasm::FileKind::board).value_or(""),
              R"("processor" is "machine", and a device's "irq" is "interrupts" and its "props" "properties")"));

    nlohmann::ordered_json const catalogue = nlohmann::ordered_json::parse(R"({
      "format": 1, "devices": { "uart": { "compatible": "ns16550a", "props": { "clockHz": 1 } } }
    })");
    std::string error;
    std::optional<std::string> const tidy = ptasm::tidyFile(catalogue.dump(), ptasm::FileKind::board, error);
    REQUIRE(tidy.has_value());
    CHECK(has(tidy.value_or(""), R"("kind": "devices",)"));
    CHECK(has(tidy.value_or(""), R"("properties": { "clockHz": 1 })"));
    CHECK_FALSE(ptasm::tidyFile(catalogue.dump(), ptasm::FileKind::system, error).has_value());
    CHECK(error == "this is a device catalogue: --tidy-board rewrites it");
    CHECK_FALSE(ptasm::tidyFile(system.dump(), ptasm::FileKind::board, error).has_value());
    CHECK(error == "this is a system file: --tidy-system rewrites it");
    CHECK_FALSE(ptasm::tidyFile("{ not json", ptasm::FileKind::system, error).has_value());
    CHECK(has(error, "not JSON: "));
}

// SPEC-MF-7
TEST_CASE("include and replace have to be a list and an object") {
    Folder const folder;
    CHECK(has(load(folder.write("x.json", {{"include", "base.json"}, {"cpuName", "X"}})).text,
              "\"include\" must be a list of file paths"));
    CHECK(has(load(folder.write("y.json", {{"replace", 1}, {"cpuName", "Y"}})).text,
              "\"replace\" must be an object, shaped like the file"));
}

// SPEC-MF-12, SPEC-MF-13
TEST_CASE("--list-machines lists a superset by its replaced cpuName, and no fragment") {
    Folder const folder;
    std::string const base = folder.write("base.json", elf32Cpu());
    std::ignore = folder.write("plus.json", {{"include", {"base.json"}}, {"replace", {{"cpuName", "ELF32-PLUS"}}}});
    nlohmann::json const fragment = {{"instructions", nlohmann::json::object()}};
    std::ignore = folder.write("part.json", fragment);
    std::string const where = std::filesystem::path(base).parent_path().string();
    REQUIRE(setenv("PTASM_MACHINES", where.c_str(), 1) == 0);
    std::ostringstream out;
    listMachines(out);
    REQUIRE(unsetenv("PTASM_MACHINES") == 0);
    std::string const text = out.str();
    CHECK(has(text, "ELF32-PLUS"));
    CHECK(has(text, "  base"));
    CHECK_FALSE(has(text, "  part"));
}

// SPEC-MF-14
TEST_CASE("A problem in a value an included file wrote is reported at that file") {
    Folder const folder;
    nlohmann::json base = elf32Cpu();
    base["fields"]["dst"]["build"] = "nonsense";
    base["description"]["byteOrder"] = "sideways";
    std::ignore = folder.write("lib/base.json", base);
    nlohmann::json const top = {{"include", {"lib/base.json"}}, {"replace", {{"cpuName", "TOP"}}}};
    Loaded const loaded = load(folder.write("top.json", top));
    CHECK(has(loaded.text, "lib/base.json: error: field 'dst'"));
    CHECK(has(loaded.text, "lib/base.json: error: "));
    CHECK_FALSE(has(loaded.text, "top: error: field 'dst'"));

    // The same problem in the -m file itself is reported there, as before.
    Loaded const alone = load(folder.write("alone.json", base));
    CHECK(has(alone.text, "top: error: field 'dst'"));
}

namespace {

// elf32Cpu's RET, as a new instruction's definition.
nlohmann::json anInstruction() { return elf32Cpu()["instructions"]["RET"]; }

// A file including base.json, with `models` and its "defaultModel".
nlohmann::json withModels(const nlohmann::json& models, const std::string& defaultModel) {
    return {{"include", {"base.json"}}, {"models", models}, {"defaultModel", defaultModel}};
}

Loaded loadModel(const std::string& path, const std::string& model) {
    std::ostringstream text;
    std::optional<LoadedCpu> cpu;
    {
        Diagnostics diagnostics(text);
        diagnostics.setConfigName("top");
        cpu = loadCpuFile(path, diagnostics, model);
        diagnostics.flush();
    }
    return {.cpu = std::move(cpu), .text = text.str()};
}

} // namespace

// SPEC-MF-15, SPEC-MF-16
TEST_CASE("Models: the default model is applied after its bases; the cpuName means the globals alone") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const models = {{"m", {{"instructions", {{"MUL", anInstruction()}}}}},
                                   {"x", {{"instructions", {{"XTRA", anInstruction()}}}}},
                                   {"chip", {{"base", {"m", "x"}}, {"instructions", {{"ONLY", anInstruction()}}}}}};
    Loaded loaded = load(folder.write("top.json", withModels(models, "chip")));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).model == "chip");
    CHECK(cpuOf(loaded).models == std::vector<std::string>{"chip", "m", "x"});
    for (const char* mnemonic : {"MUL", "XTRA", "ONLY", "MOV"}) {
        CHECK(cpuOf(loaded).cpu.isa().formsOf(mnemonic).size() >= 1);
    }
    CHECK_FALSE(cpuOf(loaded).json.contains("models"));
    REQUIRE(cpuOf(loaded).history.contains("MUL"));
    CHECK(cpuOf(loaded).history.at("MUL").front().model == "m");

    loaded = load(folder.write("top.json", withModels(models, "ELF32")));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).model.empty());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("MUL").empty());

    loaded = loadModel(folder.write("top.json", withModels(models, "ELF32")), "x");
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("XTRA").size() == 1);
    CHECK(cpuOf(loaded).cpu.isa().formsOf("MUL").empty());
}

// SPEC-MF-32
TEST_CASE("elf.flags: a flag naming a model is set when that model is applied, as a base or itself") {
    Folder const folder;
    constexpr uint64_t kAlways = 0x10;
    nlohmann::json base = elf32Cpu();
    base["elf"]["flags"] = {{"EF_C", {{"value", 1}, {"model", "c"}}},
                            {"EF_M", {{"value", 4}, {"model", "m"}}},
                            {"EF_ALWAYS", {{"value", kAlways}}}};
    std::ignore = folder.write("base.json", base);
    nlohmann::json const models = {{"c", nlohmann::json::object()},
                                   {"m", nlohmann::json::object()},
                                   {"chip", {{"base", {"c"}}}}};
    std::string const top = folder.write("top.json", withModels(models, "chip"));
    auto const flagsOf = [](const Loaded& loaded) {
        return loaded.cpu && loaded.cpu->machine.elf ? loaded.cpu->machine.elf->eFlags : ~uint64_t{0};
    };
    Loaded loaded = load(top);
    CHECK(loaded.text.empty());
    CHECK(flagsOf(loaded) == (kAlways | 1));
    CHECK(flagsOf(loadModel(top, "m")) == (kAlways | 4));
    CHECK(flagsOf(loadModel(top, "ELF32")) == kAlways);

    base["elf"]["flags"]["EF_X"] = {{"value", 2}, {"model", "nosuch"}};
    std::ignore = folder.write("base.json", base);
    loaded = load(top);
    CHECK(has(loaded.text, "elf.flags: 'EF_X' names model 'nosuch', which isn't one of the file's models"));
}

// SPEC-MF-6, SPEC-MF-16
TEST_CASE("Models: a defaultModel is required, and must name a model or the cpuName") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const models = {{"m", {{"instructions", {{"MUL", anInstruction()}}}}}};
    nlohmann::json none = withModels(models, "m");
    none.erase("defaultModel");
    CHECK(has(load(folder.write("none.json", none)).text, "a file with models needs a \"defaultModel\""));
    CHECK(has(load(folder.write("bad.json", withModels(models, "zz"))).text,
              "model 'zz' is neither one of the file's models nor its cpuName"));
    CHECK(has(loadModel(folder.write("good.json", withModels(models, "m")), "zz").text,
              "--model zz: not one of the file's models (m) nor its cpuName 'ELF32'"));
}

// SPEC-MF-15, SPEC-MF-16, SPEC-MF-19
TEST_CASE("Models: bases must exist and not loop; a model holds only the instruction set") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const looped = {{"a", {{"base", {"b"}}}}, {"b", {{"base", {"a"}}}}};
    CHECK(has(load(folder.write("loop.json", withModels(looped, "a"))).text, "its \"base\" leads back to it"));
    nlohmann::json const lost = {{"a", {{"base", {"nowhere"}}}}};
    CHECK(has(load(folder.write("lost.json", withModels(lost, "a"))).text,
              "model 'a': base \"nowhere\" isn't one of the file's models"));
    nlohmann::json const wide = {{"a", {{"description", {{"addressBits", kWideAddressBits}}}}}};
    CHECK(has(load(folder.write("wide.json", withModels(wide, "a"))).text,
              "model 'a': \"description\" belongs to the file, not to a model"));
}

// SPEC-MF-16
TEST_CASE("Models: changing the globals needs the model's own replace; two bases may not disagree") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    nlohmann::json const plain = {{"a", {{"instructions", {{"RET", anInstruction()}}}}},
                                  {"b", {{"replace", {{"instructions", {{"CALL", nullptr}}}}}}}};
    Loaded const loaded = load(folder.write("plain.json", withModels(plain, "b")));
    CHECK(loaded.text.empty()); // RET repeated as it is; CALL removed by b's replace
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("CALL").empty());

    nlohmann::json other = anInstruction();
    other["forms"][""]["size"] = 4;
    nlohmann::json const clash = {{"a", {{"instructions", {{"NEW", anInstruction()}}}}},
                                  {"b", {{"instructions", {{"NEW", other}}}}},
                                  {"ab", {{"base", {"a", "b"}}}}};
    CHECK(has(load(folder.write("clash.json", withModels(clash, "ab"))).text, "model 'b': 'instructions/NEW/forms//size' is inherited from"));
}

// SPEC-MF-18
TEST_CASE("Models: a file including another can add to an inherited model, and is credited with it") {
    Folder const folder;
    std::ignore = folder.write("base.json", elf32Cpu());
    std::ignore = folder.write("middle.json", withModels({{"m", {{"instructions", {{"MUL", anInstruction()}}}}}}, "m"));
    nlohmann::json const top = {{"include", {"middle.json"}},
                                {"models", {{"m", {{"instructions", {{"MULH", anInstruction()}}}}}}},
                                {"defaultModel", "m"}};
    Loaded const loaded = load(folder.write("top.json", top));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    REQUIRE(cpuOf(loaded).history.contains("MULH"));
    CHECK(cpuOf(loaded).history.at("MULH").front().file.ends_with("top.json"));
    CHECK(cpuOf(loaded).history.at("MUL").front().file.ends_with("middle.json"));
}

// SPEC-MF-74
TEST_CASE("Grammar: an operand pattern's standard spelling") {
    std::string error;
    auto const tidy = [&](const char* text) { return ptasm::canonicalPattern(text, error).value_or("(none)"); };
    CHECK(tidy("") == "");
    CHECK(tidy("reg,imm") == "reg, imm");
    CHECK(tidy("reg ,  [ reg+imm ]") == "reg, [reg + imm]");
    CHECK(tidy("[[pc+local | reloc]]") == "[[pc + local|reloc]]");
    CHECK(tidy("[reg+reg*imm+imm]") == "[reg + reg * imm + imm]");
    CHECK(tidy("reg, % hi ( local )") == "reg, %hi(local)");
    CHECK(tidy("reg, [reg + lo(imm|local|reloc)]") == "reg, [reg + lo(imm|local|reloc)]");
    CHECK(tidy("rd : reg, imm : any") == "rd:reg, imm:any");
    // Names and parts among one word's choices (plan 0.2:E2.A5), in their order.
    CHECK(tidy("t:imm | local|@plt( local|reloc )") == "t:imm|local|@plt(local|reloc)");
    CHECK(tidy("t:%hi(imm)|reloc|@plt(reloc)") == "t:%hi(imm)|reloc|@plt(reloc)");
    CHECK_FALSE(ptasm::canonicalPattern("t:%hi(@plt(reloc))", error).has_value()); // a part in a part
    CHECK_FALSE(ptasm::canonicalPattern("reg, [reg + imm", error).has_value());
    CHECK(error.starts_with("at column "));
    CHECK_FALSE(ptasm::canonicalPattern("reg, - imm", error).has_value());
}

// SPEC-SEM-6
TEST_CASE("Grammar: every language accepts its examples and rejects bad syntax") {
    using ptasm::MachineLanguage;
    std::string error;
    for (const char* text : {"set(rD, add(rA, rB)); set(CY, uaddo(rA, rB)); set(OV, saddo(rA, rB))",
                             "if(F, set(PC, n26))", "set(rd, select(zero(rs2), -1, udiv(rs1, rs2)))",
                             "set(rD, {op}(rA, rB)); set(CY, {cy}(rA, rB))", "set(rd, load.u32(ea(2)))",
                             "set(t0, rotr.17(x, 3)); set(rd, pc.next);", ""}) {
        CHECK_MESSAGE(ptasm::checkMachineString(MachineLanguage::semantics, text, error), text, " ", error);
    }
    CHECK(ptasm::checkMachineString(MachineLanguage::condition, "fits(imm, 12)", error));
    CHECK(ptasm::checkMachineString(MachineLanguage::expansion, "LUI rd, %hi(imm); ADDI rd, rd, %lo(imm)", error));
    CHECK(ptasm::checkMachineString(MachineLanguage::expansion, "SW rs2, [rs1 + -4]; C.LI rd, imm", error));
    CHECK_FALSE(ptasm::checkMachineString(MachineLanguage::semantics, "rD = add(rA, rB)", error));
    CHECK_FALSE(ptasm::checkMachineString(MachineLanguage::condition, "fits(imm, 12", error));
    CHECK_FALSE(ptasm::checkMachineString(MachineLanguage::expansion, "ADDI rd,", error));
}

TEST_CASE("An expansion parses into its instructions, operands and values") {
    std::string error;
    std::optional<std::vector<ptasm::ExpansionLine>> const lines =
        ptasm::parseExpansion("LUI rd, %HI(value); SW rs2, [rs1 - 4]; C.LI rd, -1", error);
    REQUIRE_MESSAGE(lines.has_value(), error);
    if (!lines.has_value()) {
        return;
    }
    const std::vector<ptasm::ExpansionLine>& read = *lines;
    REQUIRE(read.size() == 3);
    CHECK(read[0].mnemonic == "LUI");
    CHECK(read[0].text == "LUI rd, %HI(value)");
    CHECK(read[0].operands[1].values[0].part == "%hi");
    CHECK(read[0].operands[1].values[0].name == "value");
    const ptasm::ExpansionOperand& memory = read[1].operands[1];
    CHECK(memory.depth == 1);
    REQUIRE(memory.values.size() == 2);
    CHECK(memory.values[1].number == 4);
    CHECK(memory.values[1].negated);
    CHECK(read[2].mnemonic == "C.LI");
    CHECK(read[2].operands[1].values[0].number == -1);
    CHECK_FALSE(ptasm::parseExpansion("LUI rd, %hi(%lo(v))", error).has_value());
    CHECK(error.find("an address part inside another") != std::string::npos);
}

// SPEC-MF-74, SPEC-DIAG-9
TEST_CASE("An untidily spelled pattern is a warning, read in the standard spelling; the file is left as it is") {
    Folder const folder;
    nlohmann::json cpu = elf32Cpu();
    nlohmann::json const forms = cpu["instructions"]["MOV"]["forms"];
    cpu["instructions"]["MOV"]["forms"] = nlohmann::json::object();
    for (const auto& [key, value] : forms.items()) {
        std::string messy = key;
        std::erase(messy, ' '); // "reg,imm"
        cpu["instructions"]["MOV"]["forms"][messy] = value;
    }
    std::string const path = folder.write("messy.json", cpu);
    std::string const before = [&] { std::ifstream file(path); return std::string(std::istreambuf_iterator<char>(file), {}); }();
    Loaded const loaded = load(path);
    CHECK(has(loaded.text, "top: warning: instruction 'MOV': 'reg,imm' is spelled untidily; read as 'reg, imm'"));
    CHECK_FALSE(has(loaded.text, "error"));
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("MOV") ==
          cpuOf(load(folder.write("tidy.json", elf32Cpu()))).cpu.isa().formsOf("MOV"));
    std::string const after = [&] { std::ifstream file(path); return std::string(std::istreambuf_iterator<char>(file), {}); }();
    CHECK(before == after);
}

// SPEC-CLI-17
TEST_CASE("--tidy-machine: the untidy file's warnings are gone, and it loads as before") {
    Folder const folder;
    nlohmann::json cpu = elf32Cpu();
    nlohmann::json const forms = cpu["instructions"]["MOV"]["forms"];
    cpu["instructions"]["MOV"]["forms"] = nlohmann::json::object();
    for (const auto& [key, value] : forms.items()) {
        std::string messy = key;
        std::erase(messy, ' ');
        cpu["instructions"]["MOV"]["forms"][messy] = value;
    }
    std::string error;
    std::string const tidy = tidyMachine(cpu.dump(), error).value_or("");
    REQUIRE_FALSE(tidy.empty());
    Loaded const loaded = load(folder.write("tidied.json", nlohmann::json::parse(tidy)));
    CHECK_FALSE(has(loaded.text, "untidily"));
    REQUIRE(loaded.cpu.has_value());
    CHECK(cpuOf(loaded).cpu.isa().formsOf("MOV") ==
          cpuOf(load(folder.write("tidy.json", elf32Cpu()))).cpu.isa().formsOf("MOV"));
}

// SPEC-CLI-17
TEST_CASE("--tidy-machine: every pattern's spelling, at each level; keys in order; one line when it fits") {
    std::string const messy = R"({"cpuName": "X", "modes": {"[reg+imm]": {}},
        "operandSets": {"src": ["reg", "[reg+imm]"]},
        "modeSets": {"alu": {"patterns": {"reg,src": {}}}},
        "instructions": {"ADD": {"forms": {"reg,reg": {"size": 4}}, "only": ["reg,imm"]},
                         "MV": {"operands": "rd : reg , rs:reg", "becomes": "ADD rd, rs"}},
        "replace": {"instructions": {"SUB": {"remove": ["reg,reg"]}}},
        "models": {"m": {"instructions": {"MUL": {"forms": {"reg,reg": {}}}}}},
        "notAPattern": "a,b",
        "long": [")" + std::string(100, 'x') + R"("]})";
    std::string error;
    std::string const tidy = tidyMachine(messy, error).value_or("");
    CHECK(tidy == R"({
  "cpuName": "X",
  "modes": { "[reg + imm]": {} },
  "operandSets": { "src": ["reg", "[reg + imm]"] },
  "modeSets": { "alu": { "patterns": { "reg, src": {} } } },
  "instructions": {
    "ADD": { "forms": { "reg, reg": { "size": 4 } }, "only": ["reg, imm"] },
    "MV": { "operands": "rd:reg, rs:reg", "becomes": "ADD rd, rs" }
  },
  "replace": { "instructions": { "SUB": { "remove": ["reg, reg"] } } },
  "models": { "m": { "instructions": { "MUL": { "forms": { "reg, reg": {} } } } } },
  "notAPattern": "a,b",
  "long": [
    ")" + std::string(100, 'x') + R"("
  ]
}
)");
    CHECK_FALSE(tidyMachine("{ not json", error).has_value());
    CHECK_FALSE(error.empty());
}

// SPEC-CLI-17
TEST_CASE("--tidy-machine: every shipped machine file is tidy already, so only its layout changes") {
    for (const auto& entry : std::filesystem::directory_iterator(std::string(PTASM_SOURCE_DIR) + "/machines")) {
        if (entry.path().extension() != ".json") {
            continue; // a CPU's start-up template, beside its machine file
        }
        CAPTURE(entry.path().string());
        std::ifstream file(entry.path());
        std::string const text{std::istreambuf_iterator<char>(file), {}};
        std::string error;
        std::string const tidy = tidyMachine(text, error).value_or("");
        REQUIRE_FALSE(tidy.empty());
        CHECK(nlohmann::json::parse(tidy) == nlohmann::json::parse(text));
        CHECK(tidyMachine(tidy, error) == tidy);
    }
}

// SPEC-MF-75
TEST_CASE("A pattern that doesn't parse is an error naming it") {
    Folder const folder;
    nlohmann::json cpu = elf32Cpu();
    cpu["instructions"]["MOV"]["forms"]["reg, [reg"] = cpu["instructions"]["RET"]["forms"][""];
    CHECK(has(load(folder.write("broken.json", cpu)).text,
              "top: error: instruction 'MOV': 'reg, [reg' isn't an operand pattern (at column "));
}

namespace {

// elf32Cpu with a register list, and what loading it reports.
nlohmann::json withRegisters(const nlohmann::json& registers) {
    nlohmann::json cpu = elf32Cpu();
    cpu["registers"] = registers;
    return cpu;
}

std::vector<std::string> registerProblems(const nlohmann::json& registers) {
    return loadProblems(withRegisters(registers));
}

bool anyHas(const std::vector<std::string>& problems, const std::string& part) {
    return std::ranges::any_of(problems, [&](const std::string& problem) { return has(problem, part); });
}

} // namespace

// SPEC-MF-38, SPEC-MF-39, SPEC-MF-40, SPEC-MF-41, SPEC-MF-43, SPEC-MF-44, SPEC-MF-47
TEST_CASE("Registers: the short and long forms, aliases and parts load; -I shows them by family") {
    nlohmann::json const registers = {{"BX", 3},
                                      {"AX", {{"number", 0}, {"bits", 16}}},
                                      {"AL", {{"number", 0}, {"bits", 8}, {"parent", "AX"}, {"lsb", 0}, {"writes", "merge"}}},
                                      {"AH", {{"number", 4}, {"bits", 8}, {"parent", "AX"}, {"lsb", 8}, {"writes", "merge"}}},
                                      {"ACC", {{"alias", "AX"}}},
                                      {"IP", {{"role", "pc"}}},
                                      {"SR", {{"space", "status"}, {"index", 1}, {"role", "flags"}}}};
    nlohmann::json cpu = withRegisters(registers);
    constexpr int kStatusBits = 8;
    cpu["spaces"] = {{"status", {{"bits", kStatusBits}}}};
    CHECK(loadProblems(cpu).empty());
    LoadedCpu const loaded = loadQuietly(cpu);
    auto const named = [&](const std::string& name) {
        return *std::ranges::find_if(loaded.machine.registers, [&](const Register& entry) { return entry.name == name; });
    };
    CHECK(named("ACC").number == 0);
    CHECK(named("ACC").bits == 16);
    CHECK(named("AH").writes == Writes::merge);
    std::ostringstream const out;
    std::streambuf* const saved = std::cout.rdbuf(out.rdbuf());
    printCpu(loaded.cpu, loaded.machine);
    std::cout.rdbuf(saved);
    CHECK(has(out.str(), "Registers: PC(IP), R0(ACC, AH, AL, AX), R1(), R2(), R3(BX), R4(), "));
    CHECK(has(out.str(), "\nSpace status: 0x1(SR)\n"));
}

// SPEC-MF-21, SPEC-MF-37
TEST_CASE("Registers: every entry's problems are reported") {
    CHECK(anyHas(registerProblems({{"9X", 1}}), "a register's name is a letter, then letters, digits and '_'"));
    CHECK(anyHas(registerProblems({{"R3", 4}}), "R<n> already names general register n on every CPU"));
    CHECK(registerProblems({{"r3", {{"number", 3}, {"const", 0}}}}).empty()); // describes register 3 itself
    CHECK(anyHas(registerProblems({{"PC", 0}}), "\"PC\" is the program counter on every CPU"));
    CHECK(anyHas(registerProblems({{"BIG", 99}}), "number 99 isn't below regCount (16)"));
    CHECK(anyHas(registerProblems({{"X", {{"number", 1}, {"colour", "red"}}}}), "unknown key \"colour\""));
    CHECK(anyHas(registerProblems({{"X", {{"number", 1}, {"space", "spr"}}}}), "a register in a \"space\" has an \"index\""));
    CHECK(anyHas(registerProblems({{"X", {{"bits", 8}}}}), "needs a \"number\", or a \"space\" and \"index\""));
    CHECK(anyHas(registerProblems({{"X", {{"number", 1}, {"parent", "Y"}}}}), "\"parent\" and \"writes\" go together"));
    CHECK(anyHas(registerProblems({{"X", {{"number", 1}, {"parent", "Y"}, {"writes", "merge"}}}}),
                 "its parent 'Y' isn't a register"));
    CHECK(anyHas(registerProblems({{"W", {{"number", 1}, {"bits", 16}}},
                                   {"X", {{"number", 1}, {"bits", 8}, {"parent", "W"}, {"lsb", 12}, {"writes", "merge"}}}}),
                 "bits 12 to 19 don't fit in W"));
    CHECK(anyHas(registerProblems({{"X", {{"alias", "NONE"}}}}), "its alias 'NONE' isn't a register"));
    CHECK(anyHas(registerProblems({{"ax", 1}, {"AX", 1}}), "named twice (names are case-insensitive)"));
    nlohmann::json wide = elf32Cpu();
    wide["description"]["regBits"] = 0;
    CHECK(anyHas(loadProblems(wide), "\"regBits\" must be between 1 and 64"));
}

// SPEC-MF-96
TEST_CASE("Register spaces are declared (plan 0.3:E1.T1): a typo can't make a new one") {
    auto const problemsWith = [](const nlohmann::json& spaces, const nlohmann::json& registers) {
        nlohmann::json cpu = withRegisters(registers);
        cpu["spaces"] = spaces;
        return loadProblems(cpu);
    };
    constexpr int kSprBits = 16;
    nlohmann::json const status = {{"SR", {{"space", "spr"}, {"index", 17}}}};
    CHECK(problemsWith({{"spr", {{"bits", kSprBits}}}}, status).empty());
    CHECK(anyHas(registerProblems(status), R"(register 'SR': its space "spr" isn't declared in "spaces")"));
    CHECK(anyHas(problemsWith({{"sprs", {{"bits", kSprBits}}}}, status), R"(its space "spr" isn't declared in "spaces")"));
    CHECK(anyHas(problemsWith({{"spr", {{"bits", 4}}}}, status), "index 17 doesn't fit the 4 bits of space \"spr\""));
    CHECK(anyHas(problemsWith({{"spr", {{"bits", 0}}}}, status), R"(space "spr": "bits" must be between 1 and 64)"));
    CHECK(anyHas(problemsWith({{"spr", nlohmann::json::object()}}, status), R"(space "spr": "bits" must be between 1 and 64)"));
    CHECK(anyHas(problemsWith({{"spr", {{"bits", kSprBits}, {"colour", 1}}}}, status), "unknown key \"colour\""));
    CHECK(anyHas(problemsWith({{"9x", {{"bits", kSprBits}}}}, status), R"(space "9x": a space's name is a letter, then letters, digits and '_')"));
    nlohmann::json cpu = withRegisters(status);
    cpu["spaces"] = {{"spr", {{"bits", kSprBits}}}};
    LoadedCpu const loaded = loadQuietly(cpu);
    CHECK(loaded.machine.spaces.at("spr").bits == kSprBits);
}

// SPEC-MF-98
TEST_CASE("debug.gdb (plan 0.3:E18.T18): GDB's registers in its order, each checked") {
    LoadedCpu const or1k = loadQuietly(readJson(std::string(PTASM_SOURCE_DIR) + "/machines/OR1K.json"));
    REQUIRE(or1k.machine.gdb.has_value());
    DebugInfo const debug = or1k.machine.gdb.value_or(DebugInfo{});
    constexpr size_t kOr1kGdbRegisters = 35;
    constexpr size_t kNpc = 33;
    CHECK(debug.feature == "org.gnu.gdb.or1k.group0");
    CHECK(debug.architecture == "or1k");
    CHECK(debug.registers.size() == kOr1kGdbRegisters);
    CHECK(debug.registers.at(kNpc).name == "npc");
    CHECK(debug.registers.at(kNpc).reg == "PC");
    CHECK(debug.registers.at(0).reg == "r0");

    auto const problemsWith = [](const nlohmann::json& debug) {
        nlohmann::json cpu = withRegisters({{"BX", 3}});
        cpu["debug"] = debug;
        return loadProblems(cpu);
    };
    auto const gdb = [](const nlohmann::json& registers) {
        return nlohmann::json{{"gdb", {{"feature", "org.example.cpu"}, {"registers", registers}}}};
    };
    CHECK(problemsWith(gdb({"r0", "R15", "bx", "pc", {{"name", "npc"}, {"register", "PC"}}})).empty());
    CHECK(anyHas(problemsWith(nlohmann::json::array()), R"("debug" must be an object holding "gdb")"));
    CHECK(anyHas(problemsWith({{"gdb", gdb({"r0"})["gdb"]}, {"lldb", 1}}), R"("debug" must be an object holding "gdb")"));
    CHECK(anyHas(problemsWith({{"gdb", {{"registers", {"r0"}}}}}), R"("gdb" must be {"feature": )"));
    CHECK(anyHas(problemsWith(gdb(nlohmann::json::array())), R"("gdb" must be {"feature": )"));
    nlohmann::json named = gdb({"r0"});
    named["gdb"]["architecture"] = "example";
    CHECK(problemsWith(named).empty());
    named["gdb"]["architecture"] = "";
    CHECK(anyHas(problemsWith(named), R"(and optionally "architecture", GDB's name for the CPU)"));
    CHECK(anyHas(problemsWith(gdb({"q9"})), R"("gdb": "q9" isn't a register of the list, a general register or "pc")"));
    CHECK(anyHas(problemsWith(gdb({"r16"})), R"("gdb": "r16" isn't a register of the list)"));
    CHECK(anyHas(problemsWith(gdb({{{"name", "npc"}}})), R"("gdb": each register is a name, or {"name": )"));
    CHECK(anyHas(problemsWith(gdb({"r0", {{"name", "r0"}, {"register", "R1"}}})), R"("gdb": "r0" is listed twice)"));
    // A register the machine file doesn't know is left to the system file.
    CHECK(problemsWith(gdb({{{"name", "ppc"}, {"register", "PPC"}}})).empty());
}

// SPEC-MF-47
TEST_CASE("Registers: a superset adds, replaces and removes registers; --origins history records it") {
    Folder const folder;
    nlohmann::json const base = withRegisters({{"EAX", 0}, {"EIP", {{"role", "pc"}}}});
    std::ignore = folder.write("base.json", base);
    nlohmann::json const top = {
        {"include", {"base.json"}},
        {"replace", {{"registers", {{"EAX", {{"number", 0}, {"bits", 32}, {"parent", "RAX"}, {"lsb", 0},
                                              {"writes", "zeroExtend"}}},
                                    {"EIP", nullptr}}}}},
        {"registers", {{"RAX", {{"number", 0}, {"bits", 64}}}, {"RIP", {{"role", "pc"}}}}}};
    Loaded const loaded = load(folder.write("top.json", top));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    const std::vector<Register>& registers = cpuOf(loaded).machine.registers;
    CHECK(std::ranges::none_of(registers, [](const Register& entry) { return entry.name == "EIP"; }));
    CHECK(std::ranges::any_of(registers, [](const Register& entry) {
        return entry.name == "EAX" && entry.writes == Writes::zeroExtend && entry.parent == "RAX";
    }));
    REQUIRE(cpuOf(loaded).registerHistory.contains("EIP"));
    CHECK(cpuOf(loaded).registerHistory.at("EIP").back().action == "removed");
    CHECK(cpuOf(loaded).registerHistory.at("EAX").back().action == "changed");
}

// SPEC-MF-47
TEST_CASE("Registers: a model may add registers, not change them") {
    Folder const folder;
    nlohmann::json base = withRegisters({{"EAX", 0}});
    base["spaces"] = {{"fp", {{"bits", 4}}}};
    std::ignore = folder.write("base.json", base);
    nlohmann::json const adds = withModels({{"fpu", {{"registers", {{"F0", {{"space", "fp"}, {"index", 0}}}}}}}}, "fpu");
    Loaded const loaded = load(folder.write("adds.json", adds));
    CHECK(loaded.text.empty());
    REQUIRE(loaded.cpu.has_value());
    CHECK(std::ranges::any_of(cpuOf(loaded).machine.registers, [](const Register& entry) { return entry.name == "F0"; }));
    nlohmann::json const changes = withModels({{"m", {{"replace", {{"registers", {{"EAX", 1}}}}}}}}, "m");
    CHECK(has(load(folder.write("changes.json", changes)).text, "a model may add registers, not change them"));
}


namespace {

// OR1K's machine file, loaded once.
const LoadedCpu& or1kCpu() {
    static const LoadedCpu kCpu = loadQuietly(readJson(std::string(PTASM_SOURCE_DIR) + "/machines/OR1K.json"));
    return kCpu;
}

nlohmann::json or1kSystem() { return readJson(std::string(PTASM_SOURCE_DIR) + "/machines/OR1K.system.json"); }

// What loading a system file against OR1K's machine file reports.
std::vector<std::string> systemProblems(const nlohmann::json& json, const std::string& name = "OR1K") {
    Problems found;
    std::ignore = ptasm::loadSystem(json, or1kCpu(), name, found);
    std::vector<std::string> messages;
    for (const Problem& problem : found) {
        messages.push_back(problem.message);
    }
    return messages;
}

// RV32I's machine file, loaded once.
const LoadedCpu& rv32iCpu() {
    static const LoadedCpu kCpu = [] {
        std::string const path = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
        LoadedCpu cpu = loadQuietly(readJson(path));
        // readJson applies the models and drops them; the system file's "models" names them.
        std::ifstream file(path);
        nlohmann::json const raw = nlohmann::json::parse(file);
        for (const auto& model : raw.at("models").items()) {
            cpu.models.push_back(model.key());
        }
        return cpu;
    }();
    return kCpu;
}

nlohmann::json rv32iSystem() { return readJson(std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.system.json"); }

std::vector<std::string> rv32iSystemProblems(const nlohmann::json& json) {
    Problems found;
    std::ignore = ptasm::loadSystem(json, rv32iCpu(), "RV32I", found);
    std::vector<std::string> messages;
    for (const Problem& problem : found) {
        messages.push_back(problem.message);
    }
    return messages;
}

} // namespace

// SPEC-SYS-1, SPEC-SYS-2, SPEC-SYS-3, SPEC-SYS-4, SPEC-SYS-5, SPEC-SYS-6, SPEC-SYS-7
TEST_CASE("The system file (plan 0.3:E1.T1): OR1K's loads, every name checked against its machine file") {
    nlohmann::json const json = or1kSystem();
    CHECK(systemProblems(json).empty());
    Problems none;
    ptasm::System const system = ptasm::loadSystem(json, or1kCpu(), "OR1K", none);
    constexpr uint64_t kSyscallVector = 0xC00;
    constexpr int64_t kResetPc = 0x100;
    constexpr int64_t kResetSr = 0x8001;
    CHECK(system.exceptions.at("syscall").vector == kSyscallVector);
    CHECK(system.exceptions.at("syscall").pc == "next");
    CHECK(system.exceptions.at("illegal").raisedBy == std::vector<std::string>{"decode", "privilege"});
    CHECK(system.resetPc == kResetPc);
    CHECK(system.registers.at("SR").reset == kResetSr);
    CHECK(system.registers.at("SR").fields.at("FO").fixed == 1);
    CHECK(system.registers.at("EEAR").systemOnly);
    CHECK(system.registers.at("VR").readOnly);
    CHECK(system.privilege.mode == "SR.SM");
    CHECK(system.privilege.modes.at("supervisor") == 1);
    CHECK(system.spaces.at("spr").ignore);
    CHECK(system.misaligned.load == "alignment");
    CHECK(system.misaligned.store == "alignment");
    CHECK(system.entry.save.at("EPCR") == "pc");
    CHECK(system.entry.delaySlotFlag == "SR.DSX");
    CHECK(ptasm::systemPathFor("machines/OR1K.json") == "machines/OR1K.system.json");
    CHECK(anyHas(systemProblems(json, "RV32I"), "\"machine\" is \"OR1K\", but this is the system file of RV32I"));
}

// SPEC-SYS-3, SPEC-MF-98
TEST_CASE("The system file: debug.gdb's registers the machine file doesn't know are its") {
    nlohmann::json cpu = readJson(std::string(PTASM_SOURCE_DIR) + "/machines/OR1K.json");
    constexpr size_t kPpc = 32;
    cpu["debug"]["gdb"]["registers"][kPpc] = {{"name", "ppc"}, {"register", "NOSUCH"}};
    LoadedCpu const loaded = loadQuietly(cpu);
    Problems found;
    std::ignore = ptasm::loadSystem(or1kSystem(), loaded, "OR1K", found);
    std::vector<std::string> messages;
    for (const Problem& problem : found) {
        messages.push_back(problem.message);
    }
    CHECK(messages == std::vector<std::string>{
                          R"(the machine file's "debug": GDB's 'ppc' reads 'NOSUCH', which neither file knows)"});
    CHECK(systemProblems(or1kSystem()).empty()); // OR1K's PPC is the system file's
}

// SPEC-SYS-2, SPEC-SYS-3, SPEC-SYS-4, SPEC-SYS-5, SPEC-SYS-6, SPEC-SYS-7
TEST_CASE("The system file: each mistake is reported") {
    auto const problemsWith = [](auto change) {
        nlohmann::json mistaken = or1kSystem();
        change(mistaken);
        return systemProblems(mistaken);
    };
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"].erase("syscall"); }),
                 "the machine file's trap(syscall): 'syscall' isn't in \"exceptions\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["syscall"]["raisedBy"] = {"memory"}; }),
                 "exception 'syscall' must list \"trap\" in its \"raisedBy\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["syscall"]["raisedBy"] = {"magic"}; }),
                 "\"raisedBy\" must list what raises it"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["fpe"]["number"] = 12; }),
                 "exception 'syscall': number 12 is also 'fpe's"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["fpe"]["pc"] = "after"; }),
                 "\"pc\" must be \"this\" or \"next\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["privilege"]["violation"] = "syscall"; }),
                 "exception 'syscall' must list \"privilege\" in its \"raisedBy\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["privilege"]["mode"] = "SR.XX"; }),
                 "\"mode\" must be a register or a register's field"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["privilege"]["modes"]["machine"] = 3; }),
                 "mode 'machine' must be a value of \"mode\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["EPCR"]["privilege"]["read"] = "kernel"; }),
                 "register 'EPCR': \"privilege\": 'kernel' isn't a mode of the top level's \"privilege\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["SR"]["fields"]["F"]["lsb"] = 8; }),
                 "field 'F': the machine file's flag F is bit 9"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["SR"]["fields"]["CID"]["lsb"] = 29; }),
                 "\"bits\" (its width) and \"lsb\" (its lowest bit, 0 by default) must place it inside its register's 32 bits"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["SR"]["effects"] = {"explode"}; }),
                 "\"effects\" must list effects of the catalogue"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["SR"]["space"] = "spr"; }),
                 "register 'SR': the machine file gives its space, index and width"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["MACLO"] = nlohmann::json::object(); }),
                 "register 'MACLO': not in the machine file, so it needs a \"space\" the machine file declares"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["EEAR"]["index"] = 0x10000; }),
                 "register 'EEAR': \"index\" must be an address in space \"spr\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["spaces"]["csr"] = nlohmann::json::object(); }),
                 "space \"csr\": the machine file declares no such space"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["spaces"]["spr"]["unlisted"] = {{"trap", "illegal"}}; }),
                 "exception 'illegal' must list \"access\" in its \"raisedBy\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["entry"]["set"]["SR.XX"] = 1; }),
                 "entry: \"set\": 'SR.XX' isn't a register or a register's field"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["entry"]["set"]["SR.CID"] = 16; }),
                 "entry: \"set\": 'SR.CID' must get a value of its 4 bits"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["entry"]["delaySlot"]["flag"] = "SR.CID"; }),
                 "\"flag\" must be a one-bit field"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["memory"]["misaligned"] = {{"trap", "range"}}; }),
                 "exception 'range' must list \"memory\" in its \"raisedBy\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["models"]["or1200"] = nlohmann::json::object(); }),
                 "model 'or1200': the machine file has no such model"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["colour"] = 1; }), "unknown key \"colour\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json.erase("privilege"); }),
                 "a register's \"privilege\" names modes, which need the top level's \"privilege\" block"));
}

// SPEC-SYS-8
TEST_CASE("The system file: RISC-V's forms: a vector in a field, a number by mode, saves of fields") {
    nlohmann::json const json = rv32iSystem();
    CHECK(rv32iSystemProblems(json).empty());
    Problems none;
    ptasm::System const system = ptasm::loadSystem(json, rv32iCpu(), "RV32I", none);
    constexpr int kUserCall = 8;
    constexpr int kMachineCall = 11;
    CHECK(system.exceptions.at("syscall").vectorFrom == "mtvec.BASE");
    CHECK(system.exceptions.at("syscall").numberByMode.at("user") == kUserCall);
    CHECK(system.exceptions.at("syscall").numberByMode.at("machine") == kMachineCall);
    CHECK(system.exceptions.at("illegal_instruction").address == "instruction");
    CHECK(system.entry.save.at("mcause.Code") == "number");
    CHECK(system.entry.save.at("mstatus.MPP") == "priv");
    CHECK(system.registers.at("priv").reset == 3);
    CHECK(system.misaligned.load == "allow");
    auto const problemsWith = [](auto change) {
        nlohmann::json mistaken = rv32iSystem();
        change(mistaken);
        return rv32iSystemProblems(mistaken);
    };
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["breakpoint"]["vector"] = "mtvec.BAS"; }),
                 "exception 'breakpoint': \"vector\": 'mtvec.BAS' isn't a register or a register's field"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["exceptions"]["syscall"]["number"] = {{"kernel", 1}}; }),
                 "exception 'syscall': \"number\": 'kernel' isn't a mode of \"privilege\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) {
                     json["privilege"]["modes"] = {{"user", 0}, {"supervisor", 1}, {"kernel", 3}};
                 }),
                 "the machine file's MRET: \"privileged\": 'machine' isn't a mode of \"privilege\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["registers"]["mstatus"]["fields"].erase("MPIE"); }),
                 "the machine file's semantics name 'mstatus.MPIE', which isn't a field of the system file"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) {
                     json["memory"]["misaligned"] = {{"load", {{"trap", "load_misaligned"}}}, {"store", "allow"}};
                     json["exceptions"]["load_misaligned"]["raisedBy"] = {"decode"};
                 }),
                 "exception 'load_misaligned' must list \"memory\" in its \"raisedBy\""));
}

// SPEC-SYS-9
TEST_CASE("The system file: interrupts, the CPU's inputs a board wires devices to") {
    Problems none;
    ptasm::System const or1k = ptasm::loadSystem(or1kSystem(), or1kCpu(), "OR1K", none);
    CHECK(none.empty());
    constexpr int kPicLines = 32;
    CHECK(or1k.interrupts.at("tick").raises == "tick");
    CHECK(or1k.interrupts.at("tick").pending == "TTMR.IP");
    CHECK(or1k.interrupts.at("tick").enable == std::vector<std::string>{"SR.TEE"});
    CHECK(or1k.interrupts.at("external").lines == kPicLines);
    CHECK(or1k.interrupts.at("external").enable == std::vector<std::string>{"SR.IEE", "PICMR"});
    CHECK(or1k.registers.at("TTMR").fields.at("M").values.at("continuous") == 3);

    ptasm::System const rv32i = ptasm::loadSystem(rv32iSystem(), rv32iCpu(), "RV32I", none);
    CHECK(none.empty());
    constexpr int kMachineTimer = 7;
    CHECK(rv32i.interrupts.at("machine_timer").number == kMachineTimer);
    CHECK(rv32i.interrupts.at("machine_timer").raises == "interrupt");
    CHECK(rv32i.interrupts.at("machine_timer").pending == "mip.MTIP");
    CHECK(rv32i.interrupts.at("machine_external").priority == 1);
    CHECK(rv32i.exceptions.at("interrupt").fromInterrupt);
    CHECK(rv32i.entry.save.at("mcause.Interrupt") == "interrupt");

    auto const or1kWith = [](auto change) {
        nlohmann::json mistaken = or1kSystem();
        change(mistaken);
        return systemProblems(mistaken);
    };
    auto const rv32iWith = [](auto change) {
        nlohmann::json mistaken = rv32iSystem();
        change(mistaken);
        return rv32iSystemProblems(mistaken);
    };
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["raises"] = "syscall"; }),
                 "exception 'syscall' must list \"interrupt\" in its \"raisedBy\""));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["pending"] = "TTMR.XX"; }),
                 "interrupt 'tick': \"pending\": 'TTMR.XX' isn't a register or a register's field"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["pending"] = "TTMR.M"; }),
                 "interrupt 'tick': \"pending\": 'TTMR.M' must be one bit"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["external"]["lines"] = 33; }),
                 "interrupt 'external': \"pending\": 'PICSR' must have a bit for each of its 33 lines"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["enable"] = "SR.TEE"; }),
                 "interrupt 'tick': \"enable\" must list registers or fields"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["edge"] = true; }),
                 "unknown key \"edge\""));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["interrupts"]["machine_timer"].erase("number"); }),
                 "interrupt 'machine_timer': exception 'interrupt' has no number, so it needs a \"number\""));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["interrupts"]["machine_timer"]["number"] = 11; }),
                 "interrupt 'machine_timer': number 11 is also 'machine_external's"));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["exceptions"]["interrupt"]["raisedBy"] = {"interrupt", "trap"}; }),
                 "exception 'interrupt': \"number\" must be a whole number from 0, or one for each mode"));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["entry"]["save"]["mcause"] = "interrupt"; }),
                 "entry: \"save\": 'mcause' gets \"interrupt\", which must be one bit"));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json.erase("interrupts"); }),
                 "exception 'interrupt' has no \"number\", so an interrupt must raise it"));
}

// SPEC-SYS-3, SPEC-SYS-4, SPEC-SYS-9
TEST_CASE("The system file (plan 0.3:E18.T63): a tick timer, the mode rule, previousPc") {
    Problems none;
    ptasm::System const or1k = ptasm::loadSystem(or1kSystem(), or1kCpu(), "OR1K", none);
    CHECK(none.empty());
    REQUIRE(or1k.interrupts.at("tick").timer.has_value());
    ptasm::SystemTimer const timer = or1k.interrupts.at("tick").timer.value_or(ptasm::SystemTimer{});
    CHECK(timer.count == "TTCR");
    CHECK(timer.compare == "TTMR.TP");
    CHECK(timer.mode == "TTMR.M");
    CHECK(timer.enable == "TTMR.IE");
    CHECK(or1k.interrupts.at("tick").priority == 1);
    CHECK(or1k.interrupts.at("external").priority == 2);
    CHECK(or1k.registers.at("PPC").effects == std::vector<std::string>{"previousPc"});
    CHECK(or1k.privilege.interruptEnable.empty());

    ptasm::System const rv32i = ptasm::loadSystem(rv32iSystem(), rv32iCpu(), "RV32I", none);
    CHECK(none.empty());
    CHECK(rv32i.privilege.interruptEnable == std::map<std::string, std::string>{{"machine", "mstatus.MIE"}});

    auto const or1kWith = [](auto change) {
        nlohmann::json mistaken = or1kSystem();
        change(mistaken);
        return systemProblems(mistaken);
    };
    auto const rv32iWith = [](auto change) {
        nlohmann::json mistaken = rv32iSystem();
        change(mistaken);
        return rv32iSystemProblems(mistaken);
    };
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["timer"]["count"] = "NOSUCH"; }),
                 "interrupt 'tick': \"timer\": \"count\": 'NOSUCH' isn't a register"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["timer"]["enable"] = "TTMR.M"; }),
                 "interrupt 'tick': \"timer\": \"enable\": 'TTMR.M' must be one bit"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["timer"]["mode"] = "TTMR.IE"; }),
                 "interrupt 'tick': \"timer\": \"mode\": 'TTMR.IE' must be a field naming its values"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) {
                     json["registers"]["TTMR"]["fields"]["M"]["values"]["sometimes"] = 1;
                 }),
                 "interrupt 'tick': \"timer\": \"mode\": 'TTMR.M' names 'sometimes', which isn't disabled, restart, "
                 "oneShot or continuous"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["tick"]["timer"].erase("compare"); }),
                 "interrupt 'tick': \"timer\" must be {\"count\", \"compare\", \"mode\", \"enable\"}"));
    CHECK(anyHas(or1kWith([](nlohmann::json& json) { json["interrupts"]["external"]["timer"] = json["interrupts"]["tick"]["timer"]; }),
                 "interrupt 'external': a \"timer\" needs an input without \"lines\""));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["privilege"]["interruptEnable"] = {{"hyper", "mstatus.MIE"}}; }),
                 "privilege: \"interruptEnable\": 'hyper' isn't a mode of \"modes\""));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["privilege"]["interruptEnable"] = {{"machine", "mstatus.MPP"}}; }),
                 "privilege: \"interruptEnable\": 'mstatus.MPP' must be one bit"));
    CHECK(anyHas(rv32iWith([](nlohmann::json& json) { json["privilege"]["interruptEnable"] = "mstatus.MIE"; }),
                 "privilege: \"interruptEnable\" must be an object: a mode, and the field enabling interrupts in it"));
}

namespace {

nlohmann::json devicesJson() { return readJson(std::string(PTASM_SOURCE_DIR) + "/machines/devices.json"); }

std::vector<std::string> catalogueProblems(const nlohmann::json& json) {
    Problems found;
    std::ignore = ptasm::loadDevices(json, found);
    std::vector<std::string> messages;
    for (const Problem& problem : found) {
        messages.push_back(problem.message);
    }
    return messages;
}

// A RISC-V board as QEMU's virt is, in part.
nlohmann::json riscvBoard() {
    return nlohmann::json::parse(R"({
      "kind": "board", "schemaVersion": 2, "machine": "RV32I", "cpus": 1,
      "memory": { "ram": { "base": "0x80000000", "size": "128M", "kind": "ram" } },
      "devices": {
        "test": { "type": "sifive_test", "base": "0x100000", "size": "0x1000" },
        "clint": { "type": "clint", "base": "0x2000000",
                   "interrupts": { "software": { "to": "cpu.machine_software" }, "timer": { "to": "cpu.machine_timer" } } },
        "plic": { "type": "plic", "base": "0xC000000", "size": "0x600000",
                  "interrupts": { "machine": { "to": "cpu.machine_external" }, "supervisor": { "to": "cpu.supervisor_external" } } },
        "uart0": { "type": "ns16550a", "base": "0x10000000", "size": "0x100", "interrupts": { "to": "plic", "line": 10 } }
      },
      "console": "uart0", "stop": "test", "load": "ram"
    })");
}

struct BoardRun {
    ptasm::Board board;
    std::vector<std::string> messages;
};

BoardRun riscvBoardRun(const nlohmann::json& json) {
    Problems none;
    static const ptasm::System kSystem = ptasm::loadSystem(rv32iSystem(), rv32iCpu(), "RV32I", none);
    static const ptasm::DeviceCatalogue kCatalogue = ptasm::loadDevices(devicesJson(), none);
    Problems found;
    BoardRun run{.board = ptasm::loadBoard(json, rv32iCpu(), "RV32I", kSystem, kCatalogue, found)};
    for (const Problem& problem : found) {
        run.messages.push_back(problem.message);
    }
    return run;
}

std::vector<std::string> boardProblemsWith(void (*change)(nlohmann::json&)) {
    nlohmann::json mistaken = riscvBoard();
    change(mistaken);
    return riscvBoardRun(mistaken).messages;
}

} // namespace

// SPEC-BRD-6
TEST_CASE("The device catalogue (plan 0.3:E1.T3): facts only, each type by its devicetree name") {
    CHECK(catalogueProblems(devicesJson()).empty());
    Problems none;
    ptasm::DeviceCatalogue const catalogue = ptasm::loadDevices(devicesJson(), none);
    constexpr int64_t kPass = 0x5555;
    constexpr int64_t kLineStatus = 5;
    constexpr int kPlicLines = 96;
    CHECK(catalogue.types.at("sifive_test").compatible == "sifive,test0");
    CHECK(catalogue.types.at("sifive_test").registers.at("finisher").values.at("pass") == kPass);
    CHECK(catalogue.types.at("ns16550a").registers.at("LSR").offset == kLineStatus);
    CHECK(catalogue.types.at("ns16550a").scale == 1);
    CHECK(catalogue.types.at("clint").outputs == std::vector<std::string>{"software", "timer"});
    CHECK(catalogue.types.at("plic").lines == kPlicLines);
    auto const problemsWith = [](auto change) {
        nlohmann::json mistaken = devicesJson();
        change(mistaken);
        return catalogueProblems(mistaken);
    };
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"].erase("compatible"); }),
                 "device type 'clint': \"compatible\" must be its devicetree name"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["size"] = "big"; }),
                 "device type 'clint': \"size\" must be the bytes it takes"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["registers"]["msip"]["bits"] = 24; }),
                 "register 'msip': \"bits\" must be 8, 16, 32 or 64"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["registers"]["msip"]["access"] = "x"; }),
                 "register 'msip': \"access\" must be \"r\", \"w\" or \"rw\""));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["registers"]["mtime"]["offset"] = "0xFFFC"; }),
                 "register 'mtime': it ends past the type's size, 0x10000"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["plic"]["registers"]["pending"].erase("stride"); }),
                 "register 'pending': an array needs a \"stride\" of at least its bytes"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["sifive_test"]["registers"]["finisher"]["values"]["big"] = "0x100000000"; }),
                 "value 'big' must fit its 32 bits"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["outputs"] = {"timer", "timer"}; }),
                 "\"outputs\" must list its interrupt outputs, each named once"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["clint"]["colour"] = 1; }),
                 "unknown key \"colour\""));
}

// SPEC-BRD-7
TEST_CASE("A register's exitCode: the shift an exit status is written at") {
    Problems none;
    ptasm::DeviceCatalogue const catalogue = ptasm::loadDevices(devicesJson(), none);
    constexpr int kExitShift = 16;
    CHECK(catalogue.types.at("sifive_test").registers.at("finisher").exitShift == kExitShift);
    CHECK_FALSE(catalogue.types.at("clint").registers.at("msip").exitShift.has_value());
    auto const problemsWith = [](auto change) {
        nlohmann::json mistaken = devicesJson();
        change(mistaken);
        return catalogueProblems(mistaken);
    };
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["sifive_test"]["registers"]["finisher"]["exitCode"]["shift"] = 32; }),
                 "register 'finisher': \"exitCode\" must be an object with a \"shift\" from 0 to 31"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["sifive_test"]["registers"]["finisher"]["exitCode"] = 16; }),
                 "register 'finisher': \"exitCode\" must be an object with a \"shift\" from 0 to 31"));
    CHECK(anyHas(problemsWith([](nlohmann::json& json) { json["devices"]["sifive_test"]["registers"]["finisher"]["exitCode"] = {{"shift", 4}, {"x", 1}}; }),
                 "unknown key \"x\""));
}

// SPEC-BRD-1, SPEC-BRD-2, SPEC-BRD-3, SPEC-BRD-4, SPEC-BRD-5
TEST_CASE("The board file (plan 0.3:E1.T3): read against its processor and the catalogue") {
    BoardRun const run = riscvBoardRun(riscvBoard());
    CHECK(run.messages.empty());
    constexpr uint64_t kRamBase = 0x80000000;
    constexpr uint64_t kRamSize = 128ULL * 1024 * 1024;
    constexpr uint64_t kClintSize = 0x10000;
    constexpr int kUartLine = 10;
    constexpr int64_t kUartClock = 3686400;
    CHECK(run.board.memory.at("ram").base == kRamBase);
    CHECK(run.board.memory.at("ram").size == kRamSize);
    CHECK(run.board.devices.at("clint").size == kClintSize);
    CHECK(run.board.devices.at("uart0").irq.at("irq").to == "plic");
    CHECK(run.board.devices.at("uart0").irq.at("irq").line == kUartLine);
    CHECK(run.board.devices.at("uart0").props.at("clockHz") == kUartClock);
    CHECK(run.board.devices.at("uart0").byteOrder == "little");
    CHECK(run.board.devices.at("clint").irq.at("timer").to == "cpu.machine_timer");
    CHECK(run.board.console == "uart0");
    CHECK(run.board.stop == "test");
    CHECK(run.board.load == "ram");
    CHECK(ptasm::cataloguePathFor("machines/riscv-virt.board.json") == "machines/devices.json");

    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["machine"] = "OR1K"; }),
                 "\"machine\" is \"OR1K\", but it was read against RV32I"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["model"] = "rv64"; }),
                 "\"model\": '\"rv64\"' isn't a model of RV32I"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["cpus"] = 2; }),
                 "\"cpus\": this ptasm describes boards of one CPU"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["memory"]["ram"]["kind"] = "disk"; }),
                 "region 'ram': \"kind\" must be \"ram\", \"rom\" or \"flash\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["memory"]["ram"]["base"] = "0x100000000"; }),
                 "region 'ram': \"base\" must be an address of RV32I's 32 bits"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["memory"]["ram"]["size"] = "4G"; }),
                 "region 'ram' runs past the end of the address space"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["test"]["base"] = "0x2000000"; }),
                 "overlaps"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["type"] = "ns16450"; }),
                 "device 'uart0': \"type\": 'ns16450' isn't in the device catalogue"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["properties"] = {{"baud", 9600}}; }),
                 "device 'uart0': type 'ns16550a' has no property 'baud'"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["byteOrder"] = "middle"; }),
                 "device 'uart0': \"byteOrder\" must be \"little\" or \"big\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["interrupts"]["line"] = 96; }),
                 "output 'irq': device 'plic' has 96 lines: \"line\" must be one, from 0 to 95"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["interrupts"]["to"] = "pic"; }),
                 "output 'irq': 'pic' isn't a device of the board, nor \"cpu.<input>\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["uart0"]["interrupts"]["to"] = "test"; }),
                 "output 'irq': device 'test' receives no interrupt lines"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["clint"]["interrupts"]["timer"]["to"] = "cpu.timer"; }),
                 "output 'timer': 'timer' isn't an input of the system file's \"interrupts\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["clint"]["interrupts"]["timer"]["line"] = 0; }),
                 "output 'timer': the CPU's 'machine_timer' has no lines, so no \"line\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["clint"]["interrupts"]["alarm"] = {{"to", "plic"}}; }),
                 "device 'clint': \"interrupts\": its type has no output 'alarm'"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["devices"]["clint"]["interrupts"] = {{"to", "cpu.machine_timer"}}; }),
                 "device 'clint': \"interrupts\": its type has more than one output, so each is named"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["console"] = "uart1"; }),
                 "\"console\" must name a device"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["stop"] = "uart0"; }),
                 "\"stop\": type 'ns16550a' has no writable register with \"pass\" and \"fail\" values"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["load"] = "rom"; }),
                 "\"load\" must name a \"ram\" region of \"memory\""));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["colour"] = 1; }), "unknown key \"colour\""));
}

// SPEC-BRD-5
TEST_CASE("The board's reset address (plan 0.3:E18.T64): where the system file gives none") {
    constexpr uint64_t kRamBase = 0x80000000;
    constexpr uint64_t kInRam = 0x80001000;
    CHECK_FALSE(riscvBoardRun(riscvBoard()).board.reset.has_value());
    nlohmann::json named = riscvBoard();
    named["reset"] = "ram";
    BoardRun const byRegion = riscvBoardRun(named);
    CHECK(byRegion.messages.empty());
    CHECK(byRegion.board.reset == kRamBase);
    named["reset"] = "0x80001000";
    CHECK(riscvBoardRun(named).board.reset == kInRam);
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["reset"] = "flash"; }),
                 "\"reset\" must name a region of \"memory\", or be an address in one"));
    CHECK(anyHas(boardProblemsWith([](nlohmann::json& json) { json["reset"] = "0x1000"; }),
                 "\"reset\" must name a region of \"memory\", or be an address in one"));

    // A system file that gives the reset vector keeps it the only source.
    Problems none;
    nlohmann::json system = rv32iSystem();
    system["registers"]["PC"] = {{"reset", "0x80000000"}};
    ptasm::System const given = ptasm::loadSystem(system, rv32iCpu(), "RV32I", none);
    CHECK(none.empty());
    CHECK(given.hasResetPc);
    CHECK_FALSE(ptasm::loadSystem(rv32iSystem(), rv32iCpu(), "RV32I", none).hasResetPc);
    static const ptasm::DeviceCatalogue kCatalogue = ptasm::loadDevices(devicesJson(), none);
    Problems found;
    (void)ptasm::loadBoard(named, rv32iCpu(), "RV32I", given, kCatalogue, found);
    CHECK(std::ranges::any_of(found, [](const Problem& problem) {
        return problem.message.find("\"reset\": the system file gives the reset vector, 0x80000000") != std::string::npos;
    }));
}

// SPEC-SIM-9
TEST_CASE("fill: each marker in one pass, whatever the keys' order; leftoverMarkers finds the rest") {
    std::map<std::string, std::string> const values = {{"A", "[@B@]"}, {"B", "b"}, {"NAME_2", "n"}};
    // A's value holds a marker; one pass leaves it, as no key's order can change.
    CHECK(ptasm::fill("@A@ @B@ @NAME_2@", values) == "[@B@] b n");
    CHECK(ptasm::fill("x@y@ a@b.c @ @@ @1A@ @C@", values) == "x@y@ a@b.c @ @@ @1A@ @C@");
    CHECK(ptasm::leftoverMarkers("x@y@ @C@ a@b.c @@ @1A@ @D_2@@E@") == std::vector<std::string>{"@C@", "@D_2@", "@E@"});
    CHECK(ptasm::leftoverMarkers(ptasm::fill("@A@", values)) == std::vector<std::string>{"@B@"});
}

// SPEC-MF-99 (plan 0.3:E20.T29): register classes.
TEST_CASE("classes: a reg field takes a class's registers as their low bits; bad classes are reported") {
    Folder const folder;
    nlohmann::json file = elf32Cpu();
    file["classes"] = {{"LOW", {"R4", "R5"}}};
    file["fields"]["narrow"] = {{"build", "reg"}, {"bits", 1}, {"lsb", 0}, {"class", "LOW"}};
    CHECK(load(folder.write("good.json", file)).text.empty());
    constexpr int kInside = 5;
    ptasm::FieldDef field;
    field.pieces = {{.bits = 1, .lsb = 0, .valueLsb = 0}};
    CHECK_FALSE(ptasm::classValue(field, kInside).has_value()); // no class
    field.registerClass = ptasm::FieldDef::Class{.name = "LOW", .members = "R4, R5", .numbers = {{0, 4}, {1, kInside}}};
    CHECK(ptasm::classValue(field, kInside) == std::optional<uint64_t>{1});
    CHECK_FALSE(ptasm::classValue(field, 3).has_value());

    file["fields"]["narrow"]["class"] = "HIGH";
    CHECK(has(load(folder.write("lost.json", file)).text, "no register class 'HIGH'"));
    file["fields"]["narrow"]["class"] = "LOW";
    file["classes"]["LOW"] = {"R4", "R6"};
    CHECK(has(load(folder.write("clash.json", file)).text, "same low 1 bits"));
    file["classes"]["LOW"] = {"nothing"};
    CHECK(has(load(folder.write("name.json", file)).text, "isn't a general register"));
}

namespace {

// RV32I with a few compressed forms: C.ADDI and C.MV on any register, C.LOW
// (ADDI again) on the class LOW, x8 to x15 in 3 bits.
nlohmann::json compressedCpu() {
    nlohmann::json file = readJson(std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json");
    file["classes"] = {{"LOW", {"s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5"}}};
    nlohmann::json const added = {
        {"fields",
         {{"c_imm", {{"build", "imm"}, {"bits", 5}, {"lsb", 2}, {"signed", true}}},
          {"c_funct4", {{"build", "set"}, {"bits", 4}, {"lsb", 12}}},
          {"c_funct6", {{"build", "set"}, {"bits", 6}, {"lsb", 10}}},
          {"c_low", {{"build", "reg"}, {"bits", 3}, {"lsb", 7}, {"class", "LOW"}}},
          {"c_rs2", {{"build", "reg"}, {"bits", 5}, {"lsb", 2}}},
          {"c_op", {{"build", "set"}, {"bits", 2}, {"lsb", 0}}}}},
        {"formats",
         {{"CI", {{"size", 2}, {"fields", {"c_funct4", "rd", "c_imm", "c_op"}}}},
          {"CL", {{"size", 2}, {"fields", {"c_funct6", "c_low", "c_imm", "c_op"}}}},
          {"CR", {{"size", 2}, {"fields", {"c_funct4", "rd", "c_rs2", "c_op"}}}}}},
        {"instructions",
         {{"C.ADDI",
           {{"operands", "rd:reg, imm:imm"}, {"same", "ADDI rd, rd, imm"}, {"format", "CI"},
            {"set", {{"c_funct4", 0}, {"c_op", 1}}}, {"from", {{"rd", "op1.reg1"}, {"c_imm", "op2.num1"}}},
            {"nonzero", {"c_imm"}}}},
          {"C.LOW",
           {{"operands", "rd:reg, imm:imm"}, {"same", "ADDI rd, rd, imm"}, {"format", "CL"},
            {"set", {{"c_funct6", 0x20}, {"c_op", 1}}}, {"from", {{"c_low", "op1.reg1"}, {"c_imm", "op2.num1"}}}}},
          {"C.MV",
           {{"operands", "rd:reg, rs2:reg"}, {"same", {"ADD rd, R0, rs2", "ADDI rd, rs2, 0"}}, {"format", "CR"},
            {"set", {{"c_funct4", 8}, {"c_op", 2}}}, {"from", {{"rd", "op1.reg1"}, {"c_rs2", "op2.reg1"}}},
            {"nonzero", {"c_rs2"}}}}}}};
    for (const auto& [section, entries] : added.items()) {
        file[section].update(entries);
    }
    return nlohmann::json::parse(file.dump()); // numbers as a file's are read: unsigned
}

} // namespace

// SPEC-MF-100 (plan 0.3:E20.T29): "same" and "nonzero".
TEST_CASE("same: a form's semantics are its base instruction's, its operands put in") {
    Folder const folder;
    nlohmann::json const file = compressedCpu();
    Loaded const loaded = load(folder.write("c.json", file));
    CHECK(loaded.text == "");
    const ptasm::InstructionSet& isa = cpuOf(loaded).cpu.isa();
    const ptasm::Encoding& addi = isa.formsMap("C.ADDI")->begin()->second;
    CHECK(addi.semantics.value_or("") == "set(rd, add(rd, c_imm))");
    CHECK(addi.nonzero.contains("c_imm"));
    CHECK(isa.formsMap("C.LOW")->begin()->second.semantics.value_or("") == "set(c_low, add(c_low, c_imm))");
    CHECK(isa.formsMap("C.MV")->begin()->second.semantics.value_or("") == "set(rd, add(R0, c_rs2))");

    nlohmann::json bad = file;
    bad["instructions"]["C.ADDI"]["same"] = "NOPE rd, rd, imm";
    bad["instructions"]["C.ADDI"]["nonzero"] = {"c_rs2"};
    std::string const text = load(folder.write("bad.json", bad)).text;
    CHECK(has(text, "isn't a base instruction"));
    CHECK(has(text, "names operand fields"));

    // An address's value is final only once linked: it can't be "nonzero".
    bad = file;
    bad["instructions"]["JAL"]["forms"]["reg, imm|local|reloc"]["nonzero"] = {"j_off"};
    CHECK(has(load(folder.write("address.json", bad)).text, "\"nonzero\" takes reg and imm fields, not 'j_off'"));
}

// SPEC-MF-99, SPEC-MF-100
TEST_CASE("class and nonzero: the assembler writes the low bits, and rejects a register or number that can't fit") {
    std::string text;
    Bom const bom = assembleText("C.LOW a0, 5\nC.ADDI t3, -1\nC.MV a1, a2\n", compressedCpu(), text);
    CHECK(text == "");
    std::vector<uint8_t> bytes;
    for (const Statement& line : bom.sections.front().lines) {
        bytes.insert(bytes.end(), line.bytes.begin(), line.bytes.end());
    }
    CHECK(bytes == std::vector<uint8_t>{0x15, 0x81, 0x7D, 0x0E, 0xB2, 0x85});

    assembleText("C.LOW t3, 5\n", compressedCpu(), text);
    CHECK(text == "test.asm:1: error: 'C.LOW': t3 isn't in register class 'LOW' (s0, s1, a0, a1, a2, a3, a4, a5)\n");
    assembleText("C.ADDI a0, 0\n", compressedCpu(), text);
    CHECK(text == "test.asm:1: error: 'C.ADDI': the number in field 'c_imm' must not be 0\n");
    assembleText(".equ NONE, 0\nC.ADDI a0, NONE\n", compressedCpu(), text);
    CHECK(text == "test.asm:2: error: 'C.ADDI': the number in field 'c_imm' must not be 0\n");
    assembleText("C.MV a0, zero\n", compressedCpu(), text);
    CHECK(text == "test.asm:1: error: 'C.MV': the register in field 'c_rs2' must not be 0\n");
}

// SPEC-MF-99, SPEC-MF-100, SPEC-OUT-10
TEST_CASE("class and nonzero: InstructionSet::encode rejects as the assembler does; --dump-forms names the class") {
    LoadedCpu const loaded = loadQuietly(compressedCpu());
    const ptasm::InstructionSet& isa = loaded.cpu.isa();
    std::vector<uint8_t> bytes;
    std::string problem;
    const ptasm::Encoding& low = isa.formsMap("C.LOW")->begin()->second;
    REQUIRE(isa.encode(low, {{.registers = {10}, .numbers = {}}, {.registers = {}, .numbers = {5}}}, bytes, problem));
    CHECK(bytes == std::vector<uint8_t>{0x15, 0x81});
    CHECK_FALSE(isa.encode(low, {{.registers = {28}, .numbers = {}}, {.registers = {}, .numbers = {5}}}, bytes, problem));
    CHECK(problem == "field 'c_low': register 28 isn't in register class 'LOW'");
    const ptasm::Encoding& addi = isa.formsMap("C.ADDI")->begin()->second;
    CHECK_FALSE(isa.encode(addi, {{.registers = {10}, .numbers = {}}, {.registers = {}, .numbers = {0}}}, bytes, problem));
    CHECK(problem == "field 'c_imm': must not be 0");

    nlohmann::json const forms = formsJson(loaded);
    auto const shown = std::ranges::find_if(forms.at("forms"), [](const nlohmann::json& form) {
        return form.at("mnemonic") == "C.LOW";
    });
    REQUIRE(shown != forms.at("forms").end());
    CHECK(shown->at("fields").at("c_low").value("class", "") == "LOW");
    CHECK_FALSE(shown->at("fields").at("c_imm").contains("class"));
    CHECK_FALSE(shown->at("fields").at("c_imm").contains("unsigned"));
    CHECK_FALSE(shown->contains("nonzero"));
    auto const refusing = std::ranges::find_if(forms.at("forms"), [](const nlohmann::json& form) {
        return form.at("mnemonic") == "C.ADDI";
    });
    REQUIRE(refusing != forms.at("forms").end());
    CHECK(refusing->value("nonzero", nlohmann::json()) == nlohmann::json::array({"c_imm"}));
}

// SPEC-MF-100 (plan 0.3:E20.T29): the "c" model. The bytes are GNU as's and
// llvm-mc's (-march=rv32ic).
TEST_CASE("RV32I's c model: each form written directly, at its limits; signedFrom, hint and EF_RISCV_RVC") {
    std::string const path = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::ostringstream ignored;
    Diagnostics diagnostics(ignored);
    std::optional<LoadedCpu> const plain = loadCpuFile(path, diagnostics);
    std::optional<LoadedCpu> const loaded = loadCpuFile(path, diagnostics, "c");
    REQUIRE((plain.has_value() && loaded.has_value()));
    if (!plain || !loaded) {
        return;
    }
    REQUIRE((plain->machine.elf.has_value() && loaded->machine.elf.has_value()));
    if (!plain->machine.elf || !loaded->machine.elf) {
        return;
    }
    CHECK(plain->machine.elf->eFlags == 0);
    CHECK(loaded->machine.elf->eFlags == 1);
    CHECK(loaded->cpu.isa().formsMap("C.LUI")->begin()->second.hint == std::set<std::string>{"c_rdnosp"});
    nlohmann::json const forms = formsJson(*loaded);
    auto const lwsp = std::ranges::find_if(forms.at("forms"), [](const nlohmann::json& form) {
        return form.at("mnemonic") == "C.LWSP";
    });
    REQUIRE(lwsp != forms.at("forms").end());
    CHECK(lwsp->at("fields").at("c_lwsp").value("unsigned", false));
    CHECK_FALSE(lwsp->at("fields").at("c_rd").contains("unsigned"));

    nlohmann::json file = loaded->json;
    file["elf"].erase("flags");
    struct Line {
        const char* source;
        std::vector<uint8_t> bytes;
    };
    std::vector<Line> const lines = {
        {"c.addi4spn a5, sp, 0x2a8", {0x3C, 0x15}}, {"c.lw a0, (a1)", {0x88, 0x41}},
        {"c.lw s0, 124(a5)", {0xE0, 0x5F}},         {"c.sw s1, 40(s0)", {0x04, 0xD4}},
        {"c.nop", {0x01, 0x00}},                    {"c.nop 31", {0x7D, 0x00}},
        {"c.nop -32", {0x01, 0x10}},                {"c.addi a0, -32", {0x01, 0x15}},
        {"c.jal .+0x54a", {0xA9, 0x23}},            {"c.li a0, 31", {0x7D, 0x45}},
        {"c.addi16sp sp, -512", {0x01, 0x71}},      {"c.lui a0, 0xfffe0", {0x01, 0x75}},
        {"c.srli a0, 0", {0x01, 0x81}},             {"c.srai a0, 21", {0x55, 0x85}},
        {"c.andi a0, -32", {0x01, 0x99}},           {"c.sub a0, a1", {0x0D, 0x8D}},
        {"c.xor s0, a5", {0x3D, 0x8C}},             {"c.or a4, s1", {0x45, 0x8F}},
        {"c.and a5, a5", {0xFD, 0x8F}},             {"c.j .-2048", {0x01, 0xB0}},
        {"c.beqz s1, .-256", {0x81, 0xD0}},         {"c.bnez a5, .+0xaa", {0xCD, 0xE7}},
        {"c.slli a0, 0", {0x02, 0x05}},             {"c.lwsp a0, 0xa4(sp)", {0x1A, 0x55}},
        {"c.jr ra", {0x82, 0x80}},                  {"c.mv a0, t6", {0x7E, 0x85}},
        {"c.ebreak", {0x02, 0x90}},                 {"c.jalr a5", {0x82, 0x97}},
        {"c.add a0, t6", {0x7E, 0x95}},             {"c.swsp t6, 0xa4(sp)", {0x7E, 0xD3}}};
    for (const Line& line : lines) {
        CAPTURE(line.source);
        std::string text;
        Bom const bom = assembleText(std::string(line.source) + "\n", file, text);
        CHECK(text == "");
        std::vector<uint8_t> bytes;
        for (const Statement& statement : bom.sections.front().lines) {
            bytes.insert(bytes.end(), statement.bytes.begin(), statement.bytes.end());
        }
        CHECK(bytes == line.bytes);
    }
    for (const char* source :
         {"c.addi4spn a0, sp, 0", "c.addi4spn a0, sp, -4", "c.addi4spn a0, a0, 4", "c.lw a0, 128(a1)",
          "c.lw a0, -4(a1)", "c.lw a0, 2(a1)", "c.lw t0, 0(a1)", "c.addi a0, 32", "c.nop 0",
          "c.nop 32", "c.nop -33", "c.li a0, -33", "c.jal .+2048",
          "c.addi16sp sp, 0", "c.addi16sp sp, 8", "c.lui a0, 0", "c.lui a0, 32", "c.lui a0, -1",
          "c.lui a0, 0x100000", "c.lui sp, 1", "c.srli a0, 32", "c.slli a0, -1", "c.andi a0, 32", "c.sub t0, a1",
          "c.beqz a0, .+256", "c.lwsp zero, 0(sp)", "c.lwsp a0, 0(a1)", "c.jr zero", "c.jalr zero",
          "c.mv a0, zero", "c.add a0, zero", "c.swsp a0, 256(sp)"}) {
        CAPTURE(source);
        std::string text;
        assembleText(std::string(source) + "\n", file, text);
        CHECK(has(text, "error"));
    }

    Folder const folder;
    nlohmann::json bad = file;
    bad["fields"]["c_shamt"]["signedFrom"] = file["fields"]["c_lui"]["signedFrom"];
    bad["instructions"]["C.LI"]["hint"] = {"c_imm"};
    std::string const text = load(folder.write("bad.json", bad)).text;
    CHECK(has(text, "\"signedFrom\" is, on a signed \"imm\" field"));
    CHECK(has(text, "\"hint\" names operand fields"));
}

TEST_CASE("\"unsigned\": true takes no negative number; \"signed\": false means what leaving it out does") {
    std::string const path = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::ostringstream ignored;
    Diagnostics diagnostics(ignored);
    std::optional<LoadedCpu> const loaded = loadCpuFile(path, diagnostics, "c");
    REQUIRE(loaded.has_value());
    if (!loaded) {
        return;
    }
    nlohmann::json file = loaded->json;
    file["elf"].erase("flags");
    auto const assembles = [](const nlohmann::json& machine) {
        std::string text;
        assembleText("c.slli a0, -1\n", machine, text);
        return !has(text, "error");
    };
    file["fields"]["c_shamt"] = {{"build", "imm"}, {"pieces", file["fields"]["c_shamt"]["pieces"]}};
    CHECK(assembles(file));
    file["fields"]["c_shamt"]["signed"] = false;
    CHECK(assembles(file));
    file["fields"]["c_shamt"]["unsigned"] = true;
    CHECK_FALSE(assembles(file));

    Folder const folder;
    file["fields"]["c_shamt"]["signed"] = true;
    CHECK(has(load(folder.write("both.json", file)).text, "\"signed\" and \"unsigned\" can't both be true"));
}

TEST_CASE("RV32I's c model: pseudo-instructions still take their register operands") {
    std::string const path = std::string(PTASM_SOURCE_DIR) + "/machines/RV32I.json";
    std::ostringstream ignored;
    Diagnostics diagnostics(ignored);
    std::optional<LoadedCpu> const loaded = loadCpuFile(path, diagnostics, "c");
    REQUIRE(loaded.has_value());
    if (!loaded) {
        return;
    }
    nlohmann::json file = loaded->json;
    file["elf"].erase("flags");
    for (const char* source : {"mv a0, a1", "li sp, 5", "lla a0, d\nd:"}) {
        CAPTURE(source);
        std::string text;
        assembleText(std::string(source) + "\n", file, text);
        CHECK(text == "");
    }
}

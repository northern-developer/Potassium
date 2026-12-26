#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>
#include <vector>

#include <nlohmann/json.hpp>
#include <unistd.h>

#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/writers/ObjectWriter.h"
#include "ptasm/cli/Cli.h"
#include "ptasm/cli/Formats.h"
#include "ptasm/cpu/Cpu.h"
#include "harness.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/assembler/Syntax.h"

namespace {

// Runs Cli::parse on `args` (without the program name), capturing what
// it prints.
struct Parsed {
    std::variant<Options, int> result;
    std::string out;
    std::string err;
};

template <size_t N>
Parsed parse(const std::array<const char*, N>& args) {
    std::array<const char*, N + 1> argv{"ptasm"};
    std::ranges::copy(args, std::next(argv.begin()));
    std::ostringstream out;
    std::ostringstream err;
    std::variant<Options, int> result = Cli(out, err).parse(static_cast<int>(argv.size()), argv.data());
    return {.result = std::move(result), .out = out.str(), .err = err.str()};
}

constexpr int kAddressBits = 16;
constexpr std::uint8_t kRet = 0xC3; // x86 RET

// A one-instruction build every writer can write.
Bom tinyBom() {
    Bom bom{.machine = Machine{.cpuName = "T", .description = {.regCount = 1, .addressBits = kAddressBits}, .elf = Elf{}}};
    Section block{.sectionName = ".text", .isAbsolute = true};
    block.lines.push_back(
        Statement{.kind = Instruction{.mnemonic = "RET"}, .address = 0, .size = 1, .bytes = {kRet}, .lineNumber = 1});
    bom.sections.push_back(block);
    bom.sourceLines = {"RET"};
    return bom;
}

} // namespace

// SPEC-CLI-4
TEST_CASE("The format table: names and extensions unique, bin first (the default)") {
    std::set<std::string_view> names;
    std::set<std::string_view> extensions;
    for (const OutputFormat& format : outputFormats()) {
        names.insert(format.name);
        extensions.insert(format.extension);
    }
    CHECK(names == std::set<std::string_view>{"bin", "hex", "srec", "elf"});
    CHECK(names.size() == outputFormats().size());
    CHECK(extensions.size() == outputFormats().size());
    CHECK(outputFormats().front().name == "bin");
}

// SPEC-CLI-4
TEST_CASE("The format table: findFormat finds every name, and nothing else") {
    for (const OutputFormat& format : outputFormats()) {
        CAPTURE(format.name);
        CHECK(findFormat(format.name) == &format);
    }
    CHECK(findFormat("coff") == nullptr);
}

// SPEC-CLI-4
TEST_CASE("The format table: every writer writes") {
    const Bom bom = tinyBom();
    for (const OutputFormat& format : outputFormats()) {
        CAPTURE(format.name);
        std::unique_ptr<ObjectWriter> const writer = format.make(WriterSettings{});
        REQUIRE(writer != nullptr);
        std::ostringstream out;
        writer->write(bom, out);
        CHECK(!out.str().empty());
    }
}

// SPEC-CLI-2, SPEC-CLI-4, SPEC-CLI-5, SPEC-CLI-6, SPEC-CLI-7, SPEC-CLI-8, SPEC-CLI-10, SPEC-CLI-21
TEST_CASE("Cli: the defaults, resolved") {
    const Parsed parsed = parse(std::array{"prog.asm", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    const auto& options = std::get<Options>(parsed.result);
    CHECK(options.sourcePath == "prog.asm");
    CHECK(options.format == findFormat("bin"));
    CHECK(options.outputPath == "prog.bin");
    CHECK(options.syntax == Syntax::intel);
    CHECK(options.cpuPath.ends_with("/machines/TESTCPU-0.json"));
    CHECK(!options.listPath.has_value());
    CHECK(!options.org.has_value());
    CHECK(options.diagnosticsFormat == DiagnosticsFormat::text);
    CHECK(options.ident); // ptasm's version in .comment (plan 0.2:E13.A5)
}

// SPEC-CLI-21
TEST_CASE("Cli: --no-ident leaves ptasm's identity out of the output") {
    const Parsed parsed = parse(std::array{"prog.asm", "-f", "elf", "--no-ident", "-m", "TESTCPU-0"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    CHECK(!std::get<Options>(parsed.result).ident);
}

// SPEC-CLI-10
TEST_CASE("Cli: --diagnostics-format text, json or sarif; nothing else") {
    for (auto const& [name, format] : {std::pair{"text", DiagnosticsFormat::text}, std::pair{"json", DiagnosticsFormat::json},
                                      std::pair{"sarif", DiagnosticsFormat::sarif}}) {
        const Parsed parsed = parse(std::array{"prog.asm", "--diagnostics-format", name, "-m", "TESTCPU-0", "-f", "bin"});
        REQUIRE(std::holds_alternative<Options>(parsed.result));
        CHECK(std::get<Options>(parsed.result).diagnosticsFormat == format);
    }
    const Parsed unknown = parse(std::array{"prog.asm", "--diagnostics-format=xml", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<int>(unknown.result));
    CHECK(std::get<int>(unknown.result) != 0);
}

// SPEC-CLI-2, SPEC-CLI-4, SPEC-CLI-5, SPEC-CLI-8
TEST_CASE("Cli: -f picks the extension, .s means AT&T, -m names a profile") {
    const Parsed parsed = parse(std::array{"dir/prog.s", "-f", "elf", "-m", "TESTCPU-0"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    const auto& options = std::get<Options>(parsed.result);
    CHECK(options.format == findFormat("elf"));
    CHECK(options.outputPath == "dir/prog.o");
    CHECK(options.syntax == Syntax::att);
    CHECK(options.cpuPath.ends_with("/machines/TESTCPU-0.json"));
    CHECK(options.cpuDisplayName == "-m TESTCPU-0 (" + options.cpuPath + ")");

    const Parsed explicitSyntax = parse(std::array{"prog.s", "-s", "intel", "-o", "out.bin", "--org", "0x100", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(explicitSyntax.result));
    CHECK(std::get<Options>(explicitSyntax.result).syntax == Syntax::intel);
    CHECK(std::get<Options>(explicitSyntax.result).outputPath == "out.bin");
    CHECK(std::get<Options>(explicitSyntax.result).org == 0x100);
}

// SPEC-CLI-6
TEST_CASE("Cli: a bare -l or -l - means stdout, -l <path> a file") {
    const Parsed bare = parse(std::array{"prog.asm", "-l", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(bare.result));
    CHECK(std::get<Options>(bare.result).listPath == std::string());
    const Parsed dash = parse(std::array{"prog.asm", "-l", "-", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(dash.result));
    CHECK(std::get<Options>(dash.result).listPath == std::string());
    const Parsed file = parse(std::array{"prog.asm", "-l", "prog.lst", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(file.result));
    CHECK(std::get<Options>(file.result).listPath == "prog.lst");
}

// SPEC-CLI-28
TEST_CASE("Cli ends the run: --version (0) prints the version") {
    const Parsed version = parse(std::array{"--version"});
    REQUIRE(std::holds_alternative<int>(version.result));
    CHECK(std::get<int>(version.result) == 0);
    CHECK(version.out == std::string("ptasm ") + PTASM_VERSION + "\n");
}

// SPEC-CLI-1, SPEC-CLI-4, SPEC-CLI-27
TEST_CASE("Cli ends the run: --help (0), an unknown format (1), no source without -I (1)") {
    const Parsed help = parse(std::array{"--help"});
    REQUIRE(std::holds_alternative<int>(help.result));
    CHECK(std::get<int>(help.result) == 0);
    CHECK(help.out.find("Output format: bin, hex, srec, or elf. Required to assemble") != std::string::npos);

    const Parsed unknown = parse(std::array{"prog.asm", "-f", "coff", "-m", "TESTCPU-0"});
    REQUIRE(std::holds_alternative<int>(unknown.result));
    CHECK(std::get<int>(unknown.result) != 0);
    CHECK(unknown.err.find("coff") != std::string::npos);

    const Parsed noSource = parse(std::array{"-f", "hex"});
    REQUIRE(std::holds_alternative<int>(noSource.result));
    CHECK(std::get<int>(noSource.result) == 1);
    CHECK(noSource.err.find("[OPTIONS] [source]") != std::string::npos); // the help

    const Parsed isa = parse(std::array{"-I", "-m", "SAP-1"});
    REQUIRE(std::holds_alternative<Options>(isa.result));
    CHECK(std::get<Options>(isa.result).isa);
}

// SPEC-CLI-22
TEST_CASE("Cli: --pic (plan 0.2:E2.A5)") {
    const Parsed plain = parse(std::array{"prog.asm", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(plain.result));
    CHECK_FALSE(std::get<Options>(plain.result).pic);
    const Parsed pic = parse(std::array{"prog.asm", "--pic", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(pic.result));
    CHECK(std::get<Options>(pic.result).pic);
}

// SPEC-CLI-20
TEST_CASE("Cli: --defsym NAME=value, decimal, 0x or negative; anything else is rejected") {
    const Parsed parsed = parse(std::array{"prog.asm", "--defsym", "A=10", "--defsym", "B.x=0x7FF", "--defsym", "_c=-3", "--defsym", "d$=4", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    using Defsyms = std::vector<std::pair<std::string, int64_t>>;
    CHECK(std::get<Options>(parsed.result).defsyms == Defsyms{{"A", 10}, {"B.x", 0x7ff}, {"_c", -3}, {"d$", 4}});
    for (const char* bad : {"A", "A=", "$a=1", "=1", "1A=1", "A=x", "A=0x", "A=1.5", "R3=1", "pc=1", "RIP=1", "A=99999999999999999999"}) {
        CAPTURE(bad);
        const Parsed rejected = parse(std::array{"prog.asm", "--defsym", bad, "-m", "TESTCPU-0", "-f", "bin"});
        REQUIRE(std::holds_alternative<int>(rejected.result));
        CHECK(std::get<int>(rejected.result) != 0);
        CHECK(rejected.err.find("expected NAME=value") != std::string::npos);
    }
}

// SPEC-CLI-24, SPEC-CLI-25
TEST_CASE("Cli: -MD names the rule's file after the output; -MF names it; -MF needs -MD") {
    const Parsed plain = parse(std::array{"prog.asm", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(plain.result));
    CHECK(!std::get<Options>(plain.result).dependencyPath.has_value());
    const Parsed withMd = parse(std::array{"dir/prog.asm", "-f", "elf", "-MD", "-m", "TESTCPU-0"});
    REQUIRE(std::holds_alternative<Options>(withMd.result));
    CHECK(std::get<Options>(withMd.result).dependencyPath == "dir/prog.d");
    const Parsed withMf = parse(std::array{"prog.asm", "-MD", "-MF", "deps/prog.dep", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(withMf.result));
    CHECK(std::get<Options>(withMf.result).dependencyPath == "deps/prog.dep");
    const Parsed alone = parse(std::array{"prog.asm", "-MF", "prog.dep", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<int>(alone.result));
    CHECK(std::get<int>(alone.result) != 0);
    // With the output on stdout, there is no path to name the rule's file after.
    const Parsed toStdout = parse(std::array{"prog.asm", "-o", "-", "-MD", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<int>(toStdout.result));
    CHECK(std::get<int>(toStdout.result) == 1);
    CHECK(toStdout.err.find("-MF names the rule's file") != std::string::npos);
    const Parsed named = parse(std::array{"prog.asm", "-o", "-", "-MD", "-MF", "-", "-m", "TESTCPU-0", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(named.result));
    CHECK(std::get<Options>(named.result).dependencyPath == "-");
    // Only GCC's spellings: --MD and --MF are unknown options (plan 0.2:E14.T6).
    for (const char* spelled : {"--MD", "--MF"}) {
        const Parsed doubled = parse(std::array{"prog.asm", spelled, "deps/prog.d", "-m", "TESTCPU-0", "-f", "bin"});
        REQUIRE(std::holds_alternative<int>(doubled.result));
        CHECK(std::get<int>(doubled.result) == 1);
        std::string const gcc(std::string_view(spelled).substr(1));
        CHECK(doubled.err.find(std::string("unknown option ") + spelled + "; GCC's spelling is " + gcc) !=
              std::string::npos);
    }
}

// SPEC-CLI-14, SPEC-CLI-15
TEST_CASE("Cli: --origins goes with -I; --dump-machine needs no source") {
    const Parsed alone = parse(std::array{"--origins", "-m", "RV32I"});
    REQUIRE(std::holds_alternative<int>(alone.result));
    CHECK(alone.err == "--origins: only with -I\n");
    const Parsed origins = parse(std::array{"-I", "--origins", "-m", "RV32I"});
    REQUIRE(std::holds_alternative<Options>(origins.result));
    CHECK(std::get<Options>(origins.result).origins);
    const Parsed dump = parse(std::array{"--dump-machine", "-m", "RV32I"});
    REQUIRE(std::holds_alternative<Options>(dump.result));
    CHECK(std::get<Options>(dump.result).dumpMachine);
}

// SPEC-CLI-3
TEST_CASE("Cli: --model names the model to apply; without it, the file's defaultModel") {
    const Parsed named = parse(std::array{"prog.asm", "-m", "RV32I", "--model", "RV32I", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(named.result));
    CHECK(std::get<Options>(named.result).model == std::optional<std::string>("RV32I"));
    const Parsed plain = parse(std::array{"prog.asm", "-m", "RV32I", "-f", "bin"});
    REQUIRE(std::holds_alternative<Options>(plain.result));
    CHECK_FALSE(std::get<Options>(plain.result).model.has_value());
}

// SPEC-CLI-2, SPEC-CLI-26
TEST_CASE("Cli: --list-machines needs no source; every folder is listed, the source tree's last") {
    const Parsed parsed = parse(std::array{"--list-machines"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    CHECK(std::get<Options>(parsed.result).listMachines);
    std::ostringstream out;
    listMachines(out);
    const std::string text = out.str();
    CHECK(text.find("installed: ") != std::string::npos);
#ifdef PTASM_SOURCE_TREE_LOOKUP
    auto const tree = text.find("source tree: ");
    REQUIRE(tree != std::string::npos);
    CHECK(text.find("\n  RV32I", tree) != std::string::npos);
#else
    CHECK(text.find("source tree: ") == std::string::npos);
#endif
    CHECK(text.find("machine_schema") == std::string::npos); // not a machine file
}

namespace {

// $PTASM_MACHINES set to a fresh folder for one test, restored afterwards;
// the folder removed.
class SettingsFolder {
public:
    SettingsFolder() {
        static int count = 0;
        path = std::filesystem::temp_directory_path() /
               ("ptasm-settings-" + std::to_string(getpid()) + "-" + std::to_string(count++));
        std::filesystem::create_directories(path);
        if (const char* old = std::getenv("PTASM_MACHINES")) { // NOLINT(concurrency-mt-unsafe) -- single-threaded test
            previous = old;
        }
        setenv("PTASM_MACHINES", path.c_str(), 1); // NOLINT(concurrency-mt-unsafe,misc-include-cleaner)
    }
    SettingsFolder(const SettingsFolder&) = delete;
    SettingsFolder(SettingsFolder&&) = delete;
    SettingsFolder& operator=(const SettingsFolder&) = delete;
    SettingsFolder& operator=(SettingsFolder&&) = delete;
    ~SettingsFolder() {
        if (previous) {
            setenv("PTASM_MACHINES", previous->c_str(), 1); // NOLINT(concurrency-mt-unsafe,misc-include-cleaner)
        } else {
            unsetenv("PTASM_MACHINES"); // NOLINT(concurrency-mt-unsafe,misc-include-cleaner)
        }
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    // Writes the settings file's text.
    void write(const std::string& text) const { std::ofstream(path / "ptasm-settings.json") << text; }
    [[nodiscard]] std::string file() const { return (path / "ptasm-settings.json").string(); }
    [[nodiscard]] bool exists() const { return std::filesystem::exists(path / "ptasm-settings.json"); }
    [[nodiscard]] std::string text() const {
        std::ifstream stream(path / "ptasm-settings.json");
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

private:
    std::filesystem::path path;
    std::optional<std::string> previous;
};

Options optionsOf(const Parsed& parsed) {
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    return std::get<Options>(parsed.result);
}

int exitOf(const Parsed& parsed) {
    REQUIRE(std::holds_alternative<int>(parsed.result));
    return std::get<int>(parsed.result);
}

} // namespace

// SPEC-CLI-2, SPEC-CLI-4, SPEC-CLI-34
TEST_CASE("Settings: no machine and no format is an error, not a silent guess") {
    SettingsFolder const folder;
    Parsed parsed = parse(std::array{"prog.asm"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err.find("no machine: give -m NAME") != std::string::npos);
    parsed = parse(std::array{"prog.asm", "-m", "TESTCPU-0"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err.find("no output format: give -f") != std::string::npos);
    parsed = parse(std::array{"-I"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err.find("no machine") != std::string::npos);
    // The settings file isn't a machine.
    parsed = parse(std::array{"prog.asm", "-m", "ptasm-settings", "-f", "bin"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err.find("is the settings file, not a machine file") != std::string::npos);
}

// SPEC-CLI-35, SPEC-CLI-37
TEST_CASE("Settings: the defaults apply only without -m, each one reported") {
    SettingsFolder const folder;
    folder.write(R"({"kind": "settings", "schemaVersion": 2, "defaults": {"machine": "RV32I", "format": "elf", "pic": true, "defsym": ["A=1"]}})");
    Options const used = optionsOf(parse(std::array{"prog.asm"}));
    CHECK(used.cpuPath.ends_with("/machines/RV32I.json"));
    CHECK(used.format == findFormat("elf"));
    CHECK(used.pic);
    CHECK(used.defsyms == std::vector<std::pair<std::string, int64_t>>{{"A", 1}});
    CHECK(used.settingsPath == folder.file());
    CHECK(used.defaultsUsed == std::vector<std::string>{"-m RV32I", "-f elf", "--pic", "--defsym A=1"});

    Options const named = optionsOf(parse(std::array{"prog.asm", "-m", "TESTCPU-0", "-f", "bin"}));
    CHECK(named.cpuPath.ends_with("/machines/TESTCPU-0.json"));
    CHECK_FALSE(named.pic);
    CHECK(named.defsyms.empty());
    CHECK(named.defaultsUsed.empty());
    CHECK(named.settingsPath.empty());

    Parsed const ignored = parse(std::array{"prog.asm", "--no-settings"});
    CHECK(exitOf(ignored) == 1);
    CHECK(ignored.err.find("no machine") != std::string::npos);

    // A run that prints the machine takes only the machine and the model.
    Options const isa = optionsOf(parse(std::array{"-I"}));
    CHECK(isa.cpuPath.ends_with("/machines/RV32I.json"));
    CHECK(isa.defaultsUsed == std::vector<std::string>{"-m RV32I"});
}

// SPEC-CLI-36, SPEC-CLI-38
TEST_CASE("Settings: the command line beats a default, with the option, its opposite or the unset form") {
    SettingsFolder const folder;
    folder.write(R"({"defaults": {"machine": "RV32I", "model": "zicsr", "format": "elf", "syntax": "att",
                    "org": "0x100", "pad": true, "pic": true, "g": true, "no-ident": true, "warn": true,
                    "verbose": true, "MD": true, "defsym": ["A=1"], "include-dir": ["inc"]}})");
    Options const all = optionsOf(parse(std::array{"prog.asm"}));
    CHECK(all.model == std::optional<std::string>("zicsr"));
    CHECK(all.syntax == Syntax::att);
    CHECK(all.org == 0x100);
    CHECK((all.pad && all.pic && all.debug && !all.ident && all.warnOnly && all.verbose));
    CHECK(all.dependencyPath == "prog.d");
    CHECK(all.includeDirs == std::vector<std::string>{"inc"});

    Options const undone = optionsOf(
        parse(std::array{"prog.asm", "--model", "default", "-f", "bin", "--syntax", "auto", "--no-org", "--no-pad",
                         "--no-pic", "-g0", "--ident", "--no-warn", "--no-verbose", "--no-MD", "--no-defsym",
                         "--no-include-dir"}));
    CHECK_FALSE(undone.model.has_value());
    CHECK(undone.format == findFormat("bin"));
    CHECK(undone.syntax == Syntax::intel);
    CHECK_FALSE(undone.org.has_value());
    CHECK_FALSE((undone.pad || undone.pic || undone.debug || !undone.ident || undone.warnOnly || undone.verbose));
    CHECK_FALSE(undone.dependencyPath.has_value());
    CHECK(undone.defsyms.empty());
    CHECK(undone.includeDirs.empty());
    CHECK(undone.defaultsUsed == std::vector<std::string>{"-m RV32I"});

    // A list on the command line replaces the default's.
    Options const replaced = optionsOf(parse(std::array{"prog.asm", "--defsym", "B=2", "--defsym", "C=3"}));
    CHECK(replaced.defsyms == std::vector<std::pair<std::string, int64_t>>{{"B", 2}, {"C", 3}});
}

// SPEC-CLI-38
TEST_CASE("Settings: an option twice, or with its opposite, is an error; a list's repeats aren't") {
    for (auto const& args : {std::array{"--pic", "--pic", "-m", "RV32I"}, std::array{"-f", "bin", "-f", "elf"},
                             std::array{"--no-pic", "--pic", "-m", "RV32I"}, std::array{"-g", "-g0", "-m", "RV32I"}}) {
        Parsed const parsed = parse(std::array{"prog.asm", args[0], args[1], args[2], args[3]});
        CHECK(exitOf(parsed) == 1);
        CHECK((parsed.err.find("is given more than once") != std::string::npos ||
               parsed.err.find("contradict each other") != std::string::npos));
    }
    CHECK(parse(std::array{"prog.asm", "--defsym", "A=1", "--defsym", "B=2", "-m", "RV32I", "-f", "bin"}).err.empty());
    // GCC's -g0 only, as for -MD.
    CHECK(parse(std::array{"prog.asm", "--g0", "-m", "RV32I", "-f", "bin"}).err.find("GCC's spelling is -g0") !=
          std::string::npos);
}

// SPEC-CLI-39, SPEC-CLI-40
TEST_CASE("Settings: --<option>-default sets a default, -clear removes it, --show-defaults shows them") {
    SettingsFolder const folder;
    Parsed parsed = parse(std::array{"--machine-default", "RV32I", "--format-default", "elf", "--pic-default", "on",
                                     "--defsym-default", "A=1", "--defsym-default", "B=2"});
    CHECK(exitOf(parsed) == 0);
    REQUIRE(folder.exists());
    CHECK(nlohmann::json::parse(folder.text())["defaults"] ==
          nlohmann::json::parse(R"({"machine": "RV32I", "format": "elf", "pic": true, "defsym": ["A=1", "B=2"]})"));
    CHECK(parsed.out.find(folder.file() + " sha256:") == 0);
    CHECK(parsed.out.find("  -f elf\n  --pic on\n  --defsym A=1, B=2\n") != std::string::npos);
    CHECK(parse(std::array{"--show-defaults"}).out == parsed.out);

    CHECK(exitOf(parse(std::array{"--defsym-default-clear", "--pic-default-clear"})) == 0);
    CHECK(nlohmann::json::parse(folder.text())["defaults"] ==
          nlohmann::json::parse(R"({"machine": "RV32I", "format": "elf"})"));

    // A value the option refuses, a source alongside, set and clear together.
    parsed = parse(std::array{"--format-default", "coff"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err.find("--format-default: ") == 0);
    CHECK(exitOf(parse(std::array{"prog.asm", "--format-default", "bin"})) == 1);
    CHECK(exitOf(parse(std::array{"--format-default", "bin", "--format-default-clear"})) == 1);
    CHECK(exitOf(parse(std::array{"--pic-default", "off"})) != 0);

    // The last default cleared removes the file.
    CHECK(exitOf(parse(std::array{"--machine-default-clear", "--format-default-clear"})) == 0);
    CHECK_FALSE(folder.exists());
}

// SPEC-CLI-41
TEST_CASE("Settings: a file that can't be used stops the run, naming the key") {
    SettingsFolder const folder;
    for (auto const& [text, problem] :
         {std::pair{R"({"defaults": {"format": "coff"}})", R"("defaults": "format": )"},
          std::pair{R"({"defaults": {"colour": "on"}})", R"(unknown option "colour")"},
          std::pair{R"({"defaults": {"pic": "yes"}})", R"("pic" must be true)"},
          std::pair{R"({"schemaVersion": 3})", "written in settings file version 3"},
          std::pair{R"({"format": 1})", R"(written in settings file version 1; ptasm )"},
          std::pair{R"({"kind": "machine"})", R"("kind" is "machine", but this is read as a settings file)"},
          std::pair{R"({"defaults": {"format": "bin", "format": "elf"}})", R"("format" is written twice)"},
          std::pair{R"({"default": {}})", R"(unknown key "default")"}, std::pair{"{", "invalid JSON"}}) {
        CAPTURE(text);
        folder.write(text);
        Options const options = optionsOf(parse(std::array{"prog.asm"}));
        REQUIRE_FALSE(options.settingsProblems.empty());
        CHECK(options.settingsProblems.front().find(problem) != std::string::npos);
        CHECK(options.settingsPath == folder.file());
        // -m never reads it.
        CHECK(optionsOf(parse(std::array{"prog.asm", "-m", "RV32I", "-f", "bin"})).settingsProblems.empty());
    }
}

// SPEC-DIAG-15, SPEC-CLI-38, SPEC-CLI-42
TEST_CASE("Cli: --fatal-warnings; with -w, its own or a default's, it contradicts; --no-fatal-warnings undoes it") {
    CHECK(optionsOf(parse(std::array{"prog.asm", "-m", "RV32I", "-f", "bin", "--fatal-warnings"})).fatalWarnings);
    CHECK_FALSE(optionsOf(parse(std::array{"prog.asm", "-m", "RV32I", "-f", "bin"})).fatalWarnings);
    Parsed parsed = parse(std::array{"prog.asm", "-m", "RV32I", "-f", "bin", "-w", "--fatal-warnings"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err == "-w and --fatal-warnings contradict each other\n");

    SettingsFolder const folder;
    folder.write(R"({"defaults": {"machine": "RV32I", "format": "bin", "fatal-warnings": true}})");
    CHECK(optionsOf(parse(std::array{"prog.asm"})).fatalWarnings);
    CHECK_FALSE(optionsOf(parse(std::array{"prog.asm", "--no-fatal-warnings"})).fatalWarnings);
    parsed = parse(std::array{"prog.asm", "-w"});
    CHECK(exitOf(parsed) == 1);
    CHECK(parsed.err == "-w and --fatal-warnings contradict each other\n");
}

// SPEC-MF-95, SPEC-CLI-8
TEST_CASE("A machine file's source extensions (plan 0.3:E7.A4): -s, then settings, then the machine, then .s") {
    SettingsFolder const folder;
    const std::string base = PTASM_SOURCE_DIR;
    std::ostringstream ignored;
    Diagnostics quiet(ignored);
    const LoadedCpu rv32i = loadCpu(readJson(base + "/machines/RV32I.json"), quiet);
    const LoadedCpu amd64 = loadCpu(readJson(base + "/machines/AMD64.json"), quiet);
    CHECK(rv32i.machine.syntaxes.extensions == std::map<std::string, std::string>{{"asm", "intel"}, {"s", "intel"}});
    auto const syntaxOf = [](const Options& options, const LoadedCpu& loaded) {
        return sourceSyntax(options, loaded.machine.syntaxes);
    };
    // The machine's extensions, for a .s file without -s.
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s", "-m", "RV32I", "-f", "elf"})), rv32i) == Syntax::intel);
    // -s wins; --syntax auto leaves it to the extension.
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s", "-m", "RV32I", "-f", "elf", "-s", "att"})), rv32i) ==
          Syntax::att);
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s", "-m", "RV32I", "-f", "elf", "-s", "auto"})), rv32i) ==
          Syntax::intel);
    // Case-sensitive: .S isn't listed, so today's rule (anything but .s is Intel).
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.S", "-m", "RV32I", "-f", "elf"})), rv32i) == Syntax::intel);
    // A machine without the key keeps today's rule.
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s", "-m", "AMD64", "-f", "elf"})), amd64) == Syntax::att);
    // The settings file's syntax beats the machine's (its defaults apply only without -m).
    folder.write(R"({"kind": "settings", "schemaVersion": 2, "defaults": {"machine": "RV32I", "format": "elf", "syntax": "att"}})");
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s"})), rv32i) == Syntax::att);
    folder.write(R"({"kind": "settings", "schemaVersion": 2, "defaults": {"machine": "RV32I", "format": "elf", "syntax": "auto"}})");
    CHECK(syntaxOf(optionsOf(parse(std::array{"prog.s"})), rv32i) == Syntax::intel);
}

// SPEC-MF-95
TEST_CASE("A machine file's source extensions: one syntax each, written without the dot") {
    const std::string base = PTASM_SOURCE_DIR;
    nlohmann::json rv32i = readJson(base + "/machines/RV32I.json");
    rv32i["syntaxes"]["att"]["extensions"] = {"s"};
    std::ostringstream text;
    Diagnostics diagnostics(text);
    loadCpu(rv32i, diagnostics);
    diagnostics.flush();
    CHECK(text.str().find("syntaxes: the extension \"s\" is listed under both \"att\" and \"intel\"") !=
          std::string::npos);
    rv32i["syntaxes"]["att"]["extensions"] = {".S"};
    std::ostringstream dotted;
    Diagnostics dottedDiagnostics(dotted);
    loadCpu(rv32i, dottedDiagnostics);
    dottedDiagnostics.flush();
    CHECK(dotted.str().find("syntaxes.att: \"extensions\" must be a list of file extensions without the dot, as "
                            "\"s\"") != std::string::npos);
}

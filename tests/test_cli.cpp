#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "ptasm/assembler/Bom.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/writers/ObjectWriter.h"
#include "ptasm/cli/Cli.h"
#include "ptasm/cli/Formats.h"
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
    const Parsed parsed = parse(std::array{"prog.asm"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    const auto& options = std::get<Options>(parsed.result);
    CHECK(options.sourcePath == "prog.asm");
    CHECK(options.format == findFormat("bin"));
    CHECK(options.outputPath == "prog.bin");
    CHECK(options.syntax == Syntax::intel);
    CHECK(options.cpuPath.ends_with("/machines/my-cpu.json"));
    CHECK(options.cpuDisplayName == options.cpuPath);
    CHECK(!options.listPath.has_value());
    CHECK(!options.org.has_value());
    CHECK(options.diagnosticsFormat == DiagnosticsFormat::text);
    CHECK(options.ident); // ptasm's version in .comment (plan 0.2:E13.A5)
}

// SPEC-CLI-21
TEST_CASE("Cli: --no-ident leaves ptasm's identity out of the output") {
    const Parsed parsed = parse(std::array{"prog.asm", "-f", "elf", "--no-ident"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    CHECK(!std::get<Options>(parsed.result).ident);
}

// SPEC-CLI-10
TEST_CASE("Cli: --diagnostics-format text, json or sarif; nothing else") {
    for (auto const [name, format] : {std::pair{"text", DiagnosticsFormat::text}, std::pair{"json", DiagnosticsFormat::json},
                                      std::pair{"sarif", DiagnosticsFormat::sarif}}) {
        const Parsed parsed = parse(std::array{"prog.asm", "--diagnostics-format", name});
        REQUIRE(std::holds_alternative<Options>(parsed.result));
        CHECK(std::get<Options>(parsed.result).diagnosticsFormat == format);
    }
    const Parsed unknown = parse(std::array{"prog.asm", "--diagnostics-format=xml"});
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

    const Parsed explicitSyntax = parse(std::array{"prog.s", "-s", "intel", "-o", "out.bin", "--org", "0x100"});
    REQUIRE(std::holds_alternative<Options>(explicitSyntax.result));
    CHECK(std::get<Options>(explicitSyntax.result).syntax == Syntax::intel);
    CHECK(std::get<Options>(explicitSyntax.result).outputPath == "out.bin");
    CHECK(std::get<Options>(explicitSyntax.result).org == 0x100);
}

// SPEC-CLI-6
TEST_CASE("Cli: a bare -l or -l - means stdout, -l <path> a file") {
    const Parsed bare = parse(std::array{"prog.asm", "-l"});
    REQUIRE(std::holds_alternative<Options>(bare.result));
    CHECK(std::get<Options>(bare.result).listPath == std::string());
    const Parsed dash = parse(std::array{"prog.asm", "-l", "-"});
    REQUIRE(std::holds_alternative<Options>(dash.result));
    CHECK(std::get<Options>(dash.result).listPath == std::string());
    const Parsed file = parse(std::array{"prog.asm", "-l", "prog.lst"});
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
    CHECK(help.out.find("Output format: bin, hex, srec, or elf. Default: bin") != std::string::npos);

    const Parsed unknown = parse(std::array{"prog.asm", "-f", "coff"});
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
    const Parsed plain = parse(std::array{"prog.asm"});
    REQUIRE(std::holds_alternative<Options>(plain.result));
    CHECK_FALSE(std::get<Options>(plain.result).pic);
    const Parsed pic = parse(std::array{"prog.asm", "--pic"});
    REQUIRE(std::holds_alternative<Options>(pic.result));
    CHECK(std::get<Options>(pic.result).pic);
}

// SPEC-CLI-20
TEST_CASE("Cli: --defsym NAME=value, decimal, 0x or negative; anything else is rejected") {
    const Parsed parsed = parse(std::array{"prog.asm", "--defsym", "A=10", "--defsym", "B.x=0x7FF", "--defsym", "_c=-3"});
    REQUIRE(std::holds_alternative<Options>(parsed.result));
    using Defsyms = std::vector<std::pair<std::string, int64_t>>;
    CHECK(std::get<Options>(parsed.result).defsyms == Defsyms{{"A", 10}, {"B.x", 0x7ff}, {"_c", -3}});
    for (const char* bad : {"A", "A=", "=1", "1A=1", "A=x", "A=0x", "A=1.5", "R3=1", "pc=1", "RIP=1", "A=99999999999999999999"}) {
        CAPTURE(bad);
        const Parsed rejected = parse(std::array{"prog.asm", "--defsym", bad});
        REQUIRE(std::holds_alternative<int>(rejected.result));
        CHECK(std::get<int>(rejected.result) != 0);
        CHECK(rejected.err.find("expected NAME=value") != std::string::npos);
    }
}

// SPEC-CLI-24, SPEC-CLI-25
TEST_CASE("Cli: -MD names the rule's file after the output; -MF names it; -MF needs -MD") {
    const Parsed plain = parse(std::array{"prog.asm"});
    REQUIRE(std::holds_alternative<Options>(plain.result));
    CHECK(!std::get<Options>(plain.result).dependencyPath.has_value());
    const Parsed withMd = parse(std::array{"dir/prog.asm", "-f", "elf", "-MD"});
    REQUIRE(std::holds_alternative<Options>(withMd.result));
    CHECK(std::get<Options>(withMd.result).dependencyPath == "dir/prog.d");
    const Parsed withMf = parse(std::array{"prog.asm", "-MD", "-MF", "deps/prog.dep"});
    REQUIRE(std::holds_alternative<Options>(withMf.result));
    CHECK(std::get<Options>(withMf.result).dependencyPath == "deps/prog.dep");
    const Parsed alone = parse(std::array{"prog.asm", "-MF", "prog.dep"});
    REQUIRE(std::holds_alternative<int>(alone.result));
    CHECK(std::get<int>(alone.result) != 0);
    // With the output on stdout, there is no path to name the rule's file after.
    const Parsed toStdout = parse(std::array{"prog.asm", "-o", "-", "-MD"});
    REQUIRE(std::holds_alternative<int>(toStdout.result));
    CHECK(std::get<int>(toStdout.result) == 1);
    CHECK(toStdout.err.find("-MF names the rule's file") != std::string::npos);
    const Parsed named = parse(std::array{"prog.asm", "-o", "-", "-MD", "-MF", "-"});
    REQUIRE(std::holds_alternative<Options>(named.result));
    CHECK(std::get<Options>(named.result).dependencyPath == "-");
    // Only GCC's spellings: --MD and --MF are unknown options (plan 0.2:E14.T6).
    for (const char* spelled : {"--MD", "--MF"}) {
        const Parsed doubled = parse(std::array{"prog.asm", spelled, "deps/prog.d"});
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
    const Parsed named = parse(std::array{"prog.asm", "-m", "RV32I", "--model", "RV32I"});
    REQUIRE(std::holds_alternative<Options>(named.result));
    CHECK(std::get<Options>(named.result).model == std::optional<std::string>("RV32I"));
    const Parsed plain = parse(std::array{"prog.asm", "-m", "RV32I"});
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
    auto const tree = text.find("source tree: ");
    REQUIRE(tree != std::string::npos);
    CHECK(text.find("\n  RV32I", tree) != std::string::npos);
    CHECK(text.find("cpu_schema") == std::string::npos); // not a machine file
}

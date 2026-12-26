// ptbsp: from a board file and the processor it names, everything a
// program needs to start on that board, as files a project builds (plan
// 0.3:E6).

#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <CLI/CLI.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/MachineFiles.h"

#include "LinkerScript.h"
#include "RenodePlatform.h"
#include "StartCode.h"
#include "ptasm/util/DiagnosticsOptions.h"
#include "ptasm/util/Files.h"

namespace {

using ptasm::writeFile;

struct Options {
    std::string board; // --board: a bare name or a path
    std::string outputDir;
    std::string renodeCpu; // --renode-cpu: the CPU class of board.repl, else Renode's own
    ptasm::DiagnosticsOptions diagnostics;
};

// start.asm and board.inc, from the processor's templates, into `files`;
// a processor without them has no start-up code, which is worth a
// warning, not an error.
void addStartCode(const ptasm::BoardFiles& files, std::map<std::string, std::string>& written,
                  Diagnostics& diagnostics) {
    std::filesystem::path const from = ptbsp::startTemplatePath(files);
    std::ifstream const source(from);
    if (!source) {
        diagnostics.configWarning("no start-up code for this processor (no such file); only link.ld is written",
                                  from.string());
        return;
    }
    std::stringstream text;
    text << source.rdbuf();
    std::string code = ptbsp::startCode(files, text.str());
    std::filesystem::path const trapFrom = ptbsp::trapTemplatePath(files);
    std::ifstream const trapSource(trapFrom);
    written["board.inc"] = ptbsp::boardInclude(files, static_cast<bool>(trapSource));
    if (trapSource) {
        std::stringstream trap;
        trap << trapSource.rdbuf();
        code += ptbsp::trapCode(files, trap.str());
    } else {
        diagnostics.configWarning("no trap entry for this processor (no such file); start.asm has none",
                                  trapFrom.string());
    }
    written["start.asm"] = code;
}

// board.repl, when Renode has a CPU for the processor. A device the
// catalogue doesn't tell Renode how to model is a warning at the catalogue,
// and board.repl alone is left out: the board's other files don't need Renode.
void addRenodePlatform(const ptasm::BoardFiles& files, const std::string& cpuClass,
                       std::map<std::string, std::string>& written, Diagnostics& diagnostics) {
    std::vector<std::string> problems;
    std::string text = ptbsp::renodePlatform(files, cpuClass, problems);
    for (const std::string& problem : problems) {
        diagnostics.configWarning(problem + "; board.repl is not written", ptasm::cataloguePathFor(files.path));
    }
    if (!text.empty() && problems.empty()) {
        written["board.repl"] = std::move(text);
    }
}

// Whether `name` can be a C# class's, as board.repl names it.
bool isClassName(const std::string& name) {
    auto const letter = [](char character) {
        return std::isalpha(static_cast<unsigned char>(character)) != 0 || character == '_';
    };
    return !name.empty() && letter(name.front()) && std::ranges::all_of(name, [&](char character) {
        return letter(character) || (character >= '0' && character <= '9');
    });
}

// The board, checked, then each file ptbsp writes, into the output folder:
// none, when anything was an error (a warning, with --fatal-warnings).
int run(const Options& options, Diagnostics& diagnostics) {
    if (!options.renodeCpu.empty() && !isClassName(options.renodeCpu)) {
        diagnostics.systemError("--renode-cpu: '" + options.renodeCpu +
                                "' isn't a class name: a letter or '_', then letters, digits or '_'");
        return 1;
    }
    std::optional<ptasm::BoardFiles> const files =
        ptasm::loadBoardFiles(ptasm::resolveBoardPath(options.board), diagnostics);
    if (!files) {
        diagnostics.printFailureSummary();
        return 1;
    }
    if (std::optional<std::string> const problem = ptbsp::layoutProblem(*files)) {
        diagnostics.configError(*problem, files->path);
        diagnostics.printFailureSummary();
        return 1;
    }
    std::map<std::string, std::string> written{{"link.ld", ptbsp::linkerScript(*files)}};
    addStartCode(*files, written, diagnostics);
    addRenodePlatform(*files, options.renodeCpu, written, diagnostics);
    if (diagnostics.errorCount() > 0) {
        diagnostics.printFailureSummary();
        return 1;
    }
    std::error_code error;
    std::filesystem::create_directories(options.outputDir, error);
    if (error) {
        diagnostics.systemError("output folder '" + options.outputDir + "': " + error.message());
        return 1;
    }
    std::filesystem::path const folder(options.outputDir);
    bool all = true;
    for (const auto& [name, text] : written) {
        all = writeFile(folder / name, text, diagnostics) && all;
    }
    diagnostics.flush();
    return all ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    Diagnostics diagnostics(std::cerr, "ptbsp");
    try {
        CLI::App app{"ptbsp -- board support from a board file: what a program needs to start on the board"};
        Options options;
        app.add_option("--board", options.board,
                       "The board file: a bare name, looked up as <name>.board.json as ptasm's -m names are, or a "
                       "path")
            ->required();
        app.add_option("--renode-cpu", options.renodeCpu,
                       "The Renode CPU class board.repl names, as one ptsim renode generates, instead of Renode's own");
        app.add_option("-o,--output", options.outputDir, "The folder the files are written into")->required();
        ptasm::addDiagnosticsOptions(app, options.diagnostics);
        app.set_version_flag("--version", std::string("ptbsp ") + PTASM_VERSION, "Print the version, then exit.");
        try {
            app.parse(argc, argv);
        } catch (const CLI::ParseError& problem) {
            return app.exit(problem);
        }
        ptasm::applyDiagnosticsOptions(options.diagnostics, diagnostics);
        return run(options, diagnostics);
    } catch (const std::exception& problem) {
        diagnostics.systemError(problem.what());
        return 1;
    }
}

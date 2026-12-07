// ptbsp: from a board file and the processor it names, everything a
// program needs to start on that board, as files a project builds (plan
// 0.3:E6).

#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>

#include <CLI/CLI.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/MachineFiles.h"

#include "LinkerScript.h"
#include "StartCode.h"

namespace {

struct Options {
    std::string board; // a bare name or a path
    std::string outputDir;
};

bool writeFile(const std::filesystem::path& path, const std::string& text, Diagnostics& diagnostics) {
    std::ofstream out(path);
    out << text;
    if (!out.flush()) {
        diagnostics.systemError("'" + path.string() + "': could not be written");
        return false;
    }
    return true;
}

// start.asm, from the processor's template; a processor without one has
// no start-up code, which is worth a warning, not an error.
bool writeStartCode(const ptasm::BoardFiles& files, const std::filesystem::path& folder, Diagnostics& diagnostics) {
    std::filesystem::path const from = ptbsp::startTemplatePath(files);
    std::ifstream const source(from);
    if (!source) {
        diagnostics.configWarning("no start-up code for this processor (no such file); only link.ld is written",
                                  from.string());
        return true;
    }
    std::stringstream text;
    text << source.rdbuf();
    std::string code = ptbsp::startCode(files, text.str());
    std::filesystem::path const trapFrom = ptbsp::trapTemplatePath(files);
    std::ifstream const trapSource(trapFrom);
    if (!writeFile(folder / "board.inc", ptbsp::boardInclude(files, static_cast<bool>(trapSource)), diagnostics)) {
        return false;
    }
    if (trapSource) {
        std::stringstream trap;
        trap << trapSource.rdbuf();
        code += ptbsp::trapCode(files, trap.str());
    } else {
        diagnostics.configWarning("no trap entry for this processor (no such file); start.asm has none",
                                  trapFrom.string());
    }
    return writeFile(folder / "start.asm", code, diagnostics);
}

// The board, checked, then each file ptbsp writes, into the output folder.
int run(const Options& options, Diagnostics& diagnostics) {
    std::optional<ptasm::BoardFiles> const files =
        ptasm::loadBoardFiles(ptasm::resolveBoardPath(options.board), diagnostics);
    if (!files) {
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
    bool const written = writeFile(folder / "link.ld", ptbsp::linkerScript(*files), diagnostics) &&
                         writeStartCode(*files, folder, diagnostics);
    diagnostics.flush();
    return written ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    Diagnostics diagnostics(std::cerr, "ptbsp");
    try {
        CLI::App app{"ptbsp -- board support from a board file: what a program needs to start on the board"};
        Options options;
        app.add_option("BOARD", options.board,
                       "The board file: a bare name, looked up as <name>.board.json as ptasm's -m names are, or a "
                       "path")
            ->required();
        app.add_option("-o,--output", options.outputDir, "The folder the files are written into")->required();
        app.set_version_flag("--version", std::string("ptbsp ") + PTASM_VERSION, "Print the version, then exit.");
        try {
            app.parse(argc, argv);
        } catch (const CLI::ParseError& problem) {
            return app.exit(problem);
        }
        return run(options, diagnostics);
    } catch (const std::exception& problem) {
        diagnostics.systemError(problem.what());
        return 1;
    }
}

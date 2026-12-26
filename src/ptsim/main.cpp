// ptsim: emulator models from the machine file (plan 0.3:E18). `ptsim
// qemu` writes a QEMU target's files: the decoder, the translator and the
// CPU state.

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iostream>
#include <map>
#include <cctype>
#include <optional>
#include <string>
#include <utility>
#include <system_error>

#include <CLI/CLI.hpp>

#include "Problem.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/MachineFiles.h"
#include "ptasm/cpu/SystemFile.h"

#include "DecodeTree.h"
#include "QemuTarget.h"
#include "ptasm/util/DiagnosticsOptions.h"
#include "ptasm/util/Files.h"

namespace {

using ptasm::writeFile;

struct Options {
    std::string machine; // -m: a bare name or a path
    std::string model; // --model; empty for the file's globals
    std::string board; // --board: a bare name or a path; empty for none
    std::string outputDir;
    std::string name; // --name: QEMU's name for the target; empty for the CPU's, with "a"
    ptasm::DiagnosticsOptions diagnostics;
};

// Whether two paths name the same file, once both exist.
bool sameFile(const std::string& left, const std::string& right) {
    std::error_code error;
    return std::filesystem::equivalent(left, right, error) && !error;
}

// What a target is made from: the machine file (-m's, else the board's),
// loaded, and the board, when given.
struct Inputs {
    std::string machinePath;
    LoadedCpu cpu;
    std::optional<ptasm::BoardFiles> board;
};

// The inputs, checked; nothing, with each problem reported, when one isn't
// usable or -m and the board disagree.
std::optional<Inputs> loadInputs(const Options& options, Diagnostics& diagnostics) {
    std::optional<ptasm::BoardFiles> board;
    if (!options.board.empty()) {
        board = ptasm::loadBoardFiles(ptasm::resolveBoardPath(options.board), diagnostics);
        if (!board) {
            return std::nullopt;
        }
        if (options.machine.empty()) {
            return Inputs{.machinePath = board->cpuPath, .cpu = board->cpu, .board = std::move(board)};
        }
    }
    std::string const machinePath = ptasm::resolveMachinePath(options.machine);
    if (board && options.model.empty() && sameFile(board->cpuPath, machinePath)) {
        return Inputs{.machinePath = machinePath, .cpu = board->cpu, .board = std::move(board)}; // the board's model
    }
    std::optional<LoadedCpu> cpu = loadCpuFile(
        machinePath, diagnostics, options.model.empty() ? std::nullopt : std::optional<std::string>(options.model));
    if (!cpu || diagnostics.errorCount() > 0) {
        return std::nullopt;
    }
    if (board && !sameFile(board->cpuPath, machinePath)) {
        diagnostics.configError("the board's machine is " + board->cpuPath + ", not -m's " + machinePath,
                                board->path);
        return std::nullopt;
    }
    return Inputs{.machinePath = machinePath, .cpu = std::move(*cpu), .board = std::move(board)};
}

// The file a problem is in: the machine file, its system file, the board,
// or the board's device catalogue.
std::string inputPath(ptsim::InFile file, const std::string& machinePath,
                      const std::optional<ptasm::BoardFiles>& board) {
    switch (file) {
    case ptsim::InFile::system:
        return ptasm::systemPathFor(machinePath);
    case ptsim::InFile::board:
        return board ? board->path : machinePath;
    case ptsim::InFile::devices:
        return board ? ptasm::cataloguePathFor(board->path) : machinePath;
    case ptsim::InFile::machine:
        break;
    }
    return machinePath;
}

// Whether `name` can begin the C names the target's files are made of.
bool isTargetName(const std::string& name) {
    auto const letter = [](char character) { return std::isalpha(static_cast<unsigned char>(character)) != 0; };
    return !name.empty() && letter(name.front()) &&
           std::ranges::all_of(name, [&](char character) {
               return letter(character) || (character >= '0' && character <= '9') || character == '_';
           });
}

// The inputs, checked; then the target's files, into the output folder:
// none, when anything was an error (a warning, with --fatal-warnings).
int runTarget(const Options& options, Diagnostics& diagnostics, bool renode) {
    std::optional<Inputs> inputs = loadInputs(options, diagnostics);
    if (!inputs) {
        diagnostics.printFailureSummary();
        return 1;
    }
    std::string const& machinePath = inputs->machinePath;
    const LoadedCpu* cpu = &inputs->cpu;
    const std::optional<ptasm::BoardFiles>& board = inputs->board;
    std::string const source = std::filesystem::path(machinePath).filename().string();
    std::string name = options.name;
    if (name.empty()) {
        for (char const letter : cpu->machine.cpuName) {
            name += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        }
        name += 'a';
    }
    if (!isTargetName(name)) {
        diagnostics.systemError("the target's name '" + name + "' must be a letter, then letters, digits or '_'" +
                                (options.name.empty() ? ": give --name" : ""));
        return 1;
    }
    std::optional<ptasm::System> system;
    if (std::filesystem::exists(ptasm::systemPathFor(machinePath))) {
        system = ptasm::loadSystemFile(machinePath, *cpu, diagnostics);
        if (!system) {
            diagnostics.printFailureSummary();
            return 1;
        }
    }
    ptsim::Problems problems;
    std::map<std::string, std::string> files;
    files = ptsim::decodeTrees(*cpu, source, problems);
    ptsim::QemuTarget const target = ptsim::qemuTarget(*cpu, system, name, source, problems);
    if (renode) {
        ptsim::mergeNew(files, ptsim::renodeFiles(target, problems), "file", problems);
    } else {
        files["translate.c"] = ptsim::translateC(target, problems);
        ptsim::mergeNew(files, ptsim::cpuFiles(target, problems), "file", problems);
        ptsim::mergeNew(files, ptsim::configFiles(target), "file", problems);
        if (board) {
            ptsim::mergeNew(files, ptsim::boardFiles(target, *board, problems), "file", problems);
        }
    }
    if (problems.empty()) { // a target refused leaves markers unfilled: no cascade
        ptsim::checkFilled(files, problems);
    }
    for (const ptsim::Problem& problem : problems) {
        diagnostics.configError(problem.message, inputPath(problem.file, machinePath, board));
    }
    if (!problems.empty() || diagnostics.errorCount() > 0) {
        diagnostics.printFailureSummary();
        return 1;
    }
    std::error_code error;
    std::filesystem::create_directories(options.outputDir, error);
    if (error) {
        diagnostics.systemError("output folder '" + options.outputDir + "': " + error.message());
        return 1;
    }
    bool written = true;
    for (const auto& [file, text] : files) {
        std::filesystem::path const path = std::filesystem::path(options.outputDir) / file;
        std::filesystem::create_directories(path.parent_path(), error);
        written = !error && writeFile(path, text, diagnostics) && written;
    }
    diagnostics.flush();
    return written ? 0 : 1;
}

} // namespace

int main(int argc, char* argv[]) {
    Diagnostics diagnostics(std::cerr, "ptsim");
    try {
        CLI::App app{"ptsim -- emulator models from a machine file"};
        app.require_subcommand(1);
        app.set_version_flag("--version", std::string("ptsim ") + PTASM_VERSION, "Print the version, then exit.");
        Options options;
        CLI::App* qemu = app.add_subcommand("qemu", "Write a QEMU target's files: its decoder, translator and CPU state");
        qemu->add_option("-m,--machine", options.machine,
                         "The machine file: a bare name, looked up as ptasm's -m names are, or a path; with "
                         "--board, the board's unless given");
        CLI::Option const* model =
            qemu->add_option("--model", options.model, "The machine file's model to apply, as ptasm's --model");
        qemu->add_option("--board", options.board,
                         "A board file, which names its machine (-m's, when -m is given): a bare name, as ptbsp's, "
                         "or a path");
        ptasm::addDiagnosticsOptions(*qemu, options.diagnostics);
        qemu->add_option("-o,--output", options.outputDir, "The target's folder, made if it isn't there")
            ->required();
        qemu->add_option("--name", options.name,
                         "QEMU's name for the target (target/NAME, qemu-system-NAME); by default the CPU's name, "
                         "in lower case, with \"a\"");
        CLI::App* renodeCommand = app.add_subcommand(
            "renode", "Write a Renode CPU's tlib target: its decoder, translator and CPU state");
        renodeCommand->add_option("-m,--machine", options.machine, "The machine file: a bare name, looked up as ptasm's -m names are, or a path")
            ->required();
        renodeCommand->add_option("--model", options.model, "The machine file's model to apply, as ptasm's --model");
        ptasm::addDiagnosticsOptions(*renodeCommand, options.diagnostics);
        renodeCommand->add_option("-o,--output", options.outputDir, "The target's folder, made if it isn't there")
            ->required();
        renodeCommand->add_option("--name", options.name,
                                  "tlib's name for the target (its arch/NAME, translate-NAME-le.so); by default the "
                                  "CPU's name, in lower case, with \"a\"");
        try {
            app.parse(argc, argv);
        } catch (const CLI::ParseError& problem) {
            return app.exit(problem);
        }
        ptasm::applyDiagnosticsOptions(options.diagnostics, diagnostics);
        if (options.machine.empty() && options.board.empty()) {
            diagnostics.systemError("qemu: -m or --board names the machine file");
            return 1;
        }
        if (options.machine.empty() && model->count() > 0) {
            diagnostics.systemError("qemu: --model applies to -m's machine file; a board gives its own \"model\"");
            return 1;
        }
        return runTarget(options, diagnostics, renodeCommand->parsed());
    } catch (const std::exception& problem) {
        diagnostics.systemError(problem.what());
        return 1;
    }
}

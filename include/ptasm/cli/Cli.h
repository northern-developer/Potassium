#pragma once
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "ptasm/cpu/MachineFiles.h"
#include "ptasm/cli/Formats.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/Syntax.h"
#include "ptasm/cpu/FileKind.h"
#include "ptasm/cpu/Machine.h"

// A run's settings, resolved and checked: every default applied, every
// path worked out. Nothing past main sees this; each part of the program
// is handed only the values it needs.
struct Options {
	std::string sourcePath;
	std::string cpuPath;        // the machine file -m resolved to
	std::string cpuDisplayName; // how messages name it: "-m SAP-1 (.../machines/SAP-1.json)"
	std::optional<std::string> model; // --model: applied in place of the file's "defaultModel"
	const OutputFormat* format = nullptr; // never null once parsed
	std::string outputPath;
	// -l: nothing without it, "" for a bare -l (stdout), else the file.
	std::optional<std::string> listPath;
	Syntax syntax = Syntax::intel; // -s or the settings', else from the extension alone (.s AT&T)
	bool syntaxGiven = false;      // -s or the settings file chose it; else the machine's extensions may (sourceSyntax)
	std::optional<int64_t> org;
	bool verbose = false;
	bool warnOnly = false;
	bool fatalWarnings = false; // --fatal-warnings: every warning an error
	DiagnosticsFormat diagnosticsFormat = DiagnosticsFormat::text;
	bool isa = false;
	bool origins = false;     // -I --origins: where each instruction was defined and changed
	bool semantics = false;   // -I --semantics: each form's semantics and worked-out facts
	bool dumpMachine = false; // --dump-machine: the machine file as loaded, as JSON
	bool checkSystem = false; // --check-system: check -m's system file, then exit
	std::string checkBoardPath; // --check-board: the board file to check, then exit; empty without it
	bool dumpForms = false;   // --dump-forms: every form as expanded, as JSON
	std::string tidyPath; // --tidy-machine, --tidy-system, --tidy-board: the file to print tidied; empty without
	ptasm::FileKind tidyKind = ptasm::FileKind::machine; // and which of the three gave it
	bool pad = false;
	bool debug = false; // -g
	bool pic = false;   // --pic: position-independent code (plan 0.2:E2.A5)
	bool ident = true;  // ptasm's version in -f elf's .comment; --no-ident leaves it out
	// --defsym NAME=value, in the order given.
	std::vector<std::pair<std::string, int64_t>> defsyms;
	std::vector<std::string> includeDirs; // --include-dir, in order
	bool listMachines = false;
	// -MD: the make rule's file (-MF, or the output's path with ".d").
	std::optional<std::string> dependencyPath;
	// The settings file the run's defaults came from (plan 0.3:E7.T1), and
	// each default used, as "-f elf"; or the file's problems, when it can't
	// be used, which stop the run.
	std::string settingsPath;
	std::vector<std::string> defaultsUsed;
	std::vector<std::string> settingsProblems;
};

using ptasm::MachineFolder;
using ptasm::machineFolders;

// --list-machines: each folder in lookup order, then the machine files in
// it with their cpuName; a name an earlier folder already has is shadowed.
void listMachines(std::ostream& out);

// The syntax the source is read in (plan 0.3:E7.A4): -s or the settings
// file's, else the machine file's syntax for the source's extension, else
// .s's AT&T and anything else's Intel.
[[nodiscard]] Syntax sourceSyntax(const Options& options, const SyntaxTables& tables);

// The command line. Knows nothing about assembling.
class Cli {
public:
	// Where --help and parse errors print (std::cout and std::cerr in main).
	Cli(std::ostream& out, std::ostream& err) // NOLINT(bugprone-easily-swappable-parameters) -- out then err, as std::cout/std::cerr
		: out(&out), err(&err) {}

	// The run's options, or the exit code when the run ends here: --help
	// (0), a bad flag or value, or no source file without -I (1), each
	// after printing what the user needs to see; --show-defaults, and a run
	// that changes the settings file, also end here. main returns the code
	// at once.
	[[nodiscard]] std::variant<Options, int> parse(int argc, const char* const* argv) const;

private:
	std::ostream* out;
	std::ostream* err;
};

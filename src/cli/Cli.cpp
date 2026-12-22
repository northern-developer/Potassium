#include "ptasm/cli/Cli.h"
#include "ptasm/cpu/FileKind.h"
#include "ptasm/cli/Formats.h"
#include "ptasm/cli/Identity.h"
#include "ptasm/cli/Settings.h"
#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/MachineFile.h"
#include "ptasm/cpu/MachineFiles.h"
#include "ptasm/assembler/Syntax.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <map>
#include <ostream>
#include <ranges>
#include <regex>
#include <sstream>
#include <span>
#include <stdexcept>
#include <utility>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ios>
#include <cstdlib>
#include <optional>
#include <string>
#include <system_error>
#include <variant>
#include <vector>

#ifndef PTASM_SOURCE_DIR
#define PTASM_SOURCE_DIR "."
#endif

namespace {

// The flags as CLI11 fills them, before anything is resolved.
struct RawOptions {
    std::string sourcePath;
    std::string machine;
    std::optional<std::string> model;
    std::string format;
    std::string output;
    std::string list;
    std::string syntax;
    std::optional<int64_t> org;
    bool verbose = false;
    bool warnOnly = false;
    bool fatalWarnings = false;
    bool noFatalWarnings = false;
    std::string diagnosticsFormat = "text";
    bool isa = false;
    bool origins = false;
    bool semantics = false;
    bool dumpMachine = false;
    bool checkSystem = false;
    std::string checkBoard;
    bool dumpForms = false;
    std::string tidyMachine;
    std::string tidySystem;
    std::string tidyBoard;
    bool pad = false;
    bool debug = false;
    bool pic = false;
    bool noIdent = false;
    std::vector<std::string> defsyms;
    std::vector<std::string> includeDirs;
    bool listMachines = false;
    bool dependencies = false;
    std::string dependencyFile;
    bool noSettings = false;
    bool showDefaults = false;
    // The opposites (plan 0.3:E7.T1): each undoes a default.
    bool noOrg = false;
    bool noPad = false;
    bool noPic = false;
    bool g0 = false;
    bool ident = false;
    bool noWarn = false;
    bool noVerbose = false;
    bool noDependencies = false;
    bool noDefsym = false;
    bool noIncludeDir = false;
    // --<option>-default and --<option>-default-clear, by the option's key.
    std::map<std::string, std::vector<std::string>> setDefault;
    std::map<std::string, bool> clearDefault;
};

// Whether one of --tidy-machine, --tidy-system and --tidy-board is given.
bool tidies(const RawOptions& raw) {
    return !raw.tidyMachine.empty() || !raw.tidySystem.empty() || !raw.tidyBoard.empty();
}

// The options CLI11 registered for each key of settingSpecs(): the option
// itself, its opposite, and its -default forms.
struct Registered {
    std::map<std::string, CLI::Option*> option;
    std::map<std::string, CLI::Option*> opposite;
    std::map<std::string, CLI::Option*> setDefault;
    std::map<std::string, CLI::Option*> clearDefault;
    CLI::Option* list = nullptr;
};

// --defsym's NAME=value: a name as the source spells one (not R<n> or PC,
// which are registers), and a decimal or 0x number, optionally negative.
std::optional<std::pair<std::string, int64_t>> parseDefsym(const std::string& text) {
    static const std::regex kForm(R"(([_A-Za-z][_A-Za-z0-9.$]*)=(-?)(0[xX][0-9A-Fa-f]+|[0-9]+))");
    static const std::regex kRegister(R"([Rr][0-9]+|[Pp][Cc]|[Rr][Ii][Pp])");
    std::smatch match;
    if (!std::regex_match(text, match, kForm) || std::regex_match(match.str(1), kRegister)) {
        return std::nullopt;
    }
    std::string const digits = match.str(3);
    bool const hex = digits.size() > 1 && (digits[1] == 'x' || digits[1] == 'X');
    uint64_t magnitude = 0;
    try {
        constexpr int kHex = 16;
        constexpr int kDecimal = 10;
        magnitude = std::stoull(digits.substr(hex ? 2 : 0), nullptr, hex ? kHex : kDecimal);
    } catch (const std::out_of_range&) {
        return std::nullopt;
    }
    auto const value = static_cast<int64_t>(magnitude); // wraps like a 64-bit .EQU value
    return std::pair{match.str(1), match.str(2) == "-" ? -value : value};
}

// Which grammar reads the source: an explicit -s wins; otherwise ".s"
// (the GNU assembler's AT&T extension) means AT&T, anything else Intel.
Syntax resolveSyntax(const std::string& syntaxFlag, const std::filesystem::path& source) {
    if (!syntaxFlag.empty() && syntaxFlag != "auto") {
        return syntaxFlag == "att" ? Syntax::att : Syntax::intel;
    }
    return source.extension() == ".s" ? Syntax::att : Syntax::intel;
}

// How the machine file is named in messages: a bare -m name also shows what
// it resolved to, e.g. "-m SAP-1 (.../machines/SAP-1.json)".
std::string cpuDisplayName(const std::string& machine, const std::string& cpuPath) {
    if (machine.empty() || machine == cpuPath) {
        return cpuPath;
    }
    return "-m " + machine + " (" + cpuPath + ")";
}

// -o's default: the source's own path, its extension replaced by the
// format's.
std::string deriveOutputPath(const std::string& sourcePath, const OutputFormat& format) {
    std::filesystem::path path(sourcePath);
    path.replace_extension(std::string(format.extension));
    return path.string();
}

// "bin, hex, srec, or elf", from the format table.
std::string formatList() {
    std::string text;
    auto const formats = outputFormats();
    for (size_t i = 0; i < formats.size(); ++i) {
        if (i > 0) {
            text += i + 1 == formats.size() ? ", or " : ", ";
        }
        text += formats[i].name;
    }
    return text;
}

std::vector<std::string> formatNames() {
    std::vector<std::string> names;
    for (const OutputFormat& format : outputFormats()) {
        names.emplace_back(format.name);
    }
    return names;
}

// The options whose repeats build a list; any other option given twice is
// an error.
bool isListOption(const CLI::Option& option) {
    return option.check_lname("defsym") || option.check_lname("include-dir") ||
           option.check_lname("defsym-default") || option.check_lname("include-dir-default");
}

void addOptions(CLI::App& app, RawOptions& raw, Registered& registered) {
    // A repeat is reported by checkRepeats, with the option's name.
    app.option_defaults()->multi_option_policy(CLI::MultiOptionPolicy::TakeLast);
    auto& option = registered.option;
    auto& opposite = registered.opposite;
    app.add_option("source", raw.sourcePath, "Path to the .asm source file");
    option["machine"] = app.add_option(
        "-m,--machine", raw.machine,
        "The machine file: a bare name, looked up as <name>.json in $PTASM_MACHINES, the installed "
        "share/ptasm/machines, then the source tree's machines/; or a path. Required, unless the settings file "
        "gives a default");
    option["model"] = app.add_option("--model", raw.model,
                                     "The machine file's model to apply in place of its \"defaultModel\" (the "
                                     "file's cpuName for its globals alone; default: the defaultModel itself); an "
                                     "instruction from another model is then unknown");
    option["format"] = app.add_option("-f,--format", raw.format,
                                      "Output format: " + formatList() +
                                          ". Required to assemble, unless the settings file gives a default")
                           ->check(CLI::IsMember(formatNames()));
    app.add_option("-o,--output", raw.output,
                   "Destination path/filename for the compiled artifact "
                   "(default: source's own path, extension replaced to match --format; - for stdout)");
    registered.list = app.add_option("-l,--list", raw.list,
                                     "Destination path for a side-by-side hex-address/mnemonic listing "
                                     "(a bare -l, or -l -, prints the listing to stdout instead)")
                          ->expected(0, 1);
    option["org"] = app.add_option(
        "--org", raw.org, "Overrides the initial Program Counter (PC) start address (decimal or 0x-prefixed hex)");
    opposite["org"] = app.add_flag("--no-org", raw.noOrg, "The source's own .ORG addresses, not --org's default");
    option["syntax"] = app.add_option("-s,--syntax", raw.syntax,
                                      "Source syntax: intel, att, or auto (the default: from the source file's "
                                      "extension -- as the machine file lists it, else .s means att and "
                                      "anything else means intel)")
                           ->check(CLI::IsMember({"intel", "att", "auto"}));
    option["warn"] = app.add_flag("-w,--warn", raw.warnOnly,
                                  "Report machine file problems, and source lines the machine file has no rule for, as "
                                  "warnings instead of errors (useful while developing a machine file)");
    opposite["warn"] = app.add_flag("--no-warn", raw.noWarn, "Undoes -w's default");
    option["fatal-warnings"] = app.add_flag("--fatal-warnings", raw.fatalWarnings,
                                            "Every warning is an error: nothing is written and the run exits 1 (GNU "
                                            "as's option; with -w, an error)");
    opposite["fatal-warnings"] =
        app.add_flag("--no-fatal-warnings", raw.noFatalWarnings, "Undoes --fatal-warnings' default");
    option["diagnostics-format"] =
        app.add_option("--diagnostics-format", raw.diagnosticsFormat,
                       "How warnings and errors are written: text (the default), json (one object per line) or "
                       "sarif (one SARIF 2.1.0 log)")
            ->check(CLI::IsMember({"text", "json", "sarif"}));
    option["verbose"] = app.add_flag(
        "-v,--verbose", raw.verbose,
        "Print internal debug traces (source-line echoes, rule resolution, bit construction, raw byte dumps)");
    opposite["verbose"] = app.add_flag("--no-verbose", raw.noVerbose, "Undoes -v's default");
    app.add_flag("-I,--isa", raw.isa,
                 "List every supported mnemonic/addressing-mode combination for -m's CPU config, then exit "
                 "(no source file needed)");
    app.add_flag("--semantics", raw.semantics,
                 "With -I: each form's semantics and what ptasm works out from them (registers read and written, "
                 "operand roles, control flow, memory, side effects, commutes)");
    app.add_flag("--origins", raw.origins,
                 "With -I: each form with the machine file (and model) that defined it, and every file that "
                 "changed or removed it");
    app.add_flag("--dump-machine", raw.dumpMachine,
                 "Print -m's machine file as loaded (includes merged, its model applied) as JSON, then exit");
    app.add_flag("--check-system", raw.checkSystem,
                 "Check -m's system file (<machine>.system.json beside it: registers, exceptions, privilege) "
                 "against the machine file, then exit");
    app.add_option("--check-board", raw.checkBoard,
                   "Check a board file (a bare name, looked up as <name>.board.json as -m's are, or a path) against "
                   "its processor's machine and system files and the device catalogue beside it, then exit; it "
                   "names its processor, so no -m");
    app.add_flag("--dump-forms", raw.dumpForms,
                 "Print every instruction form of -m's machine file as ptasm expanded it (fields, fixed values, "
                 "semantics), as JSON, then exit");
    app.add_option("--tidy-machine", raw.tidyMachine,
                   "Print a machine file (a bare name as for -m, or a path) with every operand pattern in its "
                   "standard spelling and the JSON laid out one way, at schema version 2 (a version-1 file "
                   "rewritten), then exit; the file itself is never changed");
    app.add_option("--tidy-system", raw.tidySystem,
                   "Print a system file (a CPU's bare name, as for -m, or a path) at schema version 2 (a version-1 "
                   "file rewritten) with the JSON laid out one way, then exit; the file itself is never changed");
    app.add_option("--tidy-board", raw.tidyBoard,
                   "Print a board file (a bare name as for --check-board, or a path) or the device catalogue (its "
                   "path) at schema version 2 (a version-1 file rewritten) with the JSON laid out one way, then "
                   "exit; the file itself is never changed");
    option["defsym"] =
        app.add_option("--defsym", raw.defsyms,
                       "Define a constant, as .EQU does: NAME=value, value a decimal or 0x number (repeatable)")
            ->multi_option_policy(CLI::MultiOptionPolicy::TakeAll)
            ->check([](const std::string& text) {
                return parseDefsym(text) ? std::string()
                                         : "'" + text + "': expected NAME=value, NAME not a register and the value "
                                                        "a decimal or 0x number";
            });
    opposite["defsym"] = app.add_flag("--no-defsym", raw.noDefsym, "No constants from --defsym's default");
    option["include-dir"] =
        app.add_option("--include-dir", raw.includeDirs,
                       "Where .include looks for a file after the current directory, in the order given "
                       "(repeatable; GNU as's -I, which is --isa here)")
            ->multi_option_policy(CLI::MultiOptionPolicy::TakeAll);
    opposite["include-dir"] =
        app.add_flag("--no-include-dir", raw.noIncludeDir, "No folders from --include-dir's default");
    option["g"] = app.add_flag("-g", raw.debug, "-f elf only: add DWARF 5 source-line information, for debuggers");
    opposite["g"] = app.add_flag("--g0", raw.g0, "-g0: no debug information (undoes -g's default)");
    option["pic"] = app.add_flag("--pic", raw.pic,
                                 "Position-independent code from the first line, as .option pic sets it until "
                                 ".option nopic: pseudo-instructions the machine file writes for it (RISC-V's la "
                                 "through the GOT)");
    opposite["pic"] = app.add_flag("--no-pic", raw.noPic, "Undoes --pic's default");
    option["no-ident"] = app.add_flag("--no-ident", raw.noIdent,
                                      "leave ptasm's identity out of the output: ELF's .comment, the S0 header, the "
                                      "listing (to compare with another assembler's, or a golden file)");
    opposite["no-ident"] = app.add_flag("--ident", raw.ident, "Undoes --no-ident's default");
    app.add_flag("--list-machines", raw.listMachines,
                 "List the machine files a bare -m name can find, folder by folder in lookup order, then exit");
    option["MD"] = app.add_flag("--MD", raw.dependencies, "-MD: also write the files this run read as a make rule");
    opposite["MD"] = app.add_flag("--no-MD", raw.noDependencies, "Undoes -MD's default");
    app.add_option("--MF", raw.dependencyFile,
                   "-MF: with -MD, the make rule's file (default: the output's path, ending .d; - for stdout)");
    option["pad"] = app.add_flag("-p,--pad", raw.pad,
                                 "-f bin only: zero-pad from address 0 up to the first section's own address, "
                                 "instead of starting the output there.");
    opposite["pad"] = app.add_flag("--no-pad", raw.noPad, "Undoes -p's default");
    app.add_flag("--no-settings", raw.noSettings, "Read no settings file (as when -m is given)");
    app.add_flag("--show-defaults", raw.showDefaults,
                 "Print the settings file a run without -m reads, its hash and each default, then exit");
    for (const SettingSpec& spec : settingSpecs()) {
        CLI::Option* set = app.add_option("--" + spec.key + "-default", raw.setDefault[spec.key])->group("");
        if (spec.kind == SettingKind::list) {
            set->multi_option_policy(CLI::MultiOptionPolicy::TakeAll);
        } else {
            set->expected(1);
        }
        if (spec.kind == SettingKind::flag) {
            set->check(CLI::IsMember({"on"}));
        }
        registered.setDefault[spec.key] = set;
        registered.clearDefault[spec.key] =
            app.add_flag("--" + spec.key + "-default-clear", raw.clearDefault[spec.key])->group("");
    }
    std::string keys;
    for (const SettingSpec& spec : settingSpecs()) {
        keys += keys.empty() ? "" : ", ";
        keys += spec.key;
    }
    app.footer("Settings: a run without -m takes a default for each option it leaves out from " +
               std::string(kSettingsFileName) +
               ", in the first machines folder that has one, and warns for each default it uses; -m, or "
               "--no-settings, reads no settings file.\n"
               "  --<option>-default VALUE   set an option's default (a yes/no option takes on; a list, the "
               "form's repeats)\n"
               "  --<option>-default-clear   remove it\n"
               "  for the options: " +
               keys);
    // CLI::App already registers -h/--help; set_help_flag re-registers it
    // with this description.
    app.set_help_flag("-h,--help", "Displays the Help and usage information.");
    app.set_version_flag("--version", std::string("ptasm ") + PTASM_VERSION, "Print the version, then exit.");
}

// How a message names an option CLI11 registered: GCC's -MD and -g0, as
// the command line spells them.
std::string optionName(const CLI::Option& option) {
    std::string name = option.get_name();
    if (name == "--MD" || name == "--g0" || name == "--MF") {
        name.erase(0, 1);
    }
    return name;
}

// An option given twice, or with its opposite: the command line says two
// things.
std::optional<std::string> conflict(const CLI::App& app, const Registered& registered) {
    for (const CLI::Option* option : app.get_options()) {
        if (option->count() > 1 && !isListOption(*option)) {
            return optionName(*option) + " is given more than once";
        }
    }
    for (const auto& [key, opposite] : registered.opposite) {
        const CLI::Option* own = registered.option.at(key);
        if (own->count() > 0 && opposite->count() > 0) {
            return optionName(*own) + " and " + optionName(*opposite) + " contradict each other";
        }
    }
    return std::nullopt;
}

// Whether the command line gives the option `key`, or its opposite.
bool givenOnCommandLine(const Registered& registered, const std::string& key) {
    auto const opposite = registered.opposite.find(key);
    return registered.option.at(key)->count() > 0 ||
           (opposite != registered.opposite.end() && opposite->second->count() > 0);
}

// Copies the option `key` from `from` into `to`.
void copySetting(const std::string& key, const RawOptions& from, RawOptions& to) {
    if (key == "machine") {
        to.machine = from.machine;
    } else if (key == "model") {
        to.model = from.model;
    } else if (key == "format") {
        to.format = from.format;
    } else if (key == "syntax") {
        to.syntax = from.syntax;
    } else if (key == "org") {
        to.org = from.org;
    } else if (key == "pad") {
        to.pad = from.pad;
    } else if (key == "pic") {
        to.pic = from.pic;
    } else if (key == "g") {
        to.debug = from.debug;
    } else if (key == "no-ident") {
        to.noIdent = from.noIdent;
    } else if (key == "warn") {
        to.warnOnly = from.warnOnly;
    } else if (key == "fatal-warnings") {
        to.fatalWarnings = from.fatalWarnings;
    } else if (key == "diagnostics-format") {
        to.diagnosticsFormat = from.diagnosticsFormat;
    } else if (key == "verbose") {
        to.verbose = from.verbose;
    } else if (key == "MD") {
        to.dependencies = from.dependencies;
    } else if (key == "defsym") {
        to.defsyms = from.defsyms;
    } else if (key == "include-dir") {
        to.includeDirs = from.includeDirs;
    }
}

// A default's value, read by its option as if the command line gave it:
// into `raw`, or why the option refuses it.
std::optional<std::string> readDefault(const SettingSpec& spec, const nlohmann::ordered_json& value,
                                       RawOptions& raw) {
    CLI::App app;
    RawOptions read;
    Registered registered;
    addOptions(app, read, registered);
    std::string const argument = spec.argument == "-MD" ? "--MD" : spec.argument;
    std::vector<std::string> arguments;
    if (spec.kind == SettingKind::flag) {
        arguments.push_back(argument);
    } else if (spec.kind == SettingKind::list) {
        for (const auto& item : value) {
            arguments.push_back(argument);
            arguments.push_back(item.get<std::string>());
        }
    } else {
        arguments.push_back(argument);
        arguments.push_back(value.get<std::string>());
    }
    std::ranges::reverse(arguments); // CLI11 takes them last first
    try {
        app.parse(arguments);
    } catch (const CLI::ParseError& error) {
        return std::string(error.what());
    }
    copySetting(spec.key, read, raw);
    return std::nullopt;
}

// Where a run that changes the settings writes them: the file in use, or a
// new one in $PTASM_MACHINES; never the installed folder, which belongs to
// the package and every project on the machine.
std::variant<std::string, std::string> settingsTarget(const std::optional<SettingsLocation>& found) {
    if (found && found->folderLabel != "installed") {
        return std::variant<std::string, std::string>(std::in_place_index<0>, found->path);
    }
    std::string const why = found ? "the settings in use, " + found->path + ", are the installed package's"
                                  : "there is no settings file yet";
    for (const MachineFolder& folder : machineFolders()) {
        if (folder.label == "$PTASM_MACHINES") {
            return std::variant<std::string, std::string>(
                std::in_place_index<0>, (std::filesystem::path(folder.path) / kSettingsFileName).string());
        }
    }
    return std::variant<std::string, std::string>(
        std::in_place_index<1>, why + ", and $PTASM_MACHINES isn't set: set it to the folder for your settings");
}

// --show-defaults, and what a run that changes the settings prints after:
// the hash cut as the identity cuts the machine's.
void showSettings(std::ostream& out, const SettingsFile& file) {
    constexpr size_t kShownHashDigits = 16;
    out << file.path << " sha256:" << file.sha256.substr(0, kShownHashDigits) << '\n';
    if (file.defaults.empty()) {
        out << "  (no defaults)\n";
    }
    for (const auto& [key, value] : file.defaults.items()) {
        out << "  " << findSettingSpec(key)->option << ' ' << shownDefault(value) << '\n';
    }
}

// The value a --<option>-default form gave, as the settings file writes it.
nlohmann::ordered_json defaultValue(const SettingSpec& spec, const std::vector<std::string>& given) {
    switch (spec.kind) {
    case SettingKind::flag:
        return true;
    case SettingKind::list:
        return given;
    case SettingKind::value:
        break;
    }
    return given.front();
}

// Each --<option>-default and -default-clear applied to `defaults`; false,
// after saying why, when one contradicts itself or its value is refused.
bool applyChanges(const RawOptions& raw, const Registered& registered, nlohmann::ordered_json& defaults,
                  std::ostream& err) {
    for (const SettingSpec& spec : settingSpecs()) {
        bool const set = registered.setDefault.at(spec.key)->count() > 0;
        bool const clear = registered.clearDefault.at(spec.key)->count() > 0;
        if (set && clear) {
            err << "--" << spec.key << "-default and --" << spec.key << "-default-clear contradict each other\n";
            return false;
        }
        if (clear) {
            defaults.erase(spec.key);
        } else if (set) {
            nlohmann::ordered_json const value = defaultValue(spec, raw.setDefault.at(spec.key));
            RawOptions unused;
            if (auto const refused = readDefault(spec, value, unused)) {
                err << "--" << spec.key << "-default: " << *refused << '\n';
                return false;
            }
            defaults[spec.key] = value;
        }
    }
    return true;
}

// Writes `defaults` to `path`, in settingSpecs()' order, then shows them;
// with none left, the file is removed.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- out then err, as std::cout/std::cerr
int writeSettings(const std::string& path, const nlohmann::ordered_json& defaults, std::ostream& out,
                  std::ostream& err) {
    nlohmann::ordered_json ordered = nlohmann::ordered_json::object();
    for (const SettingSpec& spec : settingSpecs()) {
        if (defaults.contains(spec.key)) {
            ordered[spec.key] = defaults.at(spec.key);
        }
    }
    std::error_code error;
    if (ordered.empty()) {
        std::filesystem::remove(path, error);
        out << path << ": removed, as it has no defaults left\n";
        return error ? 1 : 0;
    }
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), error);
    std::string const text = settingsText(ordered);
    {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (!stream.is_open() || !(stream << text) || !stream.flush()) {
            err << "ptasm: error: settings file '" << path << "' could not be written\n";
            return 1;
        }
    }
    showSettings(out, SettingsFile{.path = path, .defaults = ordered, .sha256 = sha256Hex(text)});
    return 0;
}

// --<option>-default and --<option>-default-clear: the file changed, then
// shown. No object is written.
int changeSettings(const RawOptions& raw, const Registered& registered, std::ostream& out, std::ostream& err) {
    if (!raw.sourcePath.empty()) {
        err << "a run that changes the settings assembles nothing: leave out the source file\n";
        return 1;
    }
    std::optional<SettingsLocation> const found = findSettings();
    nlohmann::ordered_json defaults = nlohmann::ordered_json::object();
    if (found) {
        std::vector<std::string> problems;
        std::optional<SettingsFile> const file = readSettings(found->path, problems);
        if (!file) {
            for (const std::string& problem : problems) {
                err << found->path << ": error: " << problem << '\n';
            }
            return 1;
        }
        defaults = file->defaults;
    }
    auto const target = settingsTarget(found);
    if (target.index() == 1) {
        err << "ptasm: error: can't change the settings: " << std::get<1>(target) << '\n';
        return 1;
    }
    if (!applyChanges(raw, registered, defaults, err)) {
        return 1;
    }
    return writeSettings(std::get<0>(target), defaults, out, err);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- out then err, as std::cout/std::cerr
int showDefaults(std::ostream& out, std::ostream& err) {
    std::optional<SettingsLocation> const found = findSettings();
    if (!found) {
        out << "no settings file: none of the machines folders has " << kSettingsFileName << '\n';
        for (const MachineFolder& folder : machineFolders()) {
            out << "  " << folder.label << ": " << folder.path << '\n';
        }
        return 0;
    }
    std::vector<std::string> problems;
    std::optional<SettingsFile> const file = readSettings(found->path, problems);
    if (!file) {
        for (const std::string& problem : problems) {
            err << found->path << ": error: " << problem << '\n';
        }
        return 1;
    }
    showSettings(out, *file);
    return 0;
}

// The settings file's defaults for every option the command line leaves
// out, into `raw` (plan 0.3:E7.T1). `all` false: only the machine and
// model, for a run that prints the machine and exits.
void applySettings(RawOptions& raw, const Registered& registered, bool all, Options& options) {
    std::optional<SettingsLocation> const found = findSettings();
    if (!found) {
        return;
    }
    options.settingsPath = found->path;
    std::optional<SettingsFile> const file = readSettings(found->path, options.settingsProblems);
    if (!file) {
        return;
    }
    for (const auto& [key, value] : file->defaults.items()) {
        if ((!all && key != "machine" && key != "model") || givenOnCommandLine(registered, key)) {
            continue;
        }
        const SettingSpec& spec = *findSettingSpec(key);
        if (auto const refused = readDefault(spec, value, raw)) {
            options.settingsProblems.push_back(R"("defaults": ")" + key + R"(": )" + *refused);
            continue;
        }
        options.defaultsUsed.push_back(spec.option + (spec.kind == SettingKind::flag ? "" : " " + shownDefault(value)));
    }
}

Options resolve(const RawOptions& raw, const CLI::Option& listOption) {
    Options options{.sourcePath = raw.sourcePath,
                    .cpuPath = raw.machine.empty() ? std::string() : ptasm::resolveMachinePath(raw.machine),
                    .model = raw.model == "default" ? std::nullopt : raw.model,
                    .format = raw.format.empty() ? nullptr : findFormat(raw.format),
                    .outputPath = raw.output,
                    .syntax = resolveSyntax(raw.syntax, raw.sourcePath),
                    .syntaxGiven = !raw.syntax.empty() && raw.syntax != "auto",
                    .org = raw.noOrg ? std::nullopt : raw.org,
                    .verbose = raw.verbose,
                    .warnOnly = raw.warnOnly,
                    .fatalWarnings = raw.fatalWarnings,
                    .diagnosticsFormat = diagnosticsFormatOf(raw.diagnosticsFormat),
                    .isa = raw.isa,
                    .origins = raw.origins,
                    .semantics = raw.semantics,
                    .dumpMachine = raw.dumpMachine,
                    .checkSystem = raw.checkSystem,
                    .dumpForms = raw.dumpForms,
                    .pad = raw.pad,
                    .debug = raw.debug,
                    .pic = raw.pic,
                    .ident = !raw.noIdent,
                    .listMachines = raw.listMachines};
    options.includeDirs = raw.includeDirs;
    if (!raw.tidyMachine.empty()) {
        options.tidyPath = ptasm::resolveMachinePath(raw.tidyMachine);
    } else if (!raw.tidySystem.empty()) {
        options.tidyPath = ptasm::resolveSystemPath(raw.tidySystem);
        options.tidyKind = ptasm::FileKind::system;
    } else if (!raw.tidyBoard.empty()) {
        options.tidyPath = ptasm::resolveBoardPath(raw.tidyBoard);
        options.tidyKind = ptasm::FileKind::board;
    }
    if (!raw.checkBoard.empty()) {
        options.checkBoardPath = ptasm::resolveBoardPath(raw.checkBoard);
    }
    for (const std::string& text : raw.defsyms) {
        if (auto defsym = parseDefsym(text)) { // always, after --defsym's validator
            options.defsyms.push_back(std::move(*defsym));
        }
    }
    options.cpuDisplayName = cpuDisplayName(raw.machine, options.cpuPath);
    if (options.outputPath.empty() && options.format != nullptr) {
        options.outputPath = deriveOutputPath(raw.sourcePath, *options.format);
    }
    if (listOption.count() > 0) {
        options.listPath = raw.list == "-" ? std::string() : raw.list;
    }
    if (raw.dependencies) {
        options.dependencyPath = raw.dependencyFile.empty()
                                     ? std::filesystem::path(options.outputPath).replace_extension(".d").string()
                                     : raw.dependencyFile;
    }
    return options;
}

// A bare name or path that names the settings file, which isn't a machine.
bool namesSettingsFile(const std::string& machine) {
    std::string const name = std::filesystem::path(machine).filename().string();
    return name == kSettingsFileName || name + ".json" == kSettingsFileName;
}

// GCC's spellings, -MD, -MF and -g0, are one dash and several letters,
// which CLI11 reads as short flags; they are its --MD, --MF and --g0,
// which aren't accepted as written: only GCC's spellings are. The
// arguments last first, as CLI11 takes them; nothing after saying why
// one is refused.
std::optional<std::vector<std::string>> spelledForCli11(std::span<const char* const> given, std::ostream& err) {
    std::vector<std::string> arguments;
    for (const char* const argument : given | std::views::reverse) {
        std::string spelled = argument;
        if (spelled == "--MD" || spelled == "--MF" || spelled.starts_with("--MF=") || spelled == "--g0") {
            std::string const name = spelled.starts_with("--g0") ? spelled : spelled.substr(0, 4);
            err << "unknown option " << name << "; GCC's spelling is " << name.substr(1) << "\n";
            return std::nullopt;
        }
        if (spelled == "-MD" || spelled == "-MF" || spelled == "-g0") {
            spelled.insert(0, "-");
        }
        arguments.push_back(spelled);
    }
    return arguments;
}

// What the run, its defaults applied, can't do: no machine or no format to
// assemble for, or options that don't go together.
std::optional<std::string> runProblem(const RawOptions& raw, bool assembles, bool needsMachine) {
    if (namesSettingsFile(raw.machine) || namesSettingsFile(raw.tidyMachine)) {
        return std::string(kSettingsFileName) + " is the settings file, not a machine file";
    }
    if (!raw.checkBoard.empty() && !raw.machine.empty()) {
        return "--check-board: the board file names its processor, so no -m";
    }
    if (needsMachine && raw.machine.empty()) {
        return "no machine: give -m NAME (--list-machines lists them), or set a default with --machine-default NAME";
    }
    if (assembles && raw.format.empty()) {
        return "no output format: give -f (" + formatList() + "), or set a default with --format-default FORMAT";
    }
    if (raw.warnOnly && raw.fatalWarnings) {
        return "-w and --fatal-warnings contradict each other";
    }
    if (!raw.dependencies && !raw.dependencyFile.empty()) {
        return "--MF: needs -MD";
    }
    if (raw.dependencies && raw.dependencyFile.empty() && raw.output == "-") {
        return "-MD: with -o -, -MF names the rule's file";
    }
    if (assembles && raw.debug && raw.format != "elf") {
        return "-g: only -f elf can hold debug information";
    }
    return std::nullopt;
}

} // namespace

std::variant<Options, int> Cli::parse(int argc, const char* const* argv) const {
    CLI::App app{"ptasm -- a retargetable, Intel/AT&T-syntax cross-assembler"};
    RawOptions raw;
    Registered registered;
    addOptions(app, raw, registered);
    std::span<const char* const> const given(argv, static_cast<size_t>(argc));
    if (!given.empty()) {
        app.name(given.front()); // as parse(argc, argv) would
    }
    std::optional<std::vector<std::string>> arguments = spelledForCli11(given.subspan(given.empty() ? 0 : 1), *err);
    if (!arguments) {
        return 1;
    }
    try {
        app.parse(*arguments); // CLI11 takes them last first
    } catch (const CLI::ParseError& error) {
        return app.exit(error, *out, *err);
    }
    if (auto const problem = conflict(app, registered)) {
        *err << *problem << "\n";
        return 1;
    }
    if (raw.showDefaults) {
        return showDefaults(*out, *err);
    }
    bool const changesSettings = std::ranges::any_of(settingSpecs(), [&](const SettingSpec& spec) {
        return registered.setDefault.at(spec.key)->count() > 0 || registered.clearDefault.at(spec.key)->count() > 0;
    });
    if (changesSettings) {
        return changeSettings(raw, registered, *out, *err);
    }
    bool const assembles = !raw.sourcePath.empty() && !raw.isa && !raw.listMachines && !raw.dumpMachine &&
                           !raw.dumpForms && !raw.checkSystem && !tidies(raw) && raw.checkBoard.empty();
    bool const needsMachine = assembles || raw.isa || raw.dumpMachine || raw.dumpForms || raw.checkSystem;
    if (raw.semantics && !raw.isa) {
        *err << "--semantics: only with -I\n";
        return 1;
    }
    if (raw.origins && !raw.isa) {
        *err << "--origins: only with -I\n";
        return 1;
    }
    if (raw.sourcePath.empty() && !raw.isa && !raw.listMachines && !raw.dumpMachine && !raw.dumpForms &&
        !raw.checkSystem && !tidies(raw) && raw.checkBoard.empty()) {
        *err << app.help();
        return 1;
    }
    Options settings;
    if (needsMachine && !raw.listMachines && !tidies(raw) && raw.machine.empty() && !raw.noSettings) {
        applySettings(raw, registered, assembles, settings);
        if (!settings.settingsProblems.empty()) {
            Options options;
            options.diagnosticsFormat = diagnosticsFormatOf(raw.diagnosticsFormat);
            options.settingsPath = settings.settingsPath;
            options.settingsProblems = settings.settingsProblems;
            return options;
        }
    }
    if (auto const problem = runProblem(raw, assembles, needsMachine && !raw.listMachines && !tidies(raw))) {
        *err << *problem << "\n";
        return 1;
    }
    Options options = resolve(raw, *registered.list);
    options.settingsPath = settings.settingsPath;
    options.defaultsUsed = settings.defaultsUsed;
    return options;
}

Syntax sourceSyntax(const Options& options, const SyntaxTables& tables) {
    if (options.syntaxGiven) {
        return options.syntax;
    }
    std::string const extension = std::filesystem::path(options.sourcePath).extension().string();
    auto const found = extension.empty() ? tables.extensions.end() : tables.extensions.find(extension.substr(1));
    if (found == tables.extensions.end()) {
        return options.syntax;
    }
    return found->second == "att" ? Syntax::att : Syntax::intel;
}

void listMachines(std::ostream& out) {
    std::map<std::string, std::string> seen; // name -> the folder that has it first
    for (const MachineFolder& folder : machineFolders()) {
        std::error_code error;
        bool const exists = std::filesystem::is_directory(folder.path, error);
        out << folder.label << ": " << folder.path << (exists ? "" : " (not found)") << '\n';
        if (!exists) {
            continue;
        }
        std::vector<std::pair<std::string, std::string>> machines; // name, cpuName
        for (const auto& entry : std::filesystem::directory_iterator(folder.path, error)) {
            if (entry.path().extension() != ".json" || !entry.is_regular_file(error) ||
                entry.path().filename() == kSettingsFileName) {
                continue;
            }
            // The merged file's cpuName: a superset sets its own in "replace";
            // a fragment has none and isn't listed.
            std::ostringstream unused;
            Diagnostics quiet(unused);
            std::optional<MachineFile> const document = readMachineFile(entry.path().string(), quiet);
            if (document && document->json.is_object() && document->json.contains("cpuName") &&
                document->json["cpuName"].is_string()) {
                machines.emplace_back(entry.path().stem().string(), document->json["cpuName"].get<std::string>());
            }
        }
        std::ranges::sort(machines);
        size_t width = 0;
        for (const auto& machine : machines) {
            width = std::max(width, machine.first.size());
        }
        for (const auto& [name, cpuName] : machines) {
            out << "  " << name << std::string(width - name.size() + 2, ' ') << cpuName;
            if (auto const earlier = seen.find(name); earlier != seen.end()) {
                out << "  (shadowed by " << earlier->second << ")";
            } else {
                seen.emplace(name, folder.label);
            }
            out << '\n';
        }
    }
}

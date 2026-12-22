#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

/// What kind of problem a message is. Its severity follows from the kind
/// (Diagnostics::isError): only `encoding` and `config` become warnings
/// under -w.
enum class Category : std::uint8_t {
    syntax, ///< the source doesn't parse
    source, ///< any other problem in the source (an undefined symbol, a value out of range)
    encoding, ///< a source line the machine file can't encode
    config, ///< a problem in the machine file
    fatal, ///< a machine file that can't be used at all (unreadable, invalid JSON)
    system, ///< not tied to either input file (an output file that can't be opened)
    advice, ///< always a warning: output is still written
    configAdvice, ///< a machine file's warning (an untidily spelled pattern); never an error
    settings, ///< a default the settings file gave the run; always a warning
};

struct SourceMap;

/// --diagnostics-format: GCC-style text; JSON, one object per line; or
/// one SARIF 2.1.0 log, written when the run ends.
enum class DiagnosticsFormat : std::uint8_t { text, json, sarif };

/// --diagnostics-format's value by its name: "json", "sarif", else text.
[[nodiscard]] DiagnosticsFormat diagnosticsFormatOf(const std::string& name);

/// A message's level (plan 0.3:E7.A3), each with its Syslog protocol
/// severity (RFC 5424): fatal 2, error 3, warning 4; a note, 5 (Notice),
/// explains the message it follows.
enum class Level : std::uint8_t { fatal = 2, error = 3, warning = 4, note = 5 };

/// GCC's word for a level: "fatal error", "error", "warning", "note".
const char* levelWord(Level level);

/// A note: information explaining the message it follows (GCC's `note:`).
/// It changes no count and no exit status.
struct Note {
    std::string message; ///< the text
    std::optional<size_t> line; ///< the source line it is about, as assembled; none for the message's own place
    std::string file; ///< the included file it is about; empty for none
};

/// One message: its category, where it is, and its text.
struct Diagnostic {
    Category category = Category::source; ///< decides its severity
    size_t line = 0; ///< 1-based; 0 for none (machine file and system messages)
    size_t column = 0; ///< 1-based; 0 for none
    std::string message; ///< the text, without its file and line

    /// A message about an included file: that file's path, in place of the
    /// -m file's name, or of the source's (`.include`, set when printing).
    /// Empty for the -m file or the source itself.
    std::string file;

    /// Notes that explain it, printed after it, in order.
    std::vector<Note> notes;
};

/// Collects every warning and error and prints them GCC style
/// ("file:line:col: error: message"): those with no source line (the
/// machine file's, the system's) first, in the order reported, then the
/// source's by line and column. Assembly keeps going after an error so one
/// run reports them all; the caller checks errorCount() before writing any
/// output. Messages are held until flush() -- called by
/// printFailureSummary() and the destructor, so none is lost. JSON and
/// SARIF carry the same messages for tools; the text summary is left out
/// of them, and SARIF's one log is written by the destructor.
class Diagnostics {
public:
    /// Messages are printed to `out` (normally stderr), naming `tool` where
    /// they name the program (ptasm, ptbsp).
    explicit Diagnostics(std::ostream& out, std::string tool = "ptasm") : out(&out), tool(std::move(tool)) {}
    Diagnostics(const Diagnostics&) = delete;
    Diagnostics(Diagnostics&&) = delete;
    Diagnostics& operator=(const Diagnostics&) = delete;
    Diagnostics& operator=(Diagnostics&&) = delete;
    ~Diagnostics();

    /// How messages are written: text, JSON or SARIF.
    void setFormat(DiagnosticsFormat value) { format = value; }
    /// The source's name, as messages about its lines show it.
    void setSourceName(std::string name) { sourceName = std::move(name); }
    /// .include (plan 0.2:E2.A7): a source line's file and line there, for
    /// each message about one; numbered as assembled until then.
    void setSourceMap(std::shared_ptr<const SourceMap> map) { sourceMap = std::move(map); }
    /// How text names the machine file ("-m SAP-1 (path)"), and its path, for
    /// JSON and SARIF.
    void setConfigName(std::string name, std::string path = "") {
        configName = std::move(name);
        configPath = std::move(path);
    }
    /// -w/--warn: encoding and machine file problems become warnings.
    void setWarnOnly(bool value) { warnOnly = value; }
    /// --fatal-warnings: every warning is an error.
    void setFatalWarnings(bool value) { fatalWarnings = value; }

    /// The one way a message comes in; counted at once, printed by flush().
    void report(Diagnostic diagnostic);
    /// A note explaining the message reported last (plan 0.3:E7.A3); at
    /// that message's own place unless `line` (as assembled) is given.
    void note(const std::string& message, std::optional<size_t> line = std::nullopt);

    /// Shorthands for report(). line/column are 1-based; 0 omits them.
    void syntaxError(size_t line, size_t column, const std::string& message) {
        report({.category = Category::syntax, .line = line, .column = column, .message = message});
    }
    /// A problem in the source; always an error.
    void error(size_t line, const std::string& message, size_t column = 0) {
        report({.category = Category::source, .line = line, .column = column, .message = message});
    }
    /// A source line the machine file has no encoding for; a warning under -w.
    void encodingError(size_t line, const std::string& message) {
        report({.category = Category::encoding, .line = line, .message = message});
    }
    /// A warning: output is still written.
    void warning(size_t line, const std::string& message) {
        report({.category = Category::advice, .line = line, .message = message});
    }
    /// `file`: an included machine file the message is about; empty for the -m file.
    void configError(const std::string& message, const std::string& file = "") {
        report({.category = Category::config, .message = message, .file = file});
    }
    /// A machine file's warning (an untidily spelled pattern); never an error.
    void configWarning(const std::string& message, const std::string& file = "") {
        report({.category = Category::configAdvice, .message = message, .file = file});
    }
    /// A machine file that can't be used at all (unreadable, invalid JSON).
    void configFatal(const std::string& message, const std::string& file = "") {
        report({.category = Category::fatal, .message = message, .file = file});
    }
    /// A default from the settings file, `file`, that the run used.
    void settingsWarning(const std::string& message, const std::string& file) {
        report({.category = Category::settings, .message = message, .file = file});
    }
    /// A problem with neither input (an output file that can't be opened).
    void systemError(const std::string& message) { report({.category = Category::system, .message = message}); }

    /// The errors reported so far.
    [[nodiscard]] int errorCount() const { return errors; }
    /// The warnings reported so far.
    [[nodiscard]] int warningCount() const { return warnings; }
    /// The problems -w made warnings, each of which left something out of the
    /// output: a line, or a machine-file entry.
    [[nodiscard]] int downgradedCount() const { return downgraded; }

    /// Prints every message held so far, in order (see the class comment).
    void flush();
    /// "ptasm: N error(s), M warning(s); no output written." -- after
    /// flushing, and only when there were errors.
    void printFailureSummary();

private:
    /// The policy: which categories are errors.
    [[nodiscard]] bool isError(Category category) const;
    /// A category's level: fatal, error, or warning (an error under --fatal-warnings).
    [[nodiscard]] Level levelOf(Category category) const;
    [[nodiscard]] std::string location(const Diagnostic& diagnostic) const;
    /// The file a message is about, for JSON and SARIF; "" for none.
    [[nodiscard]] std::string fileOf(const Diagnostic& diagnostic) const;
    void writeText(const Diagnostic& diagnostic, Level level) const;
    void writeJson(const Diagnostic& diagnostic, Level level) const;
    /// A source line's message, and its notes, at the included file and
    /// line it came from, with a note for each .include on the way.
    void placeInIncludedFile(Diagnostic& diagnostic) const;
    void writeSarif() const;

    std::ostream* out;
    std::string tool;
    std::string sourceName = "<source>";
    std::shared_ptr<const SourceMap> sourceMap;
    std::string configName = "<machine file>";
    std::string configPath;
    DiagnosticsFormat format = DiagnosticsFormat::text;
    bool warnOnly = false;
    bool fatalWarnings = false;
    int errors = 0;
    int warnings = 0;
    int downgraded = 0;
    std::vector<std::pair<Diagnostic, Level>> held; ///< each with its level
    std::vector<std::pair<Diagnostic, Level>> sarifResults; ///< flushed, for the one SARIF log
};

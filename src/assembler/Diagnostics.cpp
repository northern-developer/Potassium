#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/SourceMap.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

DiagnosticsFormat diagnosticsFormatOf(const std::string& name) {
    if (name == "json") {
        return DiagnosticsFormat::json;
    }
    return name == "sarif" ? DiagnosticsFormat::sarif : DiagnosticsFormat::text;
}

bool Diagnostics::isError(Category category) const {
    switch (category) {
        case Category::encoding:
        case Category::config:
            return !warnOnly;
        case Category::advice:
        case Category::configAdvice:
        case Category::settings:
            return false;
        case Category::syntax:
        case Category::source:
        case Category::fatal:
        case Category::system:
        default:
            return true;
    }
}

Level Diagnostics::levelOf(Category category) const {
    if (category == Category::fatal || category == Category::system) {
        return Level::fatal;
    }
    return isError(category) || fatalWarnings ? Level::error : Level::warning;
}

const char* levelWord(Level level) {
    switch (level) {
        case Level::fatal:
            return "fatal error";
        case Level::error:
            return "error";
        case Level::warning:
            return "warning";
        case Level::note:
        default:
            return "note";
    }
}

std::string Diagnostics::location(const Diagnostic& diagnostic) const {
    switch (diagnostic.category) {
        case Category::config:
        case Category::configAdvice:
        case Category::fatal:
            return diagnostic.file.empty() ? configName : diagnostic.file;
        case Category::settings:
            return diagnostic.file;
        case Category::system:
            return tool;
        default:
            break;
    }
    std::string text = diagnostic.file.empty() ? sourceName : diagnostic.file;
    if (diagnostic.line > 0) {
        text += ":" + std::to_string(diagnostic.line);
        if (diagnostic.column > 0) {
            text += ":" + std::to_string(diagnostic.column);
        }
    }
    return text;
}

std::string Diagnostics::fileOf(const Diagnostic& diagnostic) const {
    switch (diagnostic.category) {
        case Category::config:
        case Category::configAdvice:
        case Category::fatal:
            if (!diagnostic.file.empty()) {
                return diagnostic.file;
            }
            return configPath.empty() ? configName : configPath;
        case Category::settings:
            return diagnostic.file;
        case Category::system:
            return "";
        default:
            return diagnostic.file.empty() ? sourceName : diagnostic.file;
    }
}

namespace {

// A path as a SARIF artifact URI (a relative reference, or an absolute
// path's file: URI), with everything outside RFC 3986's unreserved
// characters and '/' percent-encoded.
std::string uriOf(const std::string& path) {
    std::string uri = path.starts_with('/') ? "file://" : "";
    for (unsigned char const letter : path) {
        if (std::isalnum(letter) != 0 || letter == '-' || letter == '.' || letter == '_' || letter == '~' || letter == '/') {
            uri += static_cast<char>(letter);
        } else {
            constexpr std::string_view kDigits = "0123456789ABCDEF";
            constexpr unsigned kNibble = 4;
            constexpr unsigned kLowNibble = 0xF;
            uri += '%';
            uri += kDigits[letter >> kNibble];
            uri += kDigits[letter & kLowNibble];
        }
    }
    return uri;
}

} // namespace

namespace {

// JSON's and SARIF's name for a level: RFC 5424's for a note.
const char* severityName(Level level) {
    switch (level) {
        case Level::fatal:
            return "fatal";
        case Level::note:
            return "notice";
        case Level::error:
        case Level::warning:
        default:
            return levelWord(level);
    }
}

// SARIF's three levels: error, warning, note.
const char* sarifLevel(Level level) {
    switch (level) {
        case Level::fatal:
        case Level::error:
            return "error";
        case Level::warning:
            return "warning";
        case Level::note:
        default:
            return "note";
    }
}

// A note as a message of its own, at its place or its message's.
Diagnostic noteAsDiagnostic(const Diagnostic& diagnostic, const Note& note) {
    Diagnostic shown{.category = diagnostic.category, .line = diagnostic.line, .column = diagnostic.column,
                     .message = note.message, .file = diagnostic.file};
    if (note.line.has_value()) {
        shown.line = *note.line;
        shown.column = 0;
        shown.file = note.file;
    }
    return shown;
}

} // namespace

void Diagnostics::writeText(const Diagnostic& diagnostic, Level level) const {
    *out << location(diagnostic) << ": " << levelWord(level) << ": " << diagnostic.message << '\n';
}

void Diagnostics::writeJson(const Diagnostic& diagnostic, Level level) const {
    nlohmann::ordered_json object;
    if (std::string const file = fileOf(diagnostic); !file.empty()) {
        object["file"] = file;
    }
    if (diagnostic.line > 0) {
        object["line"] = diagnostic.line;
    }
    if (diagnostic.column > 0) {
        object["column"] = diagnostic.column;
    }
    object["severity"] = severityName(level);
    object["syslog"] = static_cast<int>(level);
    object["message"] = diagnostic.message;
    *out << object.dump() << '\n';
}

void Diagnostics::writeSarif() const {
    nlohmann::ordered_json results = nlohmann::ordered_json::array();
    for (const auto& [diagnostic, level] : sarifResults) {
        nlohmann::ordered_json result;
        result["level"] = sarifLevel(level);
        result["message"]["text"] = diagnostic.message;
        if (std::string const file = fileOf(diagnostic); !file.empty()) {
            nlohmann::ordered_json physical;
            physical["artifactLocation"]["uri"] = uriOf(file);
            if (diagnostic.line > 0) {
                physical["region"]["startLine"] = diagnostic.line;
                if (diagnostic.column > 0) {
                    physical["region"]["startColumn"] = diagnostic.column;
                }
            }
            result["locations"] = nlohmann::ordered_json::array({{{"physicalLocation", physical}}});
        }
        result["properties"]["severity"] = severityName(level);
        result["properties"]["syslog"] = static_cast<int>(level);
        results.push_back(result);
    }
    nlohmann::ordered_json log;
    log["version"] = "2.1.0";
    log["$schema"] = "https://json.schemastore.org/sarif-2.1.0.json";
    nlohmann::ordered_json run;
    run["tool"]["driver"]["name"] = tool;
    run["tool"]["driver"]["version"] = PTASM_VERSION;
    run["results"] = results;
    log["runs"] = nlohmann::ordered_json::array({run});
    *out << log.dump(2) << '\n';
}

Diagnostics::~Diagnostics() {
    try {
        flush();
        if (format == DiagnosticsFormat::sarif) {
            writeSarif();
        }
    } catch (...) { // NOLINT(bugprone-empty-catch) -- a destructor can't throw; there is nowhere left to report it
    }
}

void Diagnostics::report(Diagnostic diagnostic) {
    Level const level = levelOf(diagnostic.category);
    if (level == Level::warning) {
        ++warnings;
        if (diagnostic.category == Category::encoding || diagnostic.category == Category::config) {
            ++downgraded;
        }
    } else {
        ++errors;
        if (fatalWarnings && !isError(diagnostic.category) && diagnostic.category != Category::fatal &&
            diagnostic.category != Category::system) {
            diagnostic.message += " [--fatal-warnings]";
        }
    }
    held.emplace_back(std::move(diagnostic), level);
}

void Diagnostics::note(const std::string& message, std::optional<size_t> line) {
    if (!held.empty()) {
        held.back().first.notes.push_back(Note{.message = message, .line = line, .file = {}});
    }
}

void Diagnostics::flush() {
    // No line first (a broken machine file explains the source errors after
    // it), then by line and column; equal ones keep the order reported.
    std::ranges::stable_sort(held, [](const auto& left, const auto& right) {
        auto const key = [](const Diagnostic& diagnostic) {
            return std::pair{diagnostic.line, diagnostic.column};
        };
        return key(left.first) < key(right.first);
    });
    for (auto& [diagnostic, level] : held) {
        bool const aboutSource = diagnostic.category != Category::config && diagnostic.category != Category::fatal &&
                                 diagnostic.category != Category::configAdvice &&
                                 diagnostic.category != Category::settings &&
                                 diagnostic.category != Category::system;
        if (sourceMap && aboutSource) {
            placeInIncludedFile(diagnostic);
        }
    }
    for (const auto& [diagnostic, level] : held) {
        std::vector<std::pair<Diagnostic, Level>> shown{{diagnostic, level}};
        for (const Note& note : diagnostic.notes) {
            shown.emplace_back(noteAsDiagnostic(diagnostic, note), Level::note);
        }
        for (const auto& [message, messageLevel] : shown) {
            switch (format) {
                case DiagnosticsFormat::json:
                    writeJson(message, messageLevel);
                    break;
                case DiagnosticsFormat::sarif:
                    sarifResults.emplace_back(message, messageLevel);
                    break;
                case DiagnosticsFormat::text:
                default:
                    writeText(message, messageLevel);
                    break;
            }
        }
    }
    held.clear();
}

// A source line as assembled, and its notes', named by the file and line
// .include read it from; a note per .include that led there (plan
// 0.3:E7.A3).
void Diagnostics::placeInIncludedFile(Diagnostic& diagnostic) const {
    for (Note& note : diagnostic.notes) {
        if (note.line.has_value() && *note.line > 0 && note.file.empty()) {
            SourceMap::Origin const origin = originOf(*sourceMap, *note.line);
            note.file = origin.file > 0 ? sourceMap->files.at(origin.file) : std::string();
            note.line = origin.line;
        }
    }
    if (diagnostic.line == 0 || !diagnostic.file.empty()) {
        return;
    }
    SourceMap::Origin origin = originOf(*sourceMap, diagnostic.line);
    if (origin.file > 0) {
        diagnostic.file = sourceMap->files.at(origin.file);
    }
    diagnostic.line = origin.line;
    while (origin.file > 0 && origin.file < sourceMap->includedAt.size()) {
        std::string const included = sourceMap->files.at(origin.file);
        origin = originOf(*sourceMap, sourceMap->includedAt.at(origin.file));
        std::string const from = origin.file > 0 ? sourceMap->files.at(origin.file) : sourceName;
        diagnostic.notes.push_back(
            Note{.message = "included from " + from + ":" + std::to_string(origin.line), .line = 0, .file = included});
    }
}

void Diagnostics::printFailureSummary() {
    flush();
    if (errors == 0 || format != DiagnosticsFormat::text) {
        return;
    }
    *out << tool << ": " << errors << (errors == 1 ? " error" : " errors");
    if (warnings > 0) {
        *out << ", " << warnings << (warnings == 1 ? " warning" : " warnings");
    }
    *out << "; no output written.\n";
}

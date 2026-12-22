#include "ptasm/cpu/TidyMachine.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "ptasm/cpu/FileKind.h"
#include "ptasm/cpu/MachineGrammar.h"

namespace {

using Json = nlohmann::ordered_json;

constexpr std::size_t kColumns = 100;
constexpr std::size_t kIndent = 2;

// `text` in its standard spelling, or as written if it doesn't parse.
std::string tidied(const std::string& text) {
    std::string error;
    return ptasm::canonicalPattern(text, error).value_or(text);
}

// `object` with each key a pattern, in its standard spelling. A key that
// would then repeat an earlier one is kept as written.
Json tidyKeys(const Json& object) {
    if (!object.is_object()) {
        return object;
    }
    Json result = Json::object();
    for (const auto& [key, value] : object.items()) {
        std::string const tidy = tidied(key);
        result[result.contains(tidy) ? key : tidy] = value;
    }
    return result;
}

void tidyStrings(Json& array) {
    if (!array.is_array()) {
        return;
    }
    for (Json& entry : array) {
        if (entry.is_string()) {
            entry = tidied(entry.get<std::string>());
        }
    }
}

void tidyInstruction(Json& instruction) {
    if (!instruction.is_object()) {
        return;
    }
    if (instruction.contains("forms")) {
        instruction["forms"] = tidyKeys(instruction["forms"]);
    }
    for (const char* key : {"only", "remove"}) {
        if (instruction.contains(key)) {
            tidyStrings(instruction[key]);
        }
    }
    if (instruction.contains("operands") && instruction["operands"].is_string()) {
        instruction["operands"] = tidied(instruction["operands"].get<std::string>());
    }
}

// The patterns in one level of a file: its globals, a model, or either's
// "replace".
void tidyPatterns(Json& level) {
    if (!level.is_object()) {
        return;
    }
    if (level.contains("modes")) {
        level["modes"] = tidyKeys(level["modes"]);
    }
    if (level.contains("operandSets") && level["operandSets"].is_object()) {
        for (Json& members : level["operandSets"]) {
            tidyStrings(members);
        }
    }
    if (level.contains("modeSets") && level["modeSets"].is_object()) {
        for (Json& family : level["modeSets"]) {
            if (family.is_object() && family.contains("patterns")) {
                family["patterns"] = tidyKeys(family["patterns"]);
            }
        }
    }
    if (level.contains("instructions") && level["instructions"].is_object()) {
        for (Json& instruction : level["instructions"]) {
            tidyInstruction(instruction);
        }
    }
}

void tidyLevel(Json& level) {
    tidyPatterns(level);
    if (level.is_object() && level.contains("replace")) {
        tidyPatterns(level["replace"]);
    }
}

// `value` on one line: `{ "a": 1, "b": [2, 3] }`.
// NOLINTNEXTLINE(misc-no-recursion): JSON nests.
std::string oneLine(const Json& value) {
    if (value.is_object() && !value.empty()) {
        std::string text = "{ ";
        for (const auto& [key, member] : value.items()) {
            text += (text.size() > 2 ? ", " : "") + Json(key).dump() + ": " + oneLine(member);
        }
        return text + " }";
    }
    if (value.is_array() && !value.empty()) {
        std::string text = "[";
        for (const Json& member : value) {
            text += (text.size() > 1 ? ", " : "") + oneLine(member);
        }
        return text + "]";
    }
    return value.dump();
}

// Where a value starts: its line's indent, the column it starts at, and
// how many characters (a comma) follow it.
struct Place {
    std::size_t indent = 0;
    std::size_t column = 0;
    std::size_t trailing = 0;
};

// `value` at `place`: on that line if it fits (unless `split`), else
// one member per line.
// NOLINTNEXTLINE(misc-no-recursion): JSON nests.
std::string laidOut(const Json& value, Place place, bool split = false) {
    std::string line = oneLine(value);
    bool const container = (value.is_object() || value.is_array()) && !value.empty();
    if (!container || (!split && place.column + line.size() + place.trailing <= kColumns)) {
        return line;
    }
    std::size_t const indent = place.indent;
    std::string const inner(indent + kIndent, ' ');
    std::string text = value.is_object() ? "{\n" : "[\n";
    std::size_t index = 0;
    for (const auto& [key, member] : value.items()) {
        std::size_t const comma = ++index < value.size() ? 1 : 0;
        std::string const prefix = value.is_object() ? Json(key).dump() + ": " : "";
        text += inner + prefix + laidOut(member, {.indent = inner.size(), .column = inner.size() + prefix.size(), .trailing = comma}) +
                (comma != 0 ? ",\n" : "\n");
    }
    return text + std::string(indent, ' ') + (value.is_object() ? "}" : "]");
}

} // namespace

namespace {

std::optional<Json> parsed(std::string_view text, std::string& error) {
    try {
        return Json::parse(text);
    } catch (const Json::parse_error& problem) {
        error = problem.what();
        return std::nullopt;
    }
}

void tidyFileLevels(Json& file) {
    tidyLevel(file);
    if (file.is_object() && file.contains("models") && file["models"].is_object()) {
        for (Json& model : file["models"]) {
            tidyLevel(model);
        }
    }
}

// The option that rewrites a file of `kind`.
std::string optionFor(ptasm::FileKind kind) {
    switch (kind) {
    case ptasm::FileKind::machine:
        return "--tidy-machine";
    case ptasm::FileKind::system:
        return "--tidy-system";
    case ptasm::FileKind::board:
    case ptasm::FileKind::devices:
        return "--tidy-board";
    case ptasm::FileKind::settings:
        break;
    }
    return "";
}

} // namespace

std::optional<std::string> tidyMachine(std::string_view text, std::string& error) {
    std::optional<Json> file = parsed(text, error);
    if (!file) {
        return std::nullopt;
    }
    tidyFileLevels(*file);
    return laidOut(*file, {}, true) + '\n';
}

namespace ptasm {

std::optional<std::string> tidyFile(std::string_view text, FileKind kind, std::string& error) {
    std::optional<Json> file = parsed(text, error);
    if (!file) {
        error = "not JSON: " + error;
        return std::nullopt;
    }
    std::optional<FileKind> const found = kindOf(*file);
    FileKind const actual = kind == FileKind::board && found == FileKind::devices ? FileKind::devices : kind;
    if (found && *found != actual) {
        error = "this is a " + kindTitle(*found) +
                (optionFor(*found).empty() ? std::string(", which ptasm writes itself")
                                           : ": " + optionFor(*found) + " rewrites it");
        return std::nullopt;
    }
    Json result = upgraded(*file, actual);
    if (actual == FileKind::machine) {
        tidyFileLevels(result);
    }
    return laidOut(result, {}, true) + '\n';
}

} // namespace ptasm

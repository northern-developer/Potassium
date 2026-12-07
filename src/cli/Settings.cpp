#include "ptasm/cli/Settings.h"
#include "ptasm/cli/Cli.h"
#include "ptasm/cli/Identity.h"
#include "ptasm/cpu/TidyMachine.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <tuple>
#include <vector>

namespace {

using Json = nlohmann::ordered_json;

constexpr const char* kDefaults = "defaults";
constexpr const char* kFormat = "format";

// Each object's keys, to find one written twice: JSON allows it, and the
// parser would keep the last silently.
std::vector<std::string> duplicateKeys(const std::string& text) {
    std::vector<std::set<std::string>> open;
    std::vector<std::string> duplicates;
    std::ignore = Json::parse(text, [&](int /*depth*/, Json::parse_event_t event, Json& parsed) {
        if (event == Json::parse_event_t::object_start) {
            open.emplace_back();
        } else if (event == Json::parse_event_t::object_end && !open.empty()) {
            open.pop_back();
        } else if (event == Json::parse_event_t::key && !open.empty() &&
                   !open.back().insert(parsed.get<std::string>()).second) {
            duplicates.push_back(parsed.get<std::string>());
        }
        return true;
    });
    return duplicates;
}

// Whether `value` is the kind `spec` takes.
bool isOfKind(const SettingSpec& spec, const Json& value) {
    switch (spec.kind) {
    case SettingKind::value:
        return value.is_string();
    case SettingKind::flag:
        return value.is_boolean() && value.get<bool>();
    case SettingKind::list:
        return value.is_array() && !value.empty() &&
               std::ranges::all_of(value, [](const Json& item) { return item.is_string(); });
    }
    return false;
}

// A file's "format": a problem when it isn't one this ptasm reads.
std::optional<std::string> formatProblem(const Json& json) {
    if (!json.contains(kFormat)) {
        return std::nullopt;
    }
    const Json& format = json.at(kFormat);
    if (!format.is_number_integer() || format.get<long long>() < 1) {
        return R"("format" must be a whole number from 1: the settings file format)";
    }
    if (format.get<long long>() > kSettingsFormat) {
        return "written in settings file format " + format.dump() + "; ptasm " PTASM_VERSION " reads format " +
               std::to_string(kSettingsFormat) + " and earlier, so it needs a later ptasm";
    }
    return std::nullopt;
}

std::string kindText(SettingKind kind);

// "defaults": each key an option that may have one, each value of its
// kind; kept in settingSpecs()' order.
Json readDefaults(const Json& defaults, std::vector<std::string>& problems) {
    Json kept = Json::object();
    for (const auto& [key, value] : defaults.items()) {
        const SettingSpec* spec = findSettingSpec(key);
        if (spec == nullptr) {
            problems.push_back(R"("defaults": unknown option ")" + key + R"(")");
        } else if (!isOfKind(*spec, value)) {
            problems.push_back(R"("defaults": ")" + key + R"(" must be )" + kindText(spec->kind));
        }
    }
    for (const SettingSpec& spec : settingSpecs()) {
        if (defaults.contains(spec.key)) {
            kept[spec.key] = defaults.at(spec.key);
        }
    }
    return kept;
}

std::string kindText(SettingKind kind) {
    switch (kind) {
    case SettingKind::value:
        return "a string, as the option takes it";
    case SettingKind::flag:
        return "true";
    case SettingKind::list:
        return "a list of strings, each as the option takes it";
    }
    return "";
}

} // namespace

const std::vector<SettingSpec>& settingSpecs() {
    static const std::vector<SettingSpec> kSpecs = {
        {.key = "machine", .kind = SettingKind::value, .option = "-m", .argument = "--machine", .opposite = ""},
        {.key = "model", .kind = SettingKind::value, .option = "--model", .argument = "--model", .opposite = ""},
        {.key = "format", .kind = SettingKind::value, .option = "-f", .argument = "--format", .opposite = ""},
        {.key = "syntax", .kind = SettingKind::value, .option = "-s", .argument = "--syntax", .opposite = ""},
        {.key = "org", .kind = SettingKind::value, .option = "--org", .argument = "--org", .opposite = "--no-org"},
        {.key = "pad", .kind = SettingKind::flag, .option = "-p", .argument = "--pad", .opposite = "--no-pad"},
        {.key = "pic", .kind = SettingKind::flag, .option = "--pic", .argument = "--pic", .opposite = "--no-pic"},
        {.key = "g", .kind = SettingKind::flag, .option = "-g", .argument = "-g", .opposite = "-g0"},
        {.key = "no-ident", .kind = SettingKind::flag, .option = "--no-ident", .argument = "--no-ident",
         .opposite = "--ident"},
        {.key = "warn", .kind = SettingKind::flag, .option = "-w", .argument = "--warn", .opposite = "--no-warn"},
        {.key = "fatal-warnings", .kind = SettingKind::flag, .option = "--fatal-warnings",
         .argument = "--fatal-warnings", .opposite = "--no-fatal-warnings"},
        {.key = "diagnostics-format", .kind = SettingKind::value, .option = "--diagnostics-format",
         .argument = "--diagnostics-format", .opposite = ""},
        {.key = "verbose", .kind = SettingKind::flag, .option = "-v", .argument = "--verbose",
         .opposite = "--no-verbose"},
        {.key = "MD", .kind = SettingKind::flag, .option = "-MD", .argument = "-MD", .opposite = "--no-MD"},
        {.key = "defsym", .kind = SettingKind::list, .option = "--defsym", .argument = "--defsym",
         .opposite = "--no-defsym"},
        {.key = "include-dir", .kind = SettingKind::list, .option = "--include-dir", .argument = "--include-dir",
         .opposite = "--no-include-dir"},
    };
    return kSpecs;
}

const SettingSpec* findSettingSpec(const std::string& key) {
    for (const SettingSpec& spec : settingSpecs()) {
        if (spec.key == key) {
            return &spec;
        }
    }
    return nullptr;
}

std::optional<SettingsLocation> findSettings() {
    std::error_code error;
    for (const MachineFolder& folder : machineFolders()) {
        std::filesystem::path const path = std::filesystem::path(folder.path) / kSettingsFileName;
        if (std::filesystem::is_regular_file(path, error)) {
            return SettingsLocation{.path = path.string(), .folderLabel = folder.label};
        }
    }
    return std::nullopt;
}

std::optional<SettingsFile> readSettings(const std::string& path, std::vector<std::string>& problems) {
    std::ifstream stream(path);
    if (!stream.is_open()) {
        problems.emplace_back("could not be opened (check its permissions)");
        return std::nullopt;
    }
    std::string const text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    Json json;
    try {
        json = Json::parse(text);
    } catch (const Json::exception& e) {
        problems.emplace_back(std::string("invalid JSON: ") + e.what());
        return std::nullopt;
    }
    if (!json.is_object()) {
        problems.emplace_back("the top level must be an object");
        return std::nullopt;
    }
    if (auto const problem = formatProblem(json)) {
        problems.push_back(*problem);
        return std::nullopt;
    }
    for (const std::string& key : duplicateKeys(text)) {
        problems.push_back(R"(")" + key + R"(" is written twice)");
    }
    for (const auto& [key, value] : json.items()) {
        if (key != "$schema" && key != kFormat && key != kDefaults) {
            problems.push_back(R"(unknown key ")" + key + R"(")");
        }
    }
    if (json.contains("$schema") && !json.at("$schema").is_string()) {
        problems.emplace_back(R"("$schema" must be a string: the path or URL of the settings file schema)");
    }
    SettingsFile file{.path = path, .sha256 = sha256Hex(text)};
    if (json.contains(kDefaults)) {
        const Json& defaults = json.at(kDefaults);
        if (!defaults.is_object()) {
            problems.emplace_back(R"("defaults" must be an object: each option's default, by its long name)");
            return std::nullopt;
        }
        file.defaults = readDefaults(defaults, problems);
    }
    if (!problems.empty()) {
        return std::nullopt;
    }
    return file;
}

std::string settingsText(const nlohmann::ordered_json& defaults) {
    Json const json = {{"$schema", "./settings_schema.json"}, {kFormat, kSettingsFormat}, {kDefaults, defaults}};
    std::string error;
    std::optional<std::string> const tidy = tidyMachine(json.dump(), error);
    return tidy.value_or(json.dump(2) + "\n");
}

std::string shownDefault(const nlohmann::ordered_json& value) {
    if (value.is_boolean()) {
        return "on";
    }
    if (value.is_array()) {
        std::string text;
        for (const Json& item : value) {
            text += text.empty() ? "" : ", ";
            text += item.get<std::string>();
        }
        return text;
    }
    return value.is_string() ? value.get<std::string>() : value.dump();
}

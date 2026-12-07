#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

// The settings file (plan 0.3:E7.T1): a default for each option a run
// without -m may leave out, in ptasm-settings.json, in the first machines
// folder that has one. A run with -m, or --no-settings, never reads it.

inline constexpr const char* kSettingsFileName = "ptasm-settings.json";

// The settings file format this ptasm reads, and every earlier one.
inline constexpr int kSettingsFormat = 1;

// How an option's default is written: a value ("elf"), a yes/no option
// (true), or a list of values.
enum class SettingKind : std::uint8_t { value, flag, list };

// An option that may have a default.
struct SettingSpec {
	std::string key;      // the settings file's key, the option's long name: "format"
	SettingKind kind;
	std::string option;   // how messages name the option: "-f"
	std::string argument; // the option as a command line gives it: "--format"
	std::string opposite; // the option that undoes it ("--no-pic"); empty for none
};

// Every option that may have a default, in the order the file lists them.
[[nodiscard]] const std::vector<SettingSpec>& settingSpecs();
[[nodiscard]] const SettingSpec* findSettingSpec(const std::string& key);

// A settings file found by the machine folders' lookup.
struct SettingsLocation {
	std::string path;
	std::string folderLabel; // "$PTASM_MACHINES", "installed" or "source tree"
};

// The first machines folder's settings file, if any folder has one.
[[nodiscard]] std::optional<SettingsLocation> findSettings();

// A settings file, read and checked.
struct SettingsFile {
	std::string path;
	nlohmann::ordered_json defaults = nlohmann::ordered_json::object(); // by key, in settingSpecs()' order
	std::string sha256; // the file's text's
};

// Reads and checks `path`: its JSON (with no key twice in an object), its
// "format", and each default's key and kind. A default's value is checked
// by the option itself. Each problem names the key it is about.
[[nodiscard]] std::optional<SettingsFile> readSettings(const std::string& path, std::vector<std::string>& problems);

// The file's text for `defaults`, laid out as --tidy-machine lays out JSON.
[[nodiscard]] std::string settingsText(const nlohmann::ordered_json& defaults);

// A default as messages show it: "elf", "on", "A=1, B=2".
[[nodiscard]] std::string shownDefault(const nlohmann::ordered_json& value);

#include "ptasm/cpu/MachineFiles.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/util/Files.h"

namespace ptasm {

std::vector<MachineFolder> machineFolders() {
	std::vector<MachineFolder> folders;
	if (const char* fromEnvironment = std::getenv("PTASM_MACHINES"); // NOLINT(concurrency-mt-unsafe) -- read once, single-threaded
	    fromEnvironment != nullptr && *fromEnvironment != '\0') {
		folders.push_back({.label = "$PTASM_MACHINES", .path = fromEnvironment});
	}
	std::error_code error;
	std::filesystem::path const binary = std::filesystem::read_symlink("/proc/self/exe", error);
	if (!error) {
		folders.push_back(
		    {.label = "installed", .path = (binary.parent_path().parent_path() / "share" / "ptasm" / "machines").string()});
	}
#ifdef PTASM_SOURCE_DIR
	folders.push_back({.label = "source tree", .path = std::string(PTASM_SOURCE_DIR) + "/machines"});
#endif
	return folders;
}

std::string resolveMachinePath(const std::string& value) {
	if (std::filesystem::path(value).is_absolute() || value.find('/') != std::string::npos) {
		return value;
	}
	std::string name = value;
	if (!name.ends_with(".json")) {
		name += ".json";
	}
	std::vector<MachineFolder> const folders = machineFolders();
	std::error_code error;
	for (const MachineFolder& folder : folders) {
		if (std::filesystem::is_regular_file(std::filesystem::path(folder.path) / name, error)) {
			return (std::filesystem::path(folder.path) / name).string();
		}
	}
	// Not found anywhere: name it in the last folder, so the error says what
	// was looked for; with no folder at all, the bare file name.
	if (folders.empty()) {
		return name;
	}
	return (std::filesystem::path(folders.back().path) / name).string();
}

std::string resolveBoardPath(const std::string& value) {
	if (std::filesystem::path(value).is_absolute() || value.find('/') != std::string::npos ||
	    value.ends_with(".json")) {
		return resolveMachinePath(value);
	}
	return resolveMachinePath(value + ".board.json");
}

std::string resolveSystemPath(const std::string& value) {
	if (std::filesystem::path(value).is_absolute() || value.find('/') != std::string::npos ||
	    value.ends_with(".json")) {
		return resolveMachinePath(value);
	}
	return resolveMachinePath(value + ".system.json");
}

std::optional<nlohmann::json> readJsonFile(const std::string& path, const std::string& what,
                                           Diagnostics& diagnostics) {
	std::error_code error;
	std::ifstream stream(path);
	if (!stream.is_open() || std::filesystem::is_directory(path, error)) {
		diagnostics.systemError(what + " '" + path + "': " + openFailureReason(path));
		return std::nullopt;
	}
	try {
		return nlohmann::json::parse(stream);
	} catch (const nlohmann::json::parse_error& problem) {
		diagnostics.systemError(what + " '" + path + "': not JSON: " + problem.what());
		return std::nullopt;
	}
}

} // namespace ptasm

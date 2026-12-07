#pragma once
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/assembler/Diagnostics.h"

/// Where machine files are found and how they are read whole: shared by
/// every tool that reads them (ptasm, ptbsp).
namespace ptasm {

/// A folder a bare machine or board name is looked up in, and how
/// --list-machines names it.
struct MachineFolder {
	std::string label; ///< "$PTASM_MACHINES", "installed" or "source tree"
	std::string path; ///< the folder
};

/// The folders a bare name is looked up in, in order: $PTASM_MACHINES; the
/// installed share/ptasm/machines beside the running binary's bin/; the
/// source tree's machines/.
[[nodiscard]] std::vector<MachineFolder> machineFolders();

/// -m's value: a bare name is `<name>.json` in the first folder of
/// machineFolders() that has it (in the last one when none has); a path,
/// anything with a '/', is used as it is.
[[nodiscard]] std::string resolveMachinePath(const std::string& value);

/// A board's: a bare name is `<name>.board.json`, looked up as -m's; a path,
/// or a name ending ".json", is used as it is.
[[nodiscard]] std::string resolveBoardPath(const std::string& value);

/// Why `path` couldn't be opened for reading, for an error message.
[[nodiscard]] std::string openFailureReason(const std::string& path);

/// A JSON file read whole; nothing, reported as a system error naming it as
/// `what` ("system file"), when it can't be read or isn't JSON.
[[nodiscard]] std::optional<nlohmann::json> readJsonFile(const std::string& path, const std::string& what,
                                                         Diagnostics& diagnostics);

} // namespace ptasm

#pragma once

#include <filesystem>
#include <string>

class Diagnostics;

namespace ptasm {

/// Why `path` couldn't be opened: not there, a folder, or its permissions.
[[nodiscard]] std::string openFailureReason(const std::string& path);

/// Writes `text` to `path`; a system error through `diagnostics` when it can't.
bool writeFile(const std::filesystem::path& path, const std::string& text, Diagnostics& diagnostics);

} // namespace ptasm

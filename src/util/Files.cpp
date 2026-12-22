#include "ptasm/util/Files.h"

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

#include "ptasm/assembler/Diagnostics.h"

namespace ptasm {

std::string openFailureReason(const std::string& path) {
    std::error_code error;
    if (!std::filesystem::exists(path, error)) {
        return "file not found";
    }
    if (std::filesystem::is_directory(path, error)) {
        return "is a directory, not a file";
    }
    return "could not be opened (check its permissions)";
}

bool writeFile(const std::filesystem::path& path, const std::string& text, Diagnostics& diagnostics) {
    std::ofstream out(path);
    out << text;
    if (!out.flush()) {
        diagnostics.systemError("'" + path.string() + "': could not be written");
        return false;
    }
    return true;
}

} // namespace ptasm

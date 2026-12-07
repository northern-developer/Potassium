#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/assembler/SourceMap.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace {

// .include "file", in any case, maybe after spaces and before a comment.
const std::regex& includeLine() {
    static const std::regex kInclude(R"re(^\s*\.include\s+"([^"]*)"\s*(?:(?:;|#|--).*)?\r?$)re", std::regex::icase);
    return kInclude;
}

std::optional<std::string> findInclude(const std::string& written, const std::vector<std::string>& directories) {
    std::error_code error;
    if (std::filesystem::is_regular_file(written, error)) {
        return written;
    }
    if (std::filesystem::path(written).is_absolute()) {
        return std::nullopt;
    }
    for (const std::string& directory : directories) {
        std::string candidate = (std::filesystem::path(directory) / written).string();
        if (std::filesystem::is_regular_file(candidate, error)) {
            return candidate;
        }
    }
    return std::nullopt;
}

struct Expansion {
    const std::vector<std::string>* directories = nullptr;
    SourceMap* map = nullptr;
    Diagnostics* diagnostics = nullptr;
    std::vector<std::string> open; // the files being read, outermost first, by their canonical paths
    std::string text;
};

std::string canonical(const std::string& path) {
    std::error_code error;
    std::filesystem::path const resolved = std::filesystem::weakly_canonical(path, error);
    return error ? path : resolved.string();
}

// NOLINTBEGIN(misc-no-recursion): an included file may include others; a
// file already open is an error, so the depth is the number of files.
void append(const std::string& source, size_t file, Expansion& expansion) {
    std::istringstream lines(source);
    std::string line;
    for (size_t number = 1; std::getline(lines, line); ++number) {
        expansion.text += line;
        expansion.text += '\n';
        expansion.map->lines.push_back({.file = file, .line = number});
        std::smatch match;
        if (!std::regex_match(line, match, includeLine())) {
            continue;
        }
        size_t const here = expansion.map->lines.size();
        std::string const written = match[1].str();
        std::optional<std::string> const found = findInclude(written, *expansion.directories);
        if (!found) {
            expansion.diagnostics->error(here, "can't find '" + written +
                                                 "' to include (looked from the current directory, then in each "
                                                 "--include-dir)");
            continue;
        }
        if (std::ranges::find(expansion.open, canonical(*found)) != expansion.open.end()) {
            expansion.diagnostics->error(here, "'" + written + "' includes itself");
            continue;
        }
        std::ifstream stream(*found, std::ios::binary);
        std::string const included{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        if (!stream.good() && !stream.eof()) {
            expansion.diagnostics->error(here, "can't read '" + *found + "' to include it");
            continue;
        }
        expansion.map->files.push_back(*found);
        expansion.map->includedAt.push_back(here);
        expansion.open.push_back(canonical(*found));
        append(included, expansion.map->files.size() - 1, expansion);
        expansion.open.pop_back();
    }
}
// NOLINTEND(misc-no-recursion)

} // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- the source and its file's name
std::string expandIncludes(const std::string& text, const std::string& name,
                           const std::vector<std::string>& directories, SourceMap& map, Diagnostics& diagnostics) {
    map = SourceMap{};
    static const std::regex kAnyInclude(R"(\.include\s)", std::regex::icase);
    if (!std::regex_search(text, kAnyInclude)) {
        return text;
    }
    map.files.push_back(name);
    map.includedAt.push_back(0);
    Expansion expansion{.directories = &directories, .map = &map, .diagnostics = &diagnostics,
                        .open = {canonical(name)}, .text = {}};
    append(text, 0, expansion);
    if (map.files.size() == 1) { // `.include` only in a comment or a string
        map = SourceMap{};
        return text;
    }
    return expansion.text;
}

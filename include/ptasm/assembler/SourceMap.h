#pragma once
#include <cstddef>
#include <string>
#include <vector>

class Diagnostics;

// Where each line of the source as assembled came from, once `.include`
// (plan 0.2:E2.A7) has put other files' lines in place: the files, the
// first the source itself, and per line (`lines[n - 1]` for line n) its
// file and its line there. Empty when the source includes nothing.
struct SourceMap {
    struct Origin {
        size_t file{};
        size_t line{};
    };
    std::vector<std::string> files;
    std::vector<Origin> lines;
    // Per file, the line (as assembled) of the .include that read it; 0 for
    // the source itself.
    std::vector<size_t> includedAt;
};

// Line `line` of the source as assembled; itself when nothing is included.
inline SourceMap::Origin originOf(const SourceMap& map, size_t line) {
    return line >= 1 && line <= map.lines.size() ? map.lines[line - 1] : SourceMap::Origin{.file = 0, .line = line};
}

// The source with each `.include "file"` line followed by that file's
// lines, read as GNU as and llvm-mc find it: the path as written (from the
// current directory), then in each of `directories` in order. The
// `.include` line itself stays, a directive that does nothing. Problems (a
// file not found, one that includes itself) are reported at the
// `.include` line, as the source is numbered after expanding; `map` says
// where each line came from. `text` unchanged, and `map` empty, when it
// includes nothing.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) -- the source and its file's name
std::string expandIncludes(const std::string& text, const std::string& name,
                           const std::vector<std::string>& directories, SourceMap& map, Diagnostics& diagnostics);

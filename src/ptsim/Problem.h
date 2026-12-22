#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ptsim {

/// The input file a problem is in, so it is reported at that file.
enum class InFile : std::uint8_t {
    machine, ///< the machine file
    system,  ///< its system file
    board,   ///< the board file
    devices, ///< the board's device catalogue
};

/// A reason ptsim can't write the target, and the file it is in.
struct Problem {
    InFile file = InFile::machine;
    std::string message;

    // Most problems are the machine file's: a message alone is one of those.
    Problem(std::string text) : message(std::move(text)) {} // NOLINT(google-explicit-constructor)
    Problem(InFile in, std::string text) : file(in), message(std::move(text)) {}
};

/// Every problem found, in order.
using Problems = std::vector<Problem>;

} // namespace ptsim

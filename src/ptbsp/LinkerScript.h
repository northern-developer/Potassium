#pragma once
#include <optional>
#include <string>

#include "ptasm/cpu/BoardFile.h"

namespace ptbsp {

/// The board's linker script, in GNU ld's language (plan 0.3:E6.T1): its
/// memory regions, the sections in its load region, the vectors where the
/// system file puts them, and the symbols start-up code reads, by
/// picolibc's names.
[[nodiscard]] std::string linkerScript(const ptasm::BoardFiles& files);

/// Why the board can't be laid out, if it can't: where the vectors are read
/// from a register, `_start` is at the load region's base, so the CPU must
/// reset there (the system file's reset PC, else the board's `reset`).
[[nodiscard]] std::optional<std::string> layoutProblem(const ptasm::BoardFiles& files);

} // namespace ptbsp

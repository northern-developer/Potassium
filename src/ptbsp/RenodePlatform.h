#pragma once
#include <string>
#include <vector>

#include "ptasm/cpu/BoardFile.h"

namespace ptbsp {

/// The board's Renode platform description, `board.repl` (plan
/// 0.3:E19.T86): its memory, its devices as their types' `renode` entries
/// say, and the CPU: Renode's own for the processor, or `cpuClass` when it
/// isn't empty. Empty when Renode has no CPU for the processor; a problem
/// (a device whose type has no `renode` entry, a connection or property the
/// entry lacks) goes to `problems`.
[[nodiscard]] std::string renodePlatform(const ptasm::BoardFiles& files, const std::string& cpuClass,
                                         std::vector<std::string>& problems);

} // namespace ptbsp

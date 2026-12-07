#pragma once
#include <string>

#include "ptasm/cpu/BoardFile.h"

namespace ptbsp {

/// The board's linker script, in GNU ld's language (plan 0.3:E6.T1): its
/// memory regions, the sections in its load region, the vectors where the
/// system file puts them, and the symbols start-up code reads, by
/// picolibc's names.
[[nodiscard]] std::string linkerScript(const ptasm::BoardFiles& files);

} // namespace ptbsp

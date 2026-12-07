#pragma once
#include <filesystem>
#include <string>

#include "ptasm/cpu/BoardFile.h"

namespace ptbsp {

/// The processor's start-up template, `<CPU>.start.asm` beside its machine
/// file (plan 0.3:E6.T2).
[[nodiscard]] std::filesystem::path startTemplatePath(const ptasm::BoardFiles& files);

/// `start.asm`: a comment, `.include "board.inc"`, then the template's text.
[[nodiscard]] std::string startCode(const ptasm::BoardFiles& files, const std::string& templateText);

/// `board.inc`: every `.EQU PTBSP_*` constant ptbsp generates: the stop
/// device's register, its pass and fail values, and where an exit status goes
/// in it; each device's base and registers; and, with `withTrap`, the trap
/// entry's (the frame's layout, the red zone, the tables' sizes).
[[nodiscard]] std::string boardInclude(const ptasm::BoardFiles& files, bool withTrap);

/// The processor's trap template, `<CPU>.trap.asm` beside its machine file
/// (plan 0.3:E6.T3).
[[nodiscard]] std::filesystem::path trapTemplatePath(const ptasm::BoardFiles& files);

/// The trap entry, appended to `start.asm`: a weak
/// `<name>_handler` for each exception and interrupt, and tables of them
/// by number; the template's slot (between `; ptbsp: each vector` and
/// `; ptbsp: end`) once per fixed vector; then the rest of the template.
[[nodiscard]] std::string trapCode(const ptasm::BoardFiles& files, const std::string& templateText);

} // namespace ptbsp

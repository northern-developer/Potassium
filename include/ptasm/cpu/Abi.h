#pragma once
#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>

#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/Problems.h"

/// The machine file's "abi" block (plan 0.2:E5.T1): the calling
/// convention a compiler and a debugger need. ptasm itself doesn't use
/// it; it checks the block's shape, its values and its register names.
namespace ptasm {

/// Checks `json["abi"]` (if any) and keeps it on `machine`; registers
/// must be register-list names or R<n>, the breakpoint one of
/// `instructions`' mnemonics.
void readAbi(const nlohmann::json& json, Machine& machine, const InstructionSet& instructions, Problems& problems);

/// A register's DWARF number (plan 0.2:E4.T3): a register-list name's
/// "dwarf", or R<n>'s (its whole register's entry, else n); none if it
/// has none, or isn't a register.
[[nodiscard]] std::optional<int> dwarfNumber(const Machine& machine, const std::string& name);

/// What a CIE says (plan 0.2:E4.T3), from abi.unwind, each fact worked
/// out when left out: the CFA register from abi.stack, at offset 0 with a
/// link register (abi.link, also the return-address column) or the
/// address size without one (the return address pushed, saved at CFA
/// minus the address size, in the pc's column); code alignment 1, as
/// LLVM's; data alignment the address size, negative for a stack growing
/// down.
struct UnwindRules {
	int cfa{}; ///< the CFA register's DWARF number at entry
	int64_t cfaOffset{}; ///< the CFA's offset from it at entry
	int returnColumn{}; ///< the DWARF column of the return address
	std::optional<int64_t> returnAt; ///< the return address's distance below the CFA at entry
	int64_t codeAlign = 1; ///< the code alignment factor
	int64_t dataAlign{}; ///< the data alignment factor; negative for a stack growing down
};
/// None, with `problem` saying why, when the machine file can't give one.
[[nodiscard]] std::optional<UnwindRules> unwindRules(const Machine& machine, std::string& problem);

} // namespace ptasm

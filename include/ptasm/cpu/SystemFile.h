#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/assembler/Diagnostics.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/Problems.h"

/// The system file, `<CPU>.system.json` beside the machine file (plan
/// 0.3:E1.T1): what an emulator needs beyond the instruction set. Its
/// special registers' fields, access and reset values, its exceptions and
/// how one is taken, its interrupt inputs, privilege, and misaligned
/// memory. ptasm assembles without it; `--check-system` checks it against
/// its machine file.
namespace ptasm {

/// A register's field: bits hi to lo.
struct SystemField {
	int hi{}; ///< its highest bit
	int lo{}; ///< its lowest bit
	std::map<std::string, int64_t> values; ///< named values, if any
	bool readOnly = false; ///< a write leaves it unchanged
	std::optional<int64_t> fixed; ///< it always reads this value
};

/// A register as the system file describes it: one of the machine file's,
/// or one only the system file knows, in a space at an index.
struct SystemRegister {
	std::string space; ///< a register only the system file knows: its space
	int64_t index{}; ///< and its index there
	bool systemOnly = false; ///< not in the machine file's register list
	int bits{}; ///< its width
	std::map<std::string, SystemField> fields; ///< by name
	std::vector<std::string> effects; ///< what a write does, from the catalogue
	std::string read; ///< the lowest mode that may read it; empty for the default
	std::string write; ///< and write it
	bool readOnly = false; ///< a write leaves it unchanged
	int64_t reset{}; ///< its value after reset
};

/// What a register space does where no register is.
struct SystemSpace {
	bool ignore = false; ///< "unlisted": "ignore": a write does nothing, a read gives 0
	std::string trap; ///< "unlisted": {"trap": name}: the exception raised; empty for none
	std::string accessFromAddress; ///< a named rule giving each register's access from its address
};

/// One exception: its number, vector, priority and what it saves.
struct ExceptionKind {
	int number{}; ///< its number
	std::map<std::string, int> numberByMode; ///< or its number in each mode (RISC-V's ECALL)
	uint64_t vector{}; ///< where it starts
	std::string vectorFrom; ///< or the register or field holding it, read in place ("mtvec.BASE")
	int priority{}; ///< 1 is the first taken
	std::string pc; ///< "this" or "next": the PC it saves
	/** What it saves as the address: "data", "fetch", "instruction" (its
	    bits), "zero" (RISC-V's mtval), or "none" (nothing is written). */
	std::string address;
	std::vector<std::string> raisedBy; ///< trap, decode, privilege, access, memory, interrupt
	bool fromInterrupt = false; ///< no number of its own: each interrupt raising it gives one
};

/// A timer in the CPU raising an interrupt input: its count matches
/// `compare`, then its `mode` field's named value says what it does next.
struct SystemTimer {
	std::string count; ///< the register counting at the board's clock
	std::string compare; ///< the register or field its count is compared with
	std::string mode; ///< the field whose named values are disabled, restart, oneShot, continuous
	std::string enable; ///< the bit that lets a match set the input's pending bit
};

/// One of the CPU's interrupt inputs, the names a board wires devices to.
struct SystemInterrupt {
	std::string raises; ///< the exception taking it raises
	std::optional<int> number; ///< the number saved for it, in place of its exception's
	std::optional<int> priority; ///< among interrupts taken together, 1 first
	std::vector<std::string> enable; ///< each register or field must be set for it to be taken
	std::string pending; ///< the register or field showing it pending
	int lines{}; ///< 0 for one input, else its lines: a bit each in a whole register
	std::optional<SystemTimer> timer; ///< a timer in the CPU raising it
};

/// What taking any exception does.
struct ExceptionEntry {
	/// register or field -> "pc", "address", "number", "interrupt" (1 for an
	/// interrupt) or a register or field
	std::map<std::string, std::string> save;
	std::map<std::string, int64_t> set; ///< "SR.SM" or a register -> its value
	std::string delaySlotFlag; ///< the field set when it is taken in a delay slot
	std::string delaySlotPc; ///< "jump": the PC saved then
};

/// The privilege modes and where the current one is held.
struct Privilege {
	std::string mode; ///< a register, or "REG.FIELD"
	std::map<std::string, int64_t> modes; ///< name -> its value there
	std::string violation; ///< the exception a lower mode's access raises
	std::map<std::string, std::string> interruptEnable; ///< mode -> the field an interrupt needs set in it
};

/// What a misaligned load and store do: "allow", or an exception's name.
struct Misaligned {
	std::string load = "allow"; ///< a load
	std::string store = "allow"; ///< a store
};

/// A model's own values: reset values and misaligned access.
struct SystemModel {
	std::map<std::string, int64_t> reset; ///< register -> value
	std::optional<Misaligned> misaligned; ///< its own, if it has one
};

/// The system file, checked.
struct System {
	std::map<std::string, SystemRegister> registers; ///< by name, as written
	std::map<std::string, SystemSpace> spaces; ///< by the machine file's space name
	std::map<std::string, ExceptionKind> exceptions; ///< by name
	std::map<std::string, SystemInterrupt> interrupts; ///< by name
	ExceptionEntry entry; ///< taking any exception
	Privilege privilege; ///< the modes
	Misaligned misaligned; ///< what a misaligned access does
	std::map<std::string, SystemModel> models; ///< by the machine file's model names
	int64_t resetPc{}; ///< PC after reset: "registers": {"PC": {"reset": ...}}
	bool hasResetPc{}; ///< whether the file gives it; RISC-V leaves it to the implementation
};

/// The system file's path for a machine file: "machines/OR1K.json" ->
/// "machines/OR1K.system.json".
[[nodiscard]] std::string systemPathFor(const std::string& cpuPath);

/// The system file read against its machine file; `name` is how -m names the
/// machine file ("OR1K"), which its "cpu" must say. Every problem goes to
/// `problems`.
[[nodiscard]] System loadSystem(const nlohmann::json& json, const LoadedCpu& cpu, const std::string& name,
                                Problems& problems);

/// The system file beside a loaded machine file (`cpuPath`), read against
/// it; each problem reported as an error at the system file. Nothing when
/// it can't be read.
[[nodiscard]] std::optional<System> loadSystemFile(const std::string& cpuPath, const LoadedCpu& cpu,
                                                   Diagnostics& diagnostics);

} // namespace ptasm

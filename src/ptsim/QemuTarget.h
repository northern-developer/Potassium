#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/BoardFile.h"
#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/SystemFile.h"

#include "DecodeTree.h"
#include "Emulator.h"
#include "ptasm/util/Bits.h"
#include "ptasm/util/Text.h"

namespace ptsim {

using ptasm::fill;
using ptasm::hex;
using ptasm::ident;
using ptasm::lower;
using ptasm::mask;
using ptasm::upper;

struct QemuTarget;

/// `from`'s entries added to `into`, as the writers' template keys and
/// files are joined: a key both have is a problem, "WHAT 'KEY' is made
/// twice", and keeps `into`'s value.
void mergeNew(std::map<std::string, std::string>& into, std::map<std::string, std::string> from,
              const std::string& what, Problems& problems);

/// Each exception's name as a C string, one a line, in the order of
/// `target.exceptions`: cpu.h's exception_names.
[[nodiscard]] std::string exceptionNames(const QemuTarget& target);

/// A problem for each marker fill left in a written file, "FILE: template
/// marker @KEY@ has no value", one per marker.
void checkFilled(const std::map<std::string, std::string>& files, Problems& problems);

/// A flag the semantics name (SR's F): a TCG global of its own, kept in
/// the CPU state as 0 or 1, and a bit of its register.
struct TargetFlag {
    std::string name; ///< as the register list spells it
    std::string ident; ///< its C name: `F`
    std::string reg; ///< the register it is a bit of
    int bit{}; ///< where it sits there
};

/// A register outside the general ones: one in a space (SR, EPCR), or a
/// hidden one. A flags register keeps its other bits here; its flags are
/// globals of their own.
struct TargetRegister {
    std::string name; ///< as the register list spells it
    std::string ident; ///< its C name
    int bits{}; ///< its width
    std::string space; ///< its space; empty for a hidden one
    int index{}; ///< its address there
    bool flags = false; ///< it holds flags
    // From the system file, when there is one:
    std::string read; ///< the lowest mode that may read it through its space; empty for any
    std::string write; ///< and write it
    bool readOnly = false; ///< a write leaves it unchanged
    uint64_t kept{}; ///< the bits a write leaves unchanged: its read-only fields
    uint64_t fixedMask{}; ///< the bits that always read as fixedValue's
    uint64_t fixedValue{};
    int64_t reset{}; ///< its value after reset
    bool named = false; ///< the semantics name it (not only through its space): the translator keeps it as a global
    std::map<std::string, std::pair<int, int>> fields; ///< each field's highest and lowest bit
};

/// What a QEMU target needs of the machine file: its name, its general
/// registers, flags, other registers and spaces, its exceptions, and its
/// instructions as the decoder has them.
/// One of GDB's registers, in its order: what it reads.
struct GdbEntry {
    std::string name; ///< GDB's name for it
    int general = -1; ///< a general register's number; -1 for another
    bool pc = false; ///< the PC
    std::string reg; ///< a register outside the general ones, by name
    std::string type; ///< its type in the target description: int, code_ptr, data_ptr, or "flags" for its fields
};

struct QemuTarget {
    std::string name; ///< QEMU's name for it: `or1ka`
    std::string upper; ///< the same in capitals, for C's macros and types
    std::string source; ///< the machine file's name, for the files' headers
    std::string cpuName; ///< the machine file's
    int regCount{}; ///< general registers R0 to R<regCount-1>
    int regBits{}; ///< their width
    int insnBits{}; ///< the widest instructions' width
    int shortBits{}; ///< the narrower width of a CPU with two; 0 with one
    /// With two widths, the bits of an instruction's first halfword that are
    /// all 1 in a 32-bit instruction only; 0 when no such rule exists.
    uint32_t longMask = 0;
    bool bigEndian = false; ///< the byte order of numbers in memory
    bool relAfter = false; ///< a pcrel field counts from the next instruction
    std::map<int, int64_t> constants; ///< a general register that reads as a constant (OR1K's r0), by number
    std::map<std::string, int> generalNames; ///< a register-list name of a general register, lower case, to its number
    std::vector<TargetFlag> flags; ///< every flag
    std::vector<TargetRegister> registers; ///< every register outside the general ones
    std::map<std::string, int> spaces; ///< each register space, with its addresses' width
    std::vector<std::string> exceptions; ///< "decode" first, then each trap the semantics raise
    std::vector<DecodedInstruction> instructions; ///< as insns.decode has them
    const ptasm::InstructionSet* isa = nullptr; ///< the loaded CPU's, for the instructions' fields
    int maxDelay{}; ///< the longest delay slot
    bool privileged = false; ///< an instruction is `privileged`
    std::optional<ptasm::System> system; ///< the system file, when the machine file has one
    std::string gdbFeature; ///< the machine file's `debug.gdb` feature; empty without one
    std::string gdbArchitecture; ///< its architecture, as GDB names it; empty for none
    /// GDB's registers in its order: the machine file's `debug.gdb`, else
    /// the general ones, the PC, then each flags register.
    std::vector<GdbEntry> gdb;
};

/// The target, from the loaded machine file and its system file, if it
/// has one; each reason it can't be written goes to `problems`.
[[nodiscard]] QemuTarget qemuTarget(const LoadedCpu& cpu, const std::optional<ptasm::System>& system,
                                    const std::string& name, const std::string& source,
                                    Problems& problems);

/// translate.c: a function per instruction, from its semantics, and the
/// translator's loop.
[[nodiscard]] std::string translateC(const QemuTarget& target, Problems& problems);

/// One instruction's `trans_` function, its names (constants, the CPU
/// state, temporaries' release) the emulator's: the body `translateC`
/// writes, for another emulator's frame.
[[nodiscard]] std::string translateInstruction(const QemuTarget& target, const DecodedInstruction& decoded,
                                               Problems& problems, const Emulator& emulator);

/// The target's other files, by name: the CPU state (cpu.h, cpu.c and
/// their parameters), the helpers, and QEMU's build files for the folder.
[[nodiscard]] std::map<std::string, std::string> cpuFiles(const QemuTarget& target, Problems& problems);

/// The pieces cpu.h, cpu.c and helper.c are filled from, by their templates'
/// keys: the state, the system file's parts, the access helpers. Another
/// emulator's frame takes the pieces it shares.
[[nodiscard]] std::map<std::string, std::string> cpuValues(const QemuTarget& target, Problems& problems);

/// tlib's translate.c (Renode's translation library): the same instruction
/// bodies in tlib's names, in tlib's loop.
[[nodiscard]] std::string translateTlibC(const QemuTarget& target, Problems& problems);

/// The files of tlib's `arch/<name>/` (Renode's translation library), by
/// name: everything `ptsim renode` writes but the decoder.
[[nodiscard]] std::map<std::string, std::string> renodeFiles(const QemuTarget& target, Problems& problems);

/// A register's value as C reads it from the state (`env`).
[[nodiscard]] std::string readOf(const QemuTarget& target, const TargetRegister& reg);

/// The C statement writing `value` to a register as the CPU does: its
/// read-only and fixed bits kept (`<name>_put_<REG>`).
[[nodiscard]] std::string putOf(const QemuTarget& target, const TargetRegister& reg, const std::string& value);

/// "SR" or "SR.SM": the register, and the field's bits (the whole register
/// for none).
struct Place {
    const TargetRegister* reg = nullptr;
    int hi{};
    int lo{};
};

/// The place a system file names; a name ptsim keeps no register or
/// field for goes to `problems`.
[[nodiscard]] Place placeOf(const QemuTarget& target, const std::string& text, Problems& problems);

/// A place's value as C reads it.
[[nodiscard]] std::string readPlace(const QemuTarget& target, const Place& place);

/// The statement writing `value` to the state, bits as given, with no
/// rule of the register's applied: a device's or the CPU's own write.
[[nodiscard]] std::string rawWrite(const QemuTarget& target, const TargetRegister& reg, const std::string& value);

/// The system file's entry for a register, or nullptr.
[[nodiscard]] const ptasm::SystemRegister* systemRegisterOf(const QemuTarget& target, const TargetRegister& reg);

/// The interrupt inputs' parts of cpu.h and cpu.c, by their templates'
/// keys (plan 0.3:E18.T63): the board's lines into the CPU, the check of
/// which input is taken, and a timer in the CPU; all empty without
/// interrupts.
[[nodiscard]] std::map<std::string, std::string> interruptParts(const QemuTarget& target,
                                                                Problems& problems);

/// The register named, or nullptr.
[[nodiscard]] const TargetRegister* registerNamed(const QemuTarget& target, const std::string& name);

/// The parts of cpu.h, cpu.c and helper.c the system file gives, by their
/// templates' keys: the exceptions, their entry, reset, access checks and
/// misaligned access; without a system file, an exception stops the CPU.
[[nodiscard]] std::map<std::string, std::string> systemParts(const QemuTarget& target,
                                                             Problems& problems);

/// QEMU's configuration of the target, `configs/target.mak` (QEMU's
/// `configs/targets/<name>-softmmu.mak`) and `configs/devices.mak` (its
/// `configs/devices/<name>-softmmu/default.mak`).
[[nodiscard]] std::map<std::string, std::string> configFiles(const QemuTarget& target);

/// The board's files, in `board/` (QEMU's `hw/<name>/`): the machine, named
/// as the board file is, made of QEMU's devices; its Kconfig and its build.
/// A device type ptsim has no QEMU model for goes to `problems`.
[[nodiscard]] std::map<std::string, std::string> boardFiles(const QemuTarget& target, const ptasm::BoardFiles& files,
                                                            Problems& problems);

/// A device ptsim writes itself, its QEMU type named for the target: a
/// board's device whose QEMU model needs QEMU's own CPU (plan 0.3:E18.T63).
struct OwnDevice {
    std::string file;   ///< in `board/`: `clint.c`
    std::string type;   ///< its QOM type: `riscv32a-clint`
    std::string source; ///< the file's text, after its header
};

/// ptsim's own model of a device type, by its `compatible`: the CLINT
/// and the PLIC; nothing for another type.
[[nodiscard]] std::optional<OwnDevice> ownDevice(const QemuTarget& target, const std::string& typeName,
                                                 const ptasm::DeviceType& type, bool bigEndian,
                                                 Problems& problems);

/// The C name of an exception's number: `OR1KA_EXCP_SYSCALL`.
[[nodiscard]] std::string exceptionMacro(const QemuTarget& target, const std::string& exception);

/// The lines every generated file starts with, each after `comment`
/// ("/*"-style files give " *"): what it is, from which machine file, and
/// the licence.
[[nodiscard]] std::string fileHeader(const QemuTarget& target, const std::string& what, const std::string& comment);

} // namespace ptsim

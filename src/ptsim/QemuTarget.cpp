#include "Problem.h"
#include "QemuTarget.h"
#include "ptasm/util/Text.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "ptasm/cpu/Cpu.h"
#include "ptasm/cpu/InstructionSet.h"
#include "ptasm/cpu/Machine.h"
#include "ptasm/cpu/Semantics.h"
#include "ptasm/cpu/SystemFile.h"

#include "DecodeTree.h"

namespace ptsim {
namespace {

constexpr int kWord = 32; // the only register width ptsim writes, so far
constexpr int kHalf = 16;

// Each name a statement uses ("mstatus.MPP" as "mstatus"), upper case.
// NOLINTNEXTLINE(misc-no-recursion): statements nest.
void collectNames(const ptasm::SemNode& node, std::set<std::string>& names) {
    if (node.kind == ptasm::SemNode::Kind::name) {
        names.insert(upper(node.name.substr(0, node.name.find('.'))));
    }
    for (const ptasm::SemNode& arg : node.args) {
        collectNames(arg, names);
    }
}

void addRegister(QemuTarget& target, const Register& reg, int regBits, Problems& problems) {
    if (!reg.alias.empty() || !reg.parent.empty()) {
        return; // another name for, or a part of, a register listed in its own right
    }
    if (reg.number) {
        target.generalNames[lower(reg.name)] = *reg.number;
        if (reg.constant) {
            target.constants[*reg.number] = *reg.constant;
        }
        if (!reg.flags.empty()) {
            problems.emplace_back("register '" + reg.name + "': ptsim keeps flags in a register outside the general ones only");
        }
        return;
    }
    if (reg.role == "pc") {
        return;
    }
    if (reg.space.empty() && !reg.hidden) {
        return;
    }
    target.registers.push_back({.name = reg.name,
                                .ident = ident(reg.name),
                                .bits = reg.bits != 0 ? reg.bits : regBits,
                                .space = reg.space,
                                .index = reg.index,
                                .flags = !reg.flags.empty()});
    for (const auto& [flag, bit] : reg.flags) {
        target.flags.push_back({.name = flag, .ident = ident(flag), .reg = reg.name, .bit = bit});
    }
}

// A register as the system file describes it: its access, reset value,
// fields, and the bits a write can't change.
void applySystem(TargetRegister& reg, const ptasm::SystemRegister& entry) {
    reg.read = entry.read;
    reg.write = entry.write;
    reg.readOnly = entry.readOnly;
    reg.reset = entry.reset;
    for (const auto& [field, bits] : entry.fields) {
        reg.fields[field] = {bits.hi, bits.lo};
        uint64_t const width = (uint64_t{1} << static_cast<unsigned>(bits.hi - bits.lo + 1)) - 1;
        uint64_t const place = width << static_cast<unsigned>(bits.lo);
        if (bits.fixed) {
            reg.fixedMask |= place;
            reg.fixedValue |= (static_cast<uint64_t>(*bits.fixed) & width) << static_cast<unsigned>(bits.lo);
        } else if (bits.readOnly) {
            reg.kept |= place;
        }
    }
}

// The system file's registers: those the machine file lists gain their
// access, reset and fields; those only the system file knows, in a space,
// are added.
void addSystem(QemuTarget& target, const ptasm::System& system) {
    for (const auto& [name, entry] : system.registers) {
        auto const found = std::ranges::find_if(target.registers, [&](const TargetRegister& reg) {
            return upper(reg.name) == upper(name);
        });
        if (found != target.registers.end()) {
            applySystem(*found, entry);
            continue;
        }
        if (!entry.systemOnly || entry.space.empty()) {
            continue; // a general register, or the PC
        }
        TargetRegister reg{.name = name,
                           .ident = ident(name),
                           .bits = entry.bits != 0 ? entry.bits : target.regBits,
                           .space = entry.space,
                           .index = static_cast<int>(entry.index)};
        applySystem(reg, entry);
        target.registers.push_back(reg);
    }
}

// The list's register of that name, any case; null for none.
const Register* listedOnly(const Machine& machine, const std::string& name) {
    auto const found = std::ranges::find_if(machine.registers,
                                            [&](const Register& reg) { return upper(reg.name) == upper(name); });
    return found == machine.registers.end() ? nullptr : &*found;
}

// The same, an alias followed to the register it names (an alias names no alias).
const Register* listed(const Machine& machine, const std::string& name) {
    const Register* reg = listedOnly(machine, name);
    return reg != nullptr && !reg->alias.empty() ? listedOnly(machine, reg->alias) : reg;
}

// A general register's type for GDB, from the "abi" block: the stack, frame
// and global pointers point at data, the link register at code.
std::string pointerType(const Machine& machine, int number) {
    std::string const name = "R" + std::to_string(number);
    auto const names = [&](const nlohmann::json& value) {
        return value.is_string() && upper(value.get<std::string>()) == name;
    };
    const nlohmann::json& abi = machine.abi;
    if (!abi.is_object()) {
        return "int";
    }
    if (abi.contains("link") && names(abi.at("link"))) {
        return "code_ptr";
    }
    for (const char* key : {"stack", "frame", "globalPointer"}) {
        if (abi.contains(key) && abi.at(key).is_object() && abi.at(key).contains("register") &&
            names(abi.at(key).at("register"))) {
            return "data_ptr";
        }
    }
    return "int";
}

// One `debug.gdb` register: a general register, the PC, or one kept outside them.
GdbEntry gdbEntry(const QemuTarget& target, const Machine& machine, const GdbRegister& wanted,
                  Problems& problems) {
    GdbEntry entry{.name = wanted.name, .general = -1, .pc = false, .reg = {}, .type = "int"};
    const Register* reg = listed(machine, wanted.reg);
    std::string const name = upper(wanted.reg);
    if (name == "PC" || (reg != nullptr && reg->role == "pc" && !reg->number)) {
        entry.pc = true;
        entry.type = "code_ptr";
    } else if (reg != nullptr && reg->number && reg->bits == 0 && reg->parent.empty()) {
        entry.general = *reg->number;
    } else if (reg == nullptr && name.size() > 1 && name.front() == 'R' &&
               std::ranges::all_of(name.substr(1), [](char digit) { return digit >= '0' && digit <= '9'; })) {
        entry.general = std::stoi(name.substr(1));
    } else if (registerNamed(target, wanted.reg) != nullptr) {
        entry.reg = registerNamed(target, wanted.reg)->name;
        const ptasm::SystemRegister* known = systemRegisterOf(target, *registerNamed(target, wanted.reg));
        if (known != nullptr && std::ranges::find(known->effects, "previousPc") != known->effects.end()) {
            entry.type = "code_ptr"; // an instruction's address (plan 0.3:E18.T63)
        }
    } else {
        problems.emplace_back("debug.gdb: GDB's '" + wanted.name + "' reads '" + wanted.reg +
                           "', which ptsim doesn't keep: a whole register is needed");
    }
    if (!entry.reg.empty() && registerNamed(target, entry.reg)->flags) {
        entry.type = "flags";
    } else if (entry.general >= 0) {
        entry.type = pointerType(machine, entry.general);
    }
    return entry;
}

// GDB's registers in its order: the machine file's, else the general ones,
// the PC, then each flags register.
void gdbLayout(QemuTarget& target, const Machine& machine, Problems& problems) {
    if (machine.gdb) {
        target.gdbFeature = machine.gdb->feature;
        target.gdbArchitecture = machine.gdb->architecture;
        for (const GdbRegister& wanted : machine.gdb->registers) {
            target.gdb.push_back(gdbEntry(target, machine, wanted, problems));
        }
        return;
    }
    for (int number = 0; number < target.regCount; ++number) {
        target.gdb.push_back({.name = "r" + std::to_string(number), .general = number, .pc = false, .reg = {},
                              .type = "int"});
    }
    target.gdb.push_back({.name = "pc", .general = -1, .pc = true, .reg = {}, .type = "code_ptr"});
    for (const TargetRegister& reg : target.registers) {
        if (reg.flags) {
            target.gdb.push_back({.name = lower(reg.name), .general = -1, .pc = false, .reg = reg.name, .type = "int"});
        }
    }
}

constexpr uint32_t kHalfMask = 0xffffU;

// The two widths' length rule, from the forms' fixed bits: the bits of the
// first halfword every 32-bit pattern fixes to 1, when each 16-bit pattern
// fixes one of them to 0.
void lengthRule(QemuTarget& target) {
    for (const DecodedInstruction& instruction : target.instructions) {
        if (instruction.width < target.insnBits) {
            target.shortBits = instruction.width;
        }
    }
    if (target.shortBits != kHalf || target.insnBits != kWord) {
        return;
    }
    unsigned const first = target.bigEndian ? kHalf : 0U; // where the first halfword sits in a word
    uint32_t ones = kHalfMask;
    for (const DecodedInstruction& instruction : target.instructions) {
        if (instruction.width == kWord) {
            ones &= (instruction.fixedMask & instruction.fixedValue) >> first;
        }
    }
    for (const DecodedInstruction& instruction : target.instructions) {
        if (instruction.width == kHalf && (instruction.fixedMask & ~instruction.fixedValue & ones) == 0) {
            return;
        }
    }
    target.longMask = ones;
}

} // namespace

const TargetRegister* registerNamed(const QemuTarget& target, const std::string& name) {
    auto const found = std::ranges::find_if(
        target.registers, [&](const TargetRegister& reg) { return upper(reg.name) == upper(name); });
    return found == target.registers.end() ? nullptr : &*found;
}

QemuTarget qemuTarget(const LoadedCpu& cpu, const std::optional<ptasm::System>& system, const std::string& name,
                      const std::string& source, Problems& problems) {
    const Machine& machine = cpu.machine;
    QemuTarget target;
    target.name = name;
    target.upper = upper(ident(name));
    target.source = source;
    target.cpuName = machine.cpuName;
    target.regCount = machine.description.regCount;
    target.regBits = machine.description.regBits;
    target.bigEndian = machine.description.byteOrder == ByteOrder::big;
    target.relAfter = machine.description.relOffset == RelOffset::after;
    if (target.regBits != kWord) {
        problems.emplace_back("ptsim writes 32-bit targets only; the general registers are " +
                           std::to_string(target.regBits) + " bits");
    }
    for (const Register& reg : machine.registers) {
        addRegister(target, reg, target.regBits, problems);
    }
    for (const auto& [space, definition] : machine.spaces) {
        target.spaces[space] = definition.bits;
    }
    target.system = system;
    if (system) {
        addSystem(target, *system);
    }
    target.isa = &cpu.cpu.isa();
    Problems decoding; // the decoder's own problems, which decodeTree reports
    target.instructions = decodedInstructions(cpu, decoding);
    std::vector<std::string> traps;
    std::set<std::string> names;
    for (const DecodedInstruction& instruction : target.instructions) {
        target.insnBits = std::max(target.insnBits, instruction.width);
        target.maxDelay = std::max(target.maxDelay, instruction.encoding->delaySlot);
        target.privileged = target.privileged || instruction.encoding->privileged.has_value();
        const std::optional<std::string>& semantics = instruction.encoding->semantics;
        if (!semantics) {
            continue;
        }
        std::string error;
        std::optional<std::vector<ptasm::SemNode>> const statements = ptasm::parseSemantics(*semantics, error);
        for (const ptasm::SemNode& statement : statements.value_or(std::vector<ptasm::SemNode>{})) {
            ptasm::collectTraps(statement, traps);
            collectNames(statement, names);
        }
    }
    lengthRule(target);
    for (TargetRegister& reg : target.registers) {
        // RISC-V's misa says C when the model has 16-bit instructions.
        if (reg.name == "misa" && target.shortBits != 0) {
            reg.reset |= 1U << 2U;
        }
        reg.named = names.contains(upper(reg.name));
    }
    gdbLayout(target, machine, problems);
    if (!system) {
        target.exceptions.emplace_back("decode");
        target.exceptions.insert(target.exceptions.end(), traps.begin(), traps.end());
        return target;
    }
    // The system file's exceptions, by number (its loader has checked that
    // each trap is one of them).
    std::vector<std::pair<int, std::string>> numbered;
    for (const auto& [exception, kind] : system->exceptions) {
        numbered.emplace_back(kind.number, exception);
    }
    std::ranges::sort(numbered);
    for (const auto& [number, exception] : numbered) {
        target.exceptions.push_back(exception);
    }
    return target;
}

std::string exceptionMacro(const QemuTarget& target, const std::string& exception) {
    return target.upper + "_EXCP_" + upper(ident(exception));
}

std::string fileHeader(const QemuTarget& target, const std::string& what, const std::string& comment) {
    return comment + " " + what + " for " + target.source + ", written by ptsim; don't edit it.\n" + comment +
           " SPDX-License-Identifier: MIT\n" + comment + " The machine file it was written from keeps its own licence.\n";
}

void mergeNew(std::map<std::string, std::string>& into, std::map<std::string, std::string> from,
              const std::string& what, Problems& problems) {
    for (auto& [key, value] : from) {
        if (!into.emplace(key, std::move(value)).second) {
            problems.emplace_back(std::format("{} '{}' is made twice", what, key));
        }
    }
}

void checkFilled(const std::map<std::string, std::string>& files, Problems& problems) {
    for (const auto& [file, text] : files) {
        for (const std::string& marker : ptasm::leftoverMarkers(text)) {
            problems.emplace_back(std::format("{}: template marker {} has no value", file, marker));
        }
    }
}

std::string exceptionNames(const QemuTarget& target) {
    std::string names;
    for (const std::string& exception : target.exceptions) {
        names += "    \"" + exception + "\",\n";
    }
    return names;
}

} // namespace ptsim

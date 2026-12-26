// The parts of the CPU's files the system file gives (plan 0.3:E18.T59):
// how a register is written, the privilege mode, taking an exception,
// reset, and misaligned access. Written fresh for ptsim: the text below is
// ptasm's, under its licence.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/SystemFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

constexpr int kWord = 32;
constexpr int kBitsPerByte = 8;

std::string upperOf(std::string text) {
    for (char& letter : text) {
        letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
    }
    return text;
}

std::string writePlace(const QemuTarget& target, const Place& place, const std::string& value) {
    if (place.lo == 0 && place.hi == place.reg->bits - 1) {
        return putOf(target, *place.reg, value);
    }
    uint64_t const bits = mask(place.hi - place.lo + 1);
    return putOf(target, *place.reg,
                 "(" + readOf(target, *place.reg) + " & ~" + hex(bits << static_cast<unsigned>(place.lo)) + ") | ((" +
                     value + " & " + hex(bits) + ") << " + std::to_string(place.lo) + ")");
}

// Whether `text` ("TTMR" or "TTMR.IP") is in the register.
bool inRegister(const std::string& text, const TargetRegister& reg) {
    return upperOf(text.substr(0, text.find('.'))) == upperOf(reg.name);
}

// The timer whose count the register is, or whose fields it holds.
const ptasm::SystemTimer* timerOf(const QemuTarget& target, const TargetRegister& reg, bool count) {
    if (!target.system) {
        return nullptr;
    }
    for (const auto& [name, input] : target.system->interrupts) {
        if (input.timer && (count ? inRegister(input.timer->count, reg) : inRegister(input.timer->mode, reg))) {
            return &*input.timer;
        }
    }
    return nullptr;
}

// Whether the register holds an interrupt input's pending bit: a write
// to it may change what is pending.
bool holdsPending(const QemuTarget& target, const TargetRegister& reg) {
    return target.system && std::ranges::any_of(target.system->interrupts, [&](const auto& item) {
               return inRegister(item.second.pending, reg);
           });
}

// The pending bit a timer's match sets, when it is in the register.
std::string timerPending(const QemuTarget& target, const TargetRegister& reg) {
    if (!target.system) {
        return "";
    }
    for (const auto& [name, input] : target.system->interrupts) {
        if (input.timer && inRegister(input.pending, reg)) {
            return input.pending;
        }
    }
    return "";
}

// A `warl` register's fields with named values: written another value, a
// field keeps the one it had (plan 0.3:E18.T63).
void warlFields(std::ostringstream& text, const QemuTarget& target, const TargetRegister& reg,
                const ptasm::SystemRegister& entry) {
    for (const auto& [name, field] : entry.fields) {
        uint64_t const bits = mask(field.hi - field.lo + 1);
        if (field.values.empty() || field.values.size() > bits) {
            continue; // nothing named, or every value legal
        }
        std::string const inPlace = hex(bits << static_cast<unsigned>(field.lo)) + "u";
        text << "    switch ((value >> " << field.lo << ") & " << hex(bits) << ") { /* " << name << " */\n";
        for (const auto& [legal, number] : field.values) {
            text << "    case " << number << ": /* " << legal << " */\n";
        }
        text << "        break;\n    default:\n        value = (value & ~" << inPlace << ") | (" << readOf(target, reg)
             << " & " << inPlace << ");\n        break;\n    }\n";
    }
}

// The effects ptsim writes (plan 0.3:E18.T63); another is refused by name.
void checkEffects(const QemuTarget& target, const TargetRegister& reg, const ptasm::SystemRegister& entry,
                  Problems& problems) {
    static const std::set<std::string> kWritten = {"jump",       "modeChange",   "interruptRecheck", "levelStatus",
                                                   "timerControl", "warl",        "previousPc"};
    for (const std::string& effect : entry.effects) {
        if (!kWritten.contains(effect)) {
            problems.emplace_back(InFile::system, "register '" + reg.name + "': ptsim doesn't write the effect '" + effect + "' yet");
        } else if (effect == "timerControl" && timerOf(target, reg, true) == nullptr &&
                   timerOf(target, reg, false) == nullptr) {
            problems.emplace_back(InFile::system, "register '" + reg.name + R"(': "timerControl" but no interrupt's "timer" names it)");
        }
    }
}

bool hasEffect(const ptasm::SystemRegister* entry, const std::string& effect) {
    return entry != nullptr && std::ranges::find(entry->effects, effect) != entry->effects.end();
}

// One register's put: the write a program makes, by the register's rules.
void putOne(std::ostringstream& text, const QemuTarget& target, const TargetRegister& reg,
            Problems& problems) {
    const ptasm::SystemRegister* entry = systemRegisterOf(target, reg);
    if (entry != nullptr) {
        checkEffects(target, reg, *entry, problems);
    }
    text << "\nstatic inline void " << target.name << "_put_" << reg.ident << "(CPUArchState *env, uint32_t value)\n{\n";
    if (reg.readOnly) {
        text << "    /* read-only: a write leaves it unchanged */\n}\n";
        return;
    }
    if (hasEffect(entry, "levelStatus")) {
        text << "    /* levelStatus: its bits are its lines' levels; a write changes nothing */\n}\n";
        return;
    }
    if (timerOf(target, reg, true) != nullptr) {
        text << "    " << target.name << "_timer_set_count(env, value);\n}\n";
        return;
    }
    bool const control = timerOf(target, reg, false) != nullptr;
    if (control) {
        text << "    uint32_t old = " << readOf(target, reg) << ";\n\n";
    }
    if (reg.kept != 0) {
        text << "    value = (value & ~" << hex(reg.kept) << "u) | (" << readOf(target, reg) << " & " << hex(reg.kept)
             << "u);\n";
    }
    if (reg.fixedMask != 0) {
        text << "    value = (value & ~" << hex(reg.fixedMask) << "u) | " << hex(reg.fixedValue) << "u;\n";
    }
    if (hasEffect(entry, "warl")) {
        warlFields(text, target, reg, *entry);
    }
    if (std::string const pending = control ? timerPending(target, reg) : ""; !pending.empty()) {
        Place const bit = placeOf(target, pending, problems);
        std::string const inPlace = hex(mask(bit.hi - bit.lo + 1) << static_cast<unsigned>(bit.lo)) + "u";
        text << "    value = (value & ~" << inPlace << ") | (old & value & " << inPlace << "); /* a 0 clears " << pending
             << ", a 1 keeps it */\n";
    }
    text << "    " << rawWrite(target, reg, "value") << "\n";
    if (control) {
        text << "    " << target.name << "_timer_control(env, old);\n";
    }
    if (holdsPending(target, reg)) {
        text << "    " << target.name << "_update_irq(env);\n";
    }
    text << "}\n";
}

// Each register's put: the write a program makes, its read-only and fixed
// bits kept, by its effects; and the current privilege mode.
std::string puts(const QemuTarget& target, Problems& problems) {
    std::ostringstream text;
    for (const TargetRegister& reg : target.registers) {
        putOne(text, target, reg, problems);
    }
    if (target.system && !target.system->privilege.mode.empty()) {
        Place const mode = placeOf(target, target.system->privilege.mode, problems);
        if (mode.reg != nullptr) {
            text << "\n/* The privilege mode: " << target.system->privilege.mode << ". */\n"
                 << "static inline uint32_t " << target.name << "_mode(const CPUArchState *env)\n{\n"
                 << "    return " << readPlace(target, mode) << ";\n}\n";
        }
    }
    return text.str();
}

// What saving `what` on entry gives, in do_interrupt's variables.
std::string savedValue(const QemuTarget& target, const std::string& what, Problems& problems) {
    if (what == "pc") {
        return "pc";
    }
    if (what == "address") {
        return "address";
    }
    if (what == "number") {
        return "number";
    }
    if (what == "interrupt") {
        return target.system && !target.system->interrupts.empty() ? "env->irq_taken" : "0";
    }
    Place const place = placeOf(target, what, problems);
    return place.reg == nullptr ? "0" : readPlace(target, place);
}

// An exception's number by the mode it was raised in (RISC-V's ECALL).
void numberByMode(std::ostringstream& text, const QemuTarget& target, const ptasm::System& system,
                  const std::string& name, const ptasm::ExceptionKind& kind, Problems& problems) {
    text << "        switch (" << target.name << "_mode(env)) {\n";
    for (const auto& [mode, value] : kind.numberByMode) {
        auto const found = system.privilege.modes.find(mode);
        if (found == system.privilege.modes.end()) {
            std::string problem = "exception '" + name;
            problem += "': no privilege mode '" + mode + "'";
            problems.emplace_back(InFile::system, std::move(problem));
            continue;
        }
        text << "        case " << found->second << ":\n            number = " << value << ";\n            break;\n";
    }
    text << "        default:\n            number = 0;\n            break;\n        }\n";
}

// One exception's case in do_interrupt: its vector, number, the PC and the
// address it saves.
void exceptionCase(std::ostringstream& text, const QemuTarget& target, const ptasm::System& system,
                   const std::string& name, const ptasm::ExceptionKind& kind, Problems& problems) {
    // With two widths, the halfword at the PC gives the instruction's.
    std::string const order = std::string(target.bigEndian ? "MO_BE" : "MO_LE");
    std::string const half = "cpu_ldw_code_mmu(env, env->pc, make_memop_idx(" + order + " | MO_UW, 0), 0)";
    std::string const isLong = "(" + half + " & " + hex(target.longMask) + ") == " + hex(target.longMask);
    std::string const length = target.shortBits == 0 ? std::to_string(target.insnBits / kBitsPerByte)
                                                     : "(" + isLong + " ? 4 : 2)";
    text << "    case " << exceptionMacro(target, name) << ":\n";
    if (kind.vectorFrom.empty()) {
        text << "        vector = " << hex(kind.vector) << ";\n";
    } else {
        // The register's bits where they sit: "mtvec.BASE" is mtvec & ~3.
        Place const place = placeOf(target, kind.vectorFrom, problems);
        if (place.reg != nullptr) {
            text << "        vector = " << readOf(target, *place.reg) << " & "
                 << hex(mask(place.hi - place.lo + 1) << static_cast<unsigned>(place.lo)) << "u;\n";
        }
    }
    if (kind.fromInterrupt) {
        text << "        number = env->irq_number;\n";
    } else if (kind.numberByMode.empty()) {
        text << "        number = " << kind.number << ";\n";
    } else if (!system.privilege.mode.empty()) {
        numberByMode(text, target, system, name, kind, problems);
    }
    bool const byInterrupt = std::ranges::find(kind.raisedBy, "interrupt") != kind.raisedBy.end();
    if (kind.pc == "next" && byInterrupt) {
        // Taken between instructions, the next is the one not yet run.
        text << "        if (!env->irq_taken) {\n            pc = env->pc + " << length << ";\n        }\n";
    } else if (kind.pc == "next") {
        text << "        pc = env->pc + " << length << ";\n";
    }
    if (kind.address == "fetch") {
        text << "        address = env->pc;\n        has_address = true;\n";
    } else if (kind.address == "data") {
        text << "        address = env->fault;\n        has_address = true;\n";
    } else if (kind.address == "zero") {
        text << "        has_address = true;\n";
    } else if (kind.address == "instruction") {
        if (target.insnBits != kWord) {
            problems.emplace_back(InFile::system, "exception '" + name + "': ptsim saves a 32-bit instruction's bits only");
        }
        std::string const word = "cpu_ldl_code_mmu(env, env->pc, make_memop_idx(" + order + " | MO_UL, 0), 0)";
        if (target.shortBits == 0) {
            text << "        address = " << word << ";\n        has_address = true;\n";
        } else { // only a 32-bit instruction's second halfword is read
            text << "        address = " << half << ";\n        if ((address & " << hex(target.longMask) << ") == "
                 << hex(target.longMask) << ") {\n            address = " << word
                 << ";\n        }\n        has_address = true;\n";
        }
    } else if (kind.address != "none") {
        problems.emplace_back(InFile::system, "exception '" + name + "': ptsim can't save the address '" + kind.address + "' yet");
    }
    text << "        break;\n";
}

// do_interrupt's body: the exception taken as the system file's entry
// says: each register saved from the state before, then "set", then the
// delay-slot flag, then the vector.
std::string interruptBody(const QemuTarget& target, const ptasm::System& system, Problems& problems) {
    const ptasm::ExceptionEntry& entry = system.entry;
    int const bytes = target.insnBits / kBitsPerByte;
    std::ostringstream text;
    text << "    CPUArchState *env = cpu_env(cs);\n"
         << (entry.delaySlotFlag.empty() && entry.delaySlotPc.empty() ? "" : "    bool slot = env->delay != 0;\n")
         << "    bool has_address = false;\n"
         << "    uint32_t pc = env->pc;\n"
         << "    uint32_t address = 0;\n"
         << "    uint32_t number;\n"
         << "    uint32_t vector;\n\n"
         << "    switch (cs->exception_index) {\n";
    for (const std::string& name : target.exceptions) {
        exceptionCase(text, target, system, name, system.exceptions.at(name), problems);
    }
    text << "    default:\n        cs->exception_index = -1;\n        return;\n    }\n";
    if (!entry.delaySlotFlag.empty() || !entry.delaySlotPc.empty()) {
        if (target.maxDelay > 1) {
            problems.emplace_back(InFile::system, "ptsim takes an exception in a delay slot of one instruction only");
        }
        if (!entry.delaySlotPc.empty() && entry.delaySlotPc != "jump") {
            problems.emplace_back(InFile::system, "the system file's delay-slot PC '" + entry.delaySlotPc + "': ptsim can't save it yet");
        }
        text << "    if (slot) {\n        pc = env->pc - " << bytes << "; /* the jump's own address */\n    }\n";
    }
    text << "    (void)number;\n";
    int index = 0;
    std::ostringstream writes;
    for (const auto& [where, what] : entry.save) {
        Place const place = placeOf(target, where, problems);
        if (place.reg == nullptr) {
            continue;
        }
        std::string const saved = "save_" + std::to_string(index++);
        text << "    uint32_t " << saved << " = " << savedValue(target, what, problems) << ";\n";
        std::string const write = writePlace(target, place, saved);
        writes << (what == "address" ? "    if (has_address) {\n        " + write + "\n    }\n" : "    " + write + "\n");
    }
    text << "\n" << writes.str();
    for (const auto& [where, value] : entry.set) {
        Place const place = placeOf(target, where, problems);
        if (place.reg != nullptr) {
            text << "    " << writePlace(target, place, hex(static_cast<uint64_t>(value)) + "u") << '\n';
        }
    }
    if (!entry.delaySlotFlag.empty()) {
        Place const flag = placeOf(target, entry.delaySlotFlag, problems);
        if (flag.reg != nullptr) {
            text << "    " << writePlace(target, flag, "slot") << '\n';
        }
    }
    text << "    env->pc = vector;\n    env->delay = 0;\n";
    if (!system.interrupts.empty()) {
        text << "    env->irq_taken = 0;\n";
    }
    text << "    cs->exception_index = -1;\n";
    return text.str();
}

// Reset: the PC and each register's reset value, its fixed bits set.
std::string resetLines(const QemuTarget& target, const ptasm::System& system) {
    std::ostringstream text;
    if (system.hasResetPc) {
        text << "    env->pc = " << hex(static_cast<uint64_t>(system.resetPc)) << ";\n";
    } else {
        text << "    env->pc = env->reset_pc;\n";
    }
    for (const TargetRegister& reg : target.registers) {
        uint64_t const value = (static_cast<uint64_t>(reg.reset) & ~reg.fixedMask) | reg.fixedValue;
        if (value != 0) {
            text << "    " << rawWrite(target, reg, hex(value & mask(reg.bits)) + "u") << '\n';
        }
    }
    return text.str();
}

const char* const kRaiseStops = R"(
static const char * const exception_names[@UPPER@_EXCP_COUNT] = {
@NAMES@};

/* An exception stops the CPU: there is no system file to take it by. */
void HELPER(raise)(CPUArchState *env, uint32_t exception)
{
    CPUState *cs = env_cpu(env);

    qemu_log_mask(LOG_GUEST_ERROR, "@NAME@: %s at 0x%08x stops the CPU\n", exception_names[exception], env->pc);
    cs->halted = 1;
    cs->exception_index = EXCP_HLT;
    cpu_loop_exit(cs);
}
)";

const char* const kRaiseTakes = R"(
/* An exception, taken by do_interrupt from the state before the instruction. */
static G_NORETURN void raise_at(CPUArchState *env, uint32_t exception, uintptr_t retaddr)
{
    CPUState *cs = env_cpu(env);

    cs->exception_index = exception;
    cpu_loop_exit_restore(cs, retaddr);
}

void HELPER(raise)(CPUArchState *env, uint32_t exception)
{
    raise_at(env, exception, GETPC());
}
)";

// The exception a cause raises: the first by priority that lists it.
std::string raiser(const ptasm::System& system, const std::string& cause) {
    std::string found;
    int priority = 0;
    for (const auto& [name, kind] : system.exceptions) {
        bool const listed = std::ranges::find(kind.raisedBy, cause) != kind.raisedBy.end();
        if (listed && (found.empty() || kind.priority < priority)) {
            found = name;
            priority = kind.priority;
        }
    }
    return found;
}

void misalignedParts(const QemuTarget& target, const ptasm::System& system,
                     std::map<std::string, std::string>& values) {
    const ptasm::Misaligned& misaligned = system.misaligned;
    if (misaligned.load == "allow" && misaligned.store == "allow") {
        return;
    }
    auto excp = [&](const std::string& kind) {
        return kind == "allow" ? std::string("-1") : exceptionMacro(target, kind);
    };
    values["UNALIGNED"] = "\n/* A misaligned load or store raises the system file's exception. */\n"
                          "static G_NORETURN void " +
                          target.name +
                          "_cpu_do_unaligned_access(CPUState *cs, vaddr addr, MMUAccessType access_type, "
                          "int mmu_idx,\n    uintptr_t retaddr)\n{\n"
                          "    cpu_env(cs)->fault = addr;\n"
                          "    cs->exception_index = access_type == MMU_DATA_STORE ? " +
                          excp(misaligned.store) + " : " + excp(misaligned.load) +
                          ";\n    cpu_loop_exit_restore(cs, retaddr);\n}\n";
    values["UNALIGNEDOP"] = "    .do_unaligned_access = " + target.name + "_cpu_do_unaligned_access,\n";
}

} // namespace

// The statement writing `value` to the state, bits as given.
std::string rawWrite(const QemuTarget& target, const TargetRegister& reg, const std::string& value) {
    if (reg.flags) {
        return target.name + "_set_" + reg.ident + "(env, " + value + ");";
    }
    return "env->reg_" + reg.ident + " = " + (reg.bits < kWord ? value + " & " + hex(mask(reg.bits)) : value) + ";";
}

Place placeOf(const QemuTarget& target, const std::string& text, Problems& problems) {
    std::string const name = text.substr(0, text.find('.'));
    const TargetRegister* reg = registerNamed(target, name);
    if (reg == nullptr) {
        problems.emplace_back(InFile::system, "the system file's '" + text + "': ptsim keeps no register '" + name + "'");
        return {};
    }
    if (text.find('.') == std::string::npos) {
        return {.reg = reg, .hi = reg->bits - 1, .lo = 0};
    }
    auto const field = reg->fields.find(text.substr(text.find('.') + 1));
    if (field == reg->fields.end()) {
        problems.emplace_back(InFile::system, "the system file's '" + text + "': no such field");
        return {};
    }
    return {.reg = reg, .hi = field->second.first, .lo = field->second.second};
}

std::string readPlace(const QemuTarget& target, const Place& place) {
    std::string whole = readOf(target, *place.reg);
    if (place.lo == 0 && place.hi == place.reg->bits - 1) {
        return whole;
    }
    return "((" + whole + " >> " + std::to_string(place.lo) + ") & " + hex(mask(place.hi - place.lo + 1)) + ")";
}

const ptasm::SystemRegister* systemRegisterOf(const QemuTarget& target, const TargetRegister& reg) {
    if (!target.system) {
        return nullptr;
    }
    for (const auto& [name, entry] : target.system->registers) {
        if (upperOf(name) == upperOf(reg.name)) {
            return &entry;
        }
    }
    return nullptr;
}

std::string readOf(const QemuTarget& target, const TargetRegister& reg) {
    if (timerOf(target, reg, true) != nullptr) {
        return target.name + "_timer_count(env)";
    }
    return reg.flags ? target.name + "_get_" + reg.ident + "(env)" : "env->reg_" + reg.ident;
}

std::string putOf(const QemuTarget& target, const TargetRegister& reg, const std::string& value) {
    return target.name + "_put_" + reg.ident + "(env, " + value + ");";
}

std::map<std::string, std::string> systemParts(const QemuTarget& target, Problems& problems) {
    std::map<std::string, std::string> values = {
        {"EXCEPTIONNOTE", "by the names the semantics give them"},
        {"EXCEPTIONDEFS", ""},
        {"FAULTFIELD", ""},
        {"RESET", ""},
        {"RESETKEEP", ""},
        {"RESETPROP", ""},
        {"INTERRUPT", "    cs->exception_index = -1;\n"},
        {"UNALIGNED", ""},
        {"UNALIGNEDOP", ""},
        {"RAISE", fill(kRaiseStops, {{"UPPER", target.upper}, {"NAME", target.name}, {"NAMES", exceptionNames(target)}})},
    };
    values["PUTS"] = puts(target, problems);
    if (!target.system) {
        return values;
    }
    const ptasm::System& system = *target.system;
    values["EXCEPTIONNOTE"] = "the system file's, by number";
    std::string const decode = raiser(system, "decode");
    if (decode.empty()) {
        problems.emplace_back(InFile::system, "the system file has no exception raised by \"decode\"");
    } else {
        values["EXCEPTIONDEFS"] = "\n/* A word that doesn't decode raises " + decode + ". */\n#define " +
                                  exceptionMacro(target, "decode") + " " + exceptionMacro(target, decode) + "\n";
    }
    values["FAULTFIELD"] = "    uint32_t fault;     /* a data exception's address */\n";
    values["RESET"] = resetLines(target, system);
    if (!system.hasResetPc) { // the board's, as QEMU's boards set resetvec (plan 0.3:E18.T64)
        values["RESETKEEP"] = "    uint32_t reset_pc;     /* the PC after reset: the board's */\n";
        values["RESETPROP"] = "    DEFINE_PROP_UINT32(\"reset-pc\", " + target.upper + "CPU, env.reset_pc, 0),\n";
    }
    values["INTERRUPT"] = interruptBody(target, system, problems);
    values["RAISE"] = kRaiseTakes;
    if (target.privileged && !system.privilege.violation.empty()) {
        values["RAISE"] += "\n/* A privileged instruction below its mode raises " + system.privilege.violation +
                           ". */\nvoid HELPER(check_mode)(CPUArchState *env, uint32_t lowest)\n{\n    if (" +
                           target.name + "_mode(env) < lowest) {\n        raise_at(env, " +
                           exceptionMacro(target, system.privilege.violation) + ", GETPC());\n    }\n}\n";
    }
    misalignedParts(target, system, values);
    return values;
}

} // namespace ptsim

// The target's CPU state and the files around the translator: cpu.h and
// cpu.c from the register list, the helpers the translator calls, and
// QEMU's build files for the folder. Written fresh for ptsim: the text
// below is ptasm's, under its licence.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/SystemFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

constexpr int kWord = 32;
constexpr int kBitsPerByte = 8;

std::string cHeader(const QemuTarget& target, const std::string& what) {
    return "/*\n" + fileHeader(target, what, " *") + " */\n";
}

const char* const kCpuParam = R"(
#ifndef @UPPER@_CPU_PARAM_H
#define @UPPER@_CPU_PARAM_H

#define TARGET_PAGE_BITS 12
#define TARGET_VIRT_ADDR_SPACE_BITS @BITS@

#endif
)";

const char* const kCpuQom = R"(
#ifndef @UPPER@_CPU_QOM_H
#define @UPPER@_CPU_QOM_H

#include "hw/core/cpu.h"

#define TYPE_@UPPER@_CPU "@NAME@-cpu"

OBJECT_DECLARE_CPU_TYPE(@UPPER@CPU, @UPPER@CPUClass, @UPPER@_CPU)

#define @UPPER@_CPU_TYPE_SUFFIX "-" TYPE_@UPPER@_CPU
#define @UPPER@_CPU_TYPE_NAME(model) model @UPPER@_CPU_TYPE_SUFFIX

#endif
)";

const char* const kCpuH = R"(
#ifndef @UPPER@_CPU_H
#define @UPPER@_CPU_H

#include "cpu-qom.h"
#include "exec/cpu-common.h"
#include "exec/cpu-interrupt.h"

/* The exceptions, @EXCEPTIONNOTE@. */
enum {
@EXCEPTIONS@    @UPPER@_EXCP_COUNT,
};
@EXCEPTIONDEFS@
typedef struct CPUArchState {
    uint32_t gpr[@REGCOUNT@];  /* the general registers */
    uint32_t pc;        /* the next instruction's address */
    uint32_t jmp_pc;    /* where a jump goes once its delay slot is done */
    uint32_t delay;     /* instructions until then; 0 for none */
@STATE@@FAULTFIELD@@IRQSTATE@
    /* Fields up to here are cleared by a reset. */
    struct {} end_reset_fields;
@IRQKEEP@@RESETKEEP@} CPU@UPPER@State;

struct @UPPER@CPUClass {
    CPUClass parent_class;

    DeviceRealize parent_realize;
    ResettablePhases parent_phases;
};

struct ArchCPU {
    CPUState parent_obj;

    CPUArchState env;
};

void @NAME@_translate_init(void);
void @NAME@_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc);

#define CPU_RESOLVING_TYPE TYPE_@UPPER@_CPU
@IRQDECLS@@ACCESSORS@@PUTS@
#endif
)";

const char* const kCpuC = R"(
#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/qemu-print.h"
#include "cpu.h"
#include "exec/translation-block.h"
#include "exec/target_page.h"
#include "accel/tcg/cpu-ops.h"
#include "gdbstub/helpers.h"
#include "tcg/tcg.h"
#ifndef CONFIG_USER_ONLY
#include "accel/tcg/cpu-ldst-common.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/cputlb.h"
#include "exec/memopidx.h"
@IRQINCLUDES@@PROPINCLUDE@
#include "exec/page-protection.h"
#include "hw/core/sysemu-cpu-ops.h"
#endif
@IRQFUNCS@
static void @NAME@_cpu_set_pc(CPUState *cs, vaddr value)
{
    CPUArchState *env = cpu_env(cs);

    env->pc = value;
    env->delay = 0;
}

static vaddr @NAME@_cpu_get_pc(CPUState *cs)
{
    return cpu_env(cs)->pc;
}

/* A block is made for its address and the delay slot it starts in. */
static TCGTBCPUState @NAME@_get_tb_cpu_state(CPUState *cs)
{
    CPUArchState *env = cpu_env(cs);

    return (TCGTBCPUState){ .pc = env->pc, .flags = env->delay };
}

static void @NAME@_cpu_synchronize_from_tb(CPUState *cs, const TranslationBlock *tb)
{
    tcg_debug_assert(!tcg_cflags_has(cs, CF_PCREL));
    cpu_env(cs)->pc = tb->pc;
}

static void @NAME@_restore_state_to_opc(CPUState *cs, const TranslationBlock *tb, const uint64_t *data)
{
    CPUArchState *env = cpu_env(cs);

    env->pc = data[0];
    env->delay = data[1];
}

static int @NAME@_cpu_mmu_index(CPUState *cs, bool ifetch)
{
    return 0;
}

static void @NAME@_cpu_reset_hold(Object *obj, ResetType type)
{
    CPUState *cs = CPU(obj);
    CPUArchState *env = cpu_env(cs);
    @UPPER@CPUClass *klass = @UPPER@_CPU_GET_CLASS(obj);

    if (klass->parent_phases.hold) {
        klass->parent_phases.hold(obj, type);
    }
@IRQRESET@    memset(env, 0, offsetof(CPUArchState, end_reset_fields));
@RESET@    cs->exception_index = -1;
}

static void @NAME@_cpu_realizefn(DeviceState *dev, Error **errp)
{
    CPUState *cs = CPU(dev);
    @UPPER@CPUClass *klass = @UPPER@_CPU_GET_CLASS(dev);
    Error *local_err = NULL;

    cpu_common_realize(cs, &local_err);
    if (local_err != NULL) {
        error_propagate(errp, local_err);
        return;
    }
@IRQREALIZE@    qemu_init_vcpu(cs);
    cpu_reset(cs);
    klass->parent_realize(dev, errp);
}

static ObjectClass *@NAME@_cpu_class_by_name(const char *model)
{
    g_autofree char *name = g_strdup_printf(@UPPER@_CPU_TYPE_NAME("%s"), model);

    return object_class_by_name(name);
}

static void @NAME@_cpu_dump_state(CPUState *cs, FILE *f, int flags)
{
    CPUArchState *env = cpu_env(cs);

    qemu_fprintf(f, "PC=%08x\n", env->pc);
    for (int i = 0; i < @REGCOUNT@; i++) {
        qemu_fprintf(f, "R%02d=%08x%c", i, env->gpr[i], (i % 4) == 3 ? '\n' : ' ');
    }
}

@GDBARCH@/* GDB's registers: @GDBNOTE@. */
static int @NAME@_cpu_gdb_read_register(CPUState *cs, GByteArray *buf, int n)
{
    CPUArchState *env = cpu_env(cs);

    switch (n) {
@GDBREAD@    default:
@GDBREADREST@    }
}

static int @NAME@_cpu_gdb_write_register(CPUState *cs, uint8_t *buf, int n)
{
    CPUArchState *env = cpu_env(cs);
    uint32_t value = @LOAD@(buf);

    switch (n) {
@GDBWRITE@    default:
@GDBWRITEREST@        break;
    }
    return 4;
}

#ifndef CONFIG_USER_ONLY
static bool @NAME@_cpu_has_work(CPUState *cs)
{
    return cpu_test_interrupt(cs, CPU_INTERRUPT_HARD);
}

/* Without an MMU, every address is its own. */
static bool @NAME@_cpu_translate_for_debug(CPUState *cs, vaddr addr, TranslateForDebugResult *result)
{
    result->physaddr = addr;
    result->attrs = MEMTXATTRS_UNSPECIFIED;
    result->lg_page_size = TARGET_PAGE_BITS;
    return true;
}

static bool @NAME@_cpu_tlb_fill(CPUState *cs, vaddr addr, int size, MMUAccessType access_type, int mmu_idx,
                                 bool probe, uintptr_t retaddr)
{
    tlb_set_page(cs, addr & TARGET_PAGE_MASK, addr & TARGET_PAGE_MASK, PAGE_READ | PAGE_WRITE | PAGE_EXEC,
                 mmu_idx, TARGET_PAGE_SIZE);
    return true;
}

static void @NAME@_cpu_do_interrupt(CPUState *cs);

static bool @NAME@_cpu_exec_interrupt(CPUState *cs, int request)
{
@EXECINTERRUPT@}

static void @NAME@_cpu_do_interrupt(CPUState *cs)
{
@INTERRUPT@}
@UNALIGNED@
static const struct SysemuCPUOps @NAME@_sysemu_ops = {
    .has_work = @NAME@_cpu_has_work,
    .translate_for_debug = @NAME@_cpu_translate_for_debug,
};
#endif

static const TCGCPUOps @NAME@_tcg_ops = {
    .guest_default_memory_order = 0,
    .mttcg_supported = true,

    .initialize = @NAME@_translate_init,
    .translate_code = @NAME@_translate_code,
    .get_tb_cpu_state = @NAME@_get_tb_cpu_state,
    .synchronize_from_tb = @NAME@_cpu_synchronize_from_tb,
    .restore_state_to_opc = @NAME@_restore_state_to_opc,
    .mmu_index = @NAME@_cpu_mmu_index,
#ifndef CONFIG_USER_ONLY
    .tlb_fill = @NAME@_cpu_tlb_fill,
    .pointer_wrap = cpu_pointer_wrap_uint32,
    .cpu_exec_interrupt = @NAME@_cpu_exec_interrupt,
    .cpu_exec_reset = cpu_reset,
    .do_interrupt = @NAME@_cpu_do_interrupt,
@UNALIGNEDOP@#endif
};

@PROPS@
static void @NAME@_cpu_class_init(ObjectClass *oc, const void *data)
{
    @UPPER@CPUClass *klass = @UPPER@_CPU_CLASS(oc);
    CPUClass *cc = CPU_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(oc);
    ResettableClass *rc = RESETTABLE_CLASS(oc);

    device_class_set_parent_realize(dc, @NAME@_cpu_realizefn, &klass->parent_realize);
    resettable_class_set_parent_phases(rc, NULL, @NAME@_cpu_reset_hold, NULL, &klass->parent_phases);
@PROPSSET@
    cc->class_by_name = @NAME@_cpu_class_by_name;
    cc->dump_state = @NAME@_cpu_dump_state;
    cc->set_pc = @NAME@_cpu_set_pc;
    cc->get_pc = @NAME@_cpu_get_pc;
    cc->gdb_read_register = @NAME@_cpu_gdb_read_register;
    cc->gdb_write_register = @NAME@_cpu_gdb_write_register;
@GDBARCHSET@@GDBCOUNT@#ifndef CONFIG_USER_ONLY
    cc->sysemu_ops = &@NAME@_sysemu_ops;
#endif
    cc->tcg_ops = &@NAME@_tcg_ops;
}

static const TypeInfo @NAME@_cpu_types[] = {
    {
        .name = TYPE_@UPPER@_CPU,
        .parent = TYPE_CPU,
        .instance_size = sizeof(@UPPER@CPU),
        .instance_align = __alignof(@UPPER@CPU),
        .abstract = true,
        .class_size = sizeof(@UPPER@CPUClass),
        .class_init = @NAME@_cpu_class_init,
    },
    {
        .name = @UPPER@_CPU_TYPE_NAME("any"),
        .parent = TYPE_@UPPER@_CPU,
    },
};

DEFINE_TYPES(@NAME@_cpu_types)
)";

const char* const kHelperC = R"(
#include "qemu/osdep.h"
#include "qemu/log.h"
#include "cpu.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/helper-proto.h"

@RAISE@@SPACES@)";

// The state's fields beyond the general registers and the PC (STATE), and
// the C functions that read and write a flags register whole (ACCESSORS).
void stateParts(const QemuTarget& target, std::map<std::string, std::string>& values) {
    std::ostringstream fields;
    std::ostringstream functions;
    for (const TargetFlag& flag : target.flags) {
        fields << "    uint32_t flag_" << flag.ident << ";  /* " << flag.reg << "'s " << flag.name << ", 0 or 1 */\n";
    }
    for (const TargetRegister& reg : target.registers) {
        fields << "    uint32_t reg_" << reg.ident << ";  /* " << reg.name
               << (reg.flags ? ", its flags apart" : "") << " */\n";
        if (!reg.flags) {
            continue;
        }
        uint64_t flagBits = 0;
        functions << "\nstatic inline uint32_t " << target.name << "_get_" << reg.ident << "(const CPUArchState *env)\n{\n"
                  << "    return env->reg_" << reg.ident;
        for (const TargetFlag& flag : target.flags) {
            if (flag.reg == reg.name) {
                functions << "\n        | (env->flag_" << flag.ident << " << " << flag.bit << ")";
                flagBits |= uint64_t{1} << static_cast<unsigned>(flag.bit);
            }
        }
        functions << ";\n}\n\nstatic inline void " << target.name << "_set_" << reg.ident
                  << "(CPUArchState *env, uint32_t value)\n{\n";
        for (const TargetFlag& flag : target.flags) {
            if (flag.reg == reg.name) {
                functions << "    env->flag_" << flag.ident << " = (value >> " << flag.bit << ") & 1;\n";
            }
        }
        functions << "    env->reg_" << reg.ident << " = value & " << hex(mask(reg.bits) & ~flagBits) << ";\n}\n";
    }
    values["STATE"] = fields.str();
    values["ACCESSORS"] = functions.str();
}

// The statement that writes `value` to a register, bits as given: the
// debugger's write.
std::string writeOf(const QemuTarget& target, const TargetRegister& reg, const std::string& value) {
    if (reg.flags) {
        return target.name + "_set_" + reg.ident + "(env, " + value + ");";
    }
    return "env->reg_" + reg.ident + " = " + (reg.bits < kWord ? value + " & " + hex(mask(reg.bits)) : value) + ";";
}

// The check before a space access needing `mode`: a lower mode raises the
// system file's violation.
std::string accessCheck(const QemuTarget& target, const std::string& mode, Problems& problems) {
    if (mode.empty() || !target.system) {
        return "";
    }
    const ptasm::Privilege& privilege = target.system->privilege;
    auto const value = privilege.modes.find(mode);
    if (value == privilege.modes.end() || privilege.violation.empty()) {
        problems.emplace_back(InFile::system, "access '" + mode + "': the system file's privilege has no such mode or violation");
        return "";
    }
    return "        if (" + target.name + "_mode(env) < " + std::to_string(value->second) + ") {\n            raise_at(env, " +
           exceptionMacro(target, privilege.violation) + ", GETPC());\n        }\n";
}

// Whether a space's access comes from the address, as RISC-V's CSRs'.
bool addressRule(const QemuTarget& target, const std::string& space) {
    if (!target.system) {
        return false;
    }
    auto const rule = target.system->spaces.find(space);
    return rule != target.system->spaces.end() && rule->second.accessFromAddress == "riscv" &&
           !target.system->privilege.violation.empty();
}

// Whether a write to the register jumps there (`jump`, plan 0.3:E18.T63).
bool jumps(const QemuTarget& target, const TargetRegister& reg) {
    const ptasm::SystemRegister* entry = systemRegisterOf(target, reg);
    return entry != nullptr && std::ranges::find(entry->effects, "jump") != entry->effects.end();
}

// A space's cases in its read and write helpers, one per address: of two
// names for one, the last listed, as the semantics tester takes it.
void registerCases(const QemuTarget& target, const std::string& space, std::ostringstream& reads,
                   std::ostringstream& writes, Problems& problems) {
    std::map<int, const TargetRegister*> byIndex;
    for (const TargetRegister& reg : target.registers) {
        if (reg.space == space) {
            byIndex[reg.index] = &reg;
        }
    }
    bool const byAddress = addressRule(target, space);
    for (const auto& [index, listed] : byIndex) {
        const TargetRegister& reg = *listed;
        reads << "    case " << hex(static_cast<uint64_t>(index)) << ": /* " << reg.name << " */\n"
              << (byAddress ? "        check_address(env, address, false, GETPC());\n"
                            : accessCheck(target, reg.read, problems))
              << "        return " << readOf(target, reg) << ";\n";
        writes << "    case " << hex(static_cast<uint64_t>(index)) << ": /* " << reg.name << " */\n"
               << (byAddress ? "        check_address(env, address, true, GETPC());\n"
                             : accessCheck(target, reg.write, problems))
               << "        " << putOf(target, reg, "value") << "\n"
               << (jumps(target, reg) ? "        env->pc = value; /* jump */\n        env->delay = 0;\n"
                                        "        cpu_loop_exit(env_cpu(env));\n"
                                      : "        break;\n");
    }
}

// Each space's read and write helpers: a switch on the address over the
// registers listed in it, each access checked against the mode it needs;
// any other address reads 0 and ignores a write, or raises the system
// file's exception for it.
std::string spaceHelpers(const QemuTarget& target, Problems& problems) {
    std::ostringstream text;
    for (const auto& [space, bits] : target.spaces) {
        std::ostringstream reads;
        std::ostringstream writes;
        registerCases(target, space, reads, writes, problems);
        std::string unlisted;
        if (target.system) {
            auto const rule = target.system->spaces.find(space);
            if (rule != target.system->spaces.end() && !rule->second.trap.empty()) {
                unlisted = "        raise_at(env, " + exceptionMacro(target, rule->second.trap) + ", GETPC());\n";
            }
            if (rule != target.system->spaces.end() && !rule->second.accessFromAddress.empty() &&
                rule->second.accessFromAddress != "riscv") {
                problems.emplace_back(InFile::system, "space '" + space + "': ptsim can't take access from the address by '" +
                                   rule->second.accessFromAddress + "'");
            }
        }
        if (target.system && addressRule(target, space)) {
            text << "\n/* RISC-V's CSR numbers: bits 9:8 the lowest mode, 11:10 = 3 read-only. */\n"
                 << "static void check_address(CPUArchState *env, uint32_t address, bool write, uintptr_t retaddr)\n{\n"
                 << "    if (" << target.name << "_mode(env) < ((address >> 8) & 3) || (write && ((address >> 10) & 3) == 3)) {\n"
                 << "        raise_at(env, " << exceptionMacro(target, target.system->privilege.violation)
                 << ", retaddr);\n    }\n}\n";
        }
        text << "\n/* The " << space << " space's registers, by address. */\nuint32_t HELPER(" << space
             << "_read)(CPUArchState *env, uint32_t address)\n{\n    switch (address) {\n"
             << reads.str() << "    default:\n" << unlisted << "        return 0;\n    }\n}\n\nvoid HELPER(" << space
             << "_write)(CPUArchState *env, uint32_t address, uint32_t value)\n{\n    switch (address) {\n"
             << writes.str() << "    default:\n" << unlisted << "        break;\n    }\n}\n";
    }
    return text.str();
}

// GDB's registers in its order (`target.gdb`): a general register at its
// own number falls to the default case; every other has its own.
void gdbParts(const QemuTarget& target, std::map<std::string, std::string>& values) {
    std::ostringstream reads;
    std::ostringstream writes;
    bool inPlace = std::cmp_greater_equal(target.gdb.size(), target.regCount);
    for (int number = 0; inPlace && number < target.regCount; ++number) {
        inPlace = target.gdb[static_cast<size_t>(number)].general == number;
    }
    for (size_t number = 0; number < target.gdb.size(); ++number) {
        const GdbEntry& entry = target.gdb[number];
        auto const constant = target.constants.find(entry.general);
        bool const general = entry.general >= 0;
        if (general && inPlace && std::cmp_equal(entry.general, number) && constant == target.constants.end()) {
            continue;
        }
        std::string const label = "    case " + std::to_string(number) + ": /* " + entry.name + " */\n";
        if (constant != target.constants.end()) {
            reads << label << "        return gdb_get_reg32(buf, " << hex(constant->second & mask(kWord)) << ");\n";
            writes << label << "        break;\n";
        } else if (general) {
            reads << label << "        return gdb_get_reg32(buf, env->gpr[" << entry.general << "]);\n";
            writes << label << "        env->gpr[" << entry.general << "] = value;\n        break;\n";
        } else if (entry.pc) {
            reads << label << "        return gdb_get_reg32(buf, env->pc);\n";
            writes << label << "        if (env->pc != value) {\n            env->pc = value;\n"
                   << "            env->delay = 0;\n        }\n        break;\n";
        } else if (const TargetRegister* reg = registerNamed(target, entry.reg)) {
            reads << label << "        return gdb_get_reg32(buf, " << readOf(target, *reg) << ");\n";
            writes << label << "        " << writeOf(target, *reg, "value") << "\n        break;\n";
        }
    }
    values["GDBREAD"] = reads.str();
    values["GDBWRITE"] = writes.str();
    values["GDBREADREST"] = inPlace ? "        if (n < " + std::to_string(target.regCount) +
                                          ") {\n            return gdb_get_reg32(buf, env->gpr[n]);\n        }\n"
                                          "        return 0;\n"
                                    : "        return 0;\n";
    values["GDBWRITEREST"] = inPlace ? "        if (n < " + std::to_string(target.regCount) +
                                           ") {\n            env->gpr[n] = value;\n        }\n"
                                     : "";
    values["GDBNOTE"] = target.gdbFeature.empty() ? "the general ones, then the PC, then each flags register"
                                                  : "in " + target.gdbFeature + "'s order";
    values["GDBARCH"] = target.gdbArchitecture.empty()
                            ? ""
                            : "/* GDB's name for the architecture. */\nstatic const char *" + target.name +
                                  "_cpu_gdb_arch_name(CPUState *cs)\n{\n    return \"" + target.gdbArchitecture +
                                  "\";\n}\n\n";
    values["GDBARCHSET"] = target.gdbArchitecture.empty()
                               ? ""
                               : "    cc->gdb_arch_name = " + target.name + "_cpu_gdb_arch_name;\n";
    // With a target description, QEMU counts the registers from it.
    values["GDBCOUNT"] = target.gdbFeature.empty()
                             ? "    cc->gdb_num_core_regs = " + std::to_string(target.gdb.size()) + ";\n"
                             : "    cc->gdb_core_xml_file = \"" + target.name + "-core.xml\";\n";
}

// A flags register's type for GDB: its fields from the system file, else
// its flags, by their lowest bit.
std::string flagsType(const QemuTarget& target, const TargetRegister& reg, const std::string& type) {
    std::vector<std::tuple<int, int, std::string>> fields;
    fields.reserve(reg.fields.size());
    for (const auto& [name, bits] : reg.fields) {
        fields.emplace_back(bits.second, bits.first, name);
    }
    if (fields.empty()) {
        for (const TargetFlag& flag : target.flags) {
            if (flag.reg == reg.name) {
                fields.emplace_back(flag.bit, flag.bit, flag.name);
            }
        }
    }
    std::ranges::sort(fields);
    std::ostringstream text;
    text << "  <flags id=\"" << type << "\" size=\"" << target.regBits / kBitsPerByte << "\">\n";
    for (const auto& [lowest, highest, name] : fields) {
        text << "    <field name=\"" << name << "\" start=\"" << lowest << "\" end=\"" << highest << "\"/>\n";
    }
    text << "  </flags>\n";
    return text.str();
}

// The target description GDB reads (`debug.gdb`): each register's name,
// width and type, in its order.
std::string gdbXml(const QemuTarget& target) {
    std::ostringstream text;
    text << "<?xml version=\"1.0\"?>\n<!-- GDB's target description for " << target.source
         << ", written by ptsim; don't edit it.\n     SPDX-License-Identifier: MIT\n"
         << "     The machine file it was written from keeps its own licence. -->\n\n"
         << "<!DOCTYPE feature SYSTEM \"gdb-target.dtd\">\n<feature name=\"" << target.gdbFeature << "\">\n";
    for (const GdbEntry& entry : target.gdb) {
        std::string type = entry.type;
        if (type == "flags") {
            type = entry.name + "_flags";
            text << flagsType(target, *registerNamed(target, entry.reg), type);
        }
        text << "  <reg name=\"" << entry.name << "\" bitsize=\"" << target.regBits << "\" type=\"" << type
             << "\"/>\n";
    }
    text << "</feature>\n";
    return text.str();
}

std::string helperH(const QemuTarget& target) {
    std::ostringstream text;
    text << cHeader(target, "The translator's helpers") << '\n'
         << "DEF_HELPER_FLAGS_2(raise, TCG_CALL_NO_WG, noreturn, env, i32)\n";
    if (target.privileged && target.system) {
        text << "DEF_HELPER_FLAGS_2(check_mode, TCG_CALL_NO_WG, void, env, i32)\n";
    }
    for (const auto& [space, bits] : target.spaces) {
        text << "DEF_HELPER_2(" << space << "_read, i32, env, i32)\n"
             << "DEF_HELPER_3(" << space << "_write, void, env, i32, i32)\n";
    }
    return text.str();
}

// The meson.build's lines for the narrower decoder, its width filled in.
std::string shortWidth(std::string text, const QemuTarget& target) {
    for (auto at = text.find("@SHORT@"); at != std::string::npos; at = text.find("@SHORT@")) {
        text.replace(at, std::string_view("@SHORT@").size(), std::to_string(target.shortBits));
    }
    return text;
}

} // namespace

std::map<std::string, std::string> cpuValues(const QemuTarget& target, Problems& problems) {
    std::map<std::string, std::string> values = {
        {"NAME", target.name},
        {"UPPER", target.upper},
        {"BITS", std::to_string(target.regBits)},
        {"REGCOUNT", std::to_string(target.regCount)},
        {"LOAD", target.bigEndian ? "ldl_be_p" : "ldl_le_p"},
    };
    std::string exceptions;
    for (const std::string& exception : target.exceptions) {
        exceptions += "    " + exceptionMacro(target, exception) + ",\n";
    }
    values["EXCEPTIONS"] = exceptions;
    values["NAMES"] = exceptionNames(target);
    stateParts(target, values);
    mergeNew(values, systemParts(target, problems), "template key", problems);
    mergeNew(values, interruptParts(target, problems), "template key", problems);
    // The CPU's properties, which a board sets: the timer's clock, the reset address.
    std::string const properties = values["IRQPROP"] + values["RESETPROP"];
    values["PROPINCLUDE"] = properties.empty() ? "" : "#include \"hw/core/qdev-properties.h\"\n";
    values["PROPS"] = properties.empty() ? ""
                                         : "\nstatic const Property " + target.name + "_cpu_properties[] = {\n" +
                                               properties + "};\n";
    values["PROPSSET"] = properties.empty() ? "" : "    device_class_set_props(dc, " + target.name + "_cpu_properties);\n";
    values["SPACES"] = spaceHelpers(target, problems);
    gdbParts(target, values);
    return values;
}

std::map<std::string, std::string> cpuFiles(const QemuTarget& target, Problems& problems) {
    std::map<std::string, std::string> const values = cpuValues(target, problems);
    std::map<std::string, std::string> files;
    files["cpu-param.h"] = cHeader(target, "The CPU's parameters") + fill(kCpuParam, values);
    files["cpu-qom.h"] = cHeader(target, "The CPU's QOM type") + fill(kCpuQom, values);
    files["cpu.h"] = cHeader(target, "The CPU's state") + fill(kCpuH, values);
    files["cpu.c"] = cHeader(target, "The CPU") + fill(kCpuC, values);
    files["helper.h"] = helperH(target);
    if (!target.gdbFeature.empty()) {
        files["gdb-xml/" + target.name + "-core.xml"] = gdbXml(target);
    }
    files["helper.c"] = cHeader(target, "The translator's helpers") + fill(kHelperC, values);
    files["meson.build"] = fileHeader(target, "QEMU's build of the target", "#") + "\n" +
                           fill(shortWidth(std::string(target.shortBits == 0
                                            ? "gen = decodetree.process('insns.decode')\n\n"
                                            : "gen = [decodetree.process('insns@SHORT@.decode',\n"
                                              "           extra_args: ['--static-decode=decode_insn@SHORT@', '--insnwidth=@SHORT@']),\n"
                                              "       decodetree.process('insns.decode', extra_args: '--static-decode=decode_insn32')]\n\n"),
                                      target) +
                                "@NAME@_ss = ss.source_set()\n"
                                "@NAME@_ss.add(gen)\n"
                                "@NAME@_ss.add(files('cpu.c', 'helper.c', 'translate.c'))\n\n"
                                "target_arch += {'@NAME@': @NAME@_ss}\n"
                                "target_system_arch += {'@NAME@': ss.source_set()}\n",
                                values);
    files["Kconfig"] = fileHeader(target, "QEMU's configuration of the target", "#") + "\n" +
                       fill("config @UPPER@\n    bool\n", values);
    return files;
}

} // namespace ptsim

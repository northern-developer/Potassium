// `ptsim renode`'s files: a target of tlib, Renode's translation library
// (plan 0.3:E19.T25). The instruction bodies are Translate.cpp's, in tlib's
// names; the state, the exceptions and the register spaces are the pieces
// CpuFiles.cpp makes for QEMU, in tlib's frame: a plain CPUState, the
// exports Renode calls, the functions tlib's loop calls.

#include <cctype>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <utility>

#include "Problem.h"
#include "ptasm/cpu/SystemFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

constexpr int kWordBits = 32;

std::string cHeader(const QemuTarget& target, const std::string& what) {
    return "/*\n" + fileHeader(target, what, " *") + " */\n";
}

// The pieces CpuFiles.cpp writes for QEMU name the CPU and its state as
// QEMU's classes do; tlib's state is its CPU.
std::string inTlib(std::string text) {
    auto replace = [&text](const std::string& from, const std::string& to) {
        for (auto place = text.find(from); place != std::string::npos; place = text.find(from, place + to.size())) {
            text.replace(place, from.size(), to);
        }
    };
    replace("cpu_env(cs)", "cs");
    replace("env_cpu(env)", "env");
    replace("GETPC()", "(uintptr_t)GETPC()");
    static const std::regex fetch(R"(cpu_ld([lw])_code_mmu\(\w+, ([^,]+), make_memop_idx\([^)]*\), 0\))");
    text = std::regex_replace(text, fetch, "ld$1_code($2)");
    // tlib's halfword fetch says unsigned in its name; its word fetch doesn't.
    replace("ldw_code(", "lduw_code(");
    return text;
}

const char* const kCpuH = R"(
#pragma once

#include "cpu_registers.h"
#include "cpu-defs.h"

#define TARGET_PAGE_BITS 12
#define TARGET_PHYS_ADDR_SPACE_BITS 32
#define NB_MMU_MODES 1

/* The exceptions, @EXCEPTIONNOTE@. */
enum {
@EXCEPTIONS@    @UPPER@_EXCP_COUNT,
};
@EXCEPTIONDEFS@
/* The block ends with an exception raised: nothing more is written. */
#define DISAS_NORETURN DISAS_TB_JUMP

typedef struct DisasContext {
    struct DisasContextBase base;
    uint32_t pc;    /* this instruction's address */
    int delay;      /* instructions until jmp_pc is taken; 0 for none */
    int mem_idx;
@LENGTHFIELD@} DisasContext;

/* tlib's CPU is its state; the pieces shared with QEMU's target name it so. */
typedef struct CPUState CPUArchState;

struct CPUState {
    uint32_t gpr[@REGCOUNT@];  /* the general registers */
    uint32_t pc;        /* the next instruction's address */
    uint32_t jmp_pc;    /* where a jump goes once its delay slot is done */
    uint32_t delay;     /* instructions until then; 0 for none */
@STATE@@FAULTFIELD@@IRQSTATE@
    /* ***** Fields up to here are cleared by a reset. ***** */

    CPU_COMMON
@RESETKEEP@};
@IRQDECLS@@ACCESSORS@@PUTS@
static inline int cpu_mmu_index(CPUState *env)
{
    return 0;
}

#include "cpu-all.h"

static inline void cpu_get_tb_cpu_state(CPUState *env, target_ulong *pc, target_ulong *cs_base, int *flags)
{
    *pc = env->pc;
    *cs_base = 0;
    *flags = env->delay;
}

static inline bool cpu_has_work(CPUState *env)
{
    return !env->wfi;
}

#include "exec-all.h"

static inline void cpu_pc_from_tb(CPUState *env, TranslationBlock *tb)
{
    env->pc = tb->pc;
}
)";

const char* const kHelperC = R"(
#include <string.h>

#include "cpu.h"
#include "def-helper.h"
#include "cpu-common.h"
#include "exec-all.h"

@UPDATEIRQ@static void @NAME@_cpu_do_interrupt(CPUState *cs);

static bool @NAME@_cpu_exec_interrupt(CPUState *cs, int request)
{
@EXECINTERRUPT@}

static void @NAME@_cpu_do_interrupt(CPUState *cs)
{
@INTERRUPT@}

void do_interrupt(CPUState *env)
{
    @NAME@_cpu_do_interrupt(env);
}

int process_interrupt(int interrupt_request, CPUState *env)
{
    return @NAME@_cpu_exec_interrupt(env, interrupt_request);
}

void cpu_reset(CPUState *env)
{
    memset(env, 0, RESET_OFFSET);
@RESET@    env->exception_index = -1;
}

int cpu_init(const char *cpu_model)
{
    cpu_reset(cpu);
    return 0;
}

void tlib_arch_dispose(void)
{
}

void cpu_exec_prologue(CPUState *env)
{
}

void cpu_exec_epilogue(CPUState *env)
{
}

/* Without an MMU, every address is its own. */
target_phys_addr_t cpu_get_phys_page_debug(CPUState *env, target_ulong addr)
{
    return addr;
}

uint64_t cpu_get_state_for_memory_transaction(CPUState *env, target_ulong addr, int access_type)
{
    return 0;
}

int cpu_handle_mmu_fault(CPUState *env, target_ulong address, int access_type, int mmu_idx, int access_width,
                         int no_page_fault, target_phys_addr_t *paddr)
{
    *paddr = address;
    tlb_set_page(env, address & TARGET_PAGE_MASK, address & TARGET_PAGE_MASK, PAGE_READ | PAGE_WRITE | PAGE_EXEC,
                 mmu_idx, TARGET_PAGE_SIZE);
    return TRANSLATE_SUCCESS;
}

int arch_tlb_fill(CPUState *env, target_ulong addr, int access_type, int mmu_idx, void *retaddr, int no_page_fault,
                  int access_width, target_phys_addr_t *paddr)
{
    return cpu_handle_mmu_fault(env, addr, access_type, mmu_idx, access_width, no_page_fault, paddr);
}

void arch_raise_mmu_fault_exception(CPUState *env, int errcode, int access_type, target_ulong address, void *retaddr)
{
    cpu_loop_exit_restore(env, (uintptr_t)retaddr, access_type != 2);
}
@UNALIGNED@)";

const char* const kOpHelperC = R"(
#include "cpu.h"
#include "softmmu_exec.h"
#include "global_helper.h"

/* An exception, taken by do_interrupt from the state before the instruction. */
static void __attribute__((noreturn)) raise_at(CPUArchState *env, uint32_t exception, uintptr_t retaddr)
{
    env->exception_index = exception;
    cpu_loop_exit_restore(env, retaddr, 1);
}

void HELPER(raise)(CPUArchState *env, uint32_t exception)
{
    raise_at(env, exception, (uintptr_t)GETPC());
}
@CHECKMODE@@SPACES@)";

const char* const kRegistersC = R"(
#include <stdint.h>

#include "cpu.h"
#include "cpu_registers.h"

uint32_t *get_reg_pointer_32(int reg)
{
    switch (reg) {
    case R_0_32 ... R_@LAST@_32:
        return &(cpu->gpr[reg - R_0_32]);
    case PC_32:
        return &(cpu->pc);
    default:
        return NULL;
    }
}

CPU_REGISTER_ACCESSOR(32)
)";

const char* const kCpuCs = R"(
using System;
using System.Collections.Generic;
using System.Linq;

using Antmicro.Renode.Core;
using Antmicro.Renode.Exceptions;
using Antmicro.Renode.Peripherals.CPU.Registers;
using Antmicro.Renode.Utilities.Binding;

using Endianess = ELFSharp.ELF.Endianess;

namespace Antmicro.Renode.Peripherals.CPU
{
    public class @CLASS@ : TranslationCPU
    {
        public @CLASS@(string cpuType, IMachine machine, Endianess endianness = Endianess.@ENDIAN@)
            : base(cpuType, machine, endianness)
        {
        }

        // The library's PC is 0 after a reset: the first PC set (an ELF's entry) is where the CPU starts again.
        public override void Reset()
        {
            base.Reset();
            if(entryPointSet)
            {
                TlibSetEntryPoint(entryPoint);
            }
        }

        public override void SetRegister(int register, RegisterValue value)
        {
            if(!mapping.TryGetValue((@CLASS@Registers)register, out var r))
            {
                throw new RecoverableException($"Wrong register index: {register}");
            }
            SetRegisterValue32(r.Index, checked((uint)value));
        }

        public override RegisterValue GetRegister(int register)
        {
            if(!mapping.TryGetValue((@CLASS@Registers)register, out var r))
            {
                throw new RecoverableException($"Wrong register index: {register}");
            }
            return GetRegisterValue32(r.Index);
        }

        public override IEnumerable<CPURegister> GetRegisters()
        {
            return mapping.Values.OrderBy(x => x.Index);
        }

        [Register]
        public override RegisterValue PC
        {
            get
            {
                return GetRegisterValue32((int)@CLASS@Registers.PC);
            }

            set
            {
                SetRegisterValue32((int)@CLASS@Registers.PC, value);
                if(!entryPointSet)
                {
                    entryPoint = value;
                    entryPointSet = true;
                }
            }
        }

        public override string Architecture => "@NAME@";

        public override string GDBArchitecture => @GDBARCHITECTURE@;

        public override List<GDBFeatureDescriptor> GDBFeatures
        {
            get
            {
                if(gdbFeatures.Any())
                {
                    return gdbFeatures;
                }
@GDBFEATURE@                return gdbFeatures;
            }
        }

        public override string GetLLVMTriple(uint flags) => AllLLVMTriples[0];

        public override string[] AllLLVMTriples => new[] { "@NAME@" };

        public override string LLVMModel => Model;

        public override Endianess DisassemblyHexFormatting => Endianess.@ENDIAN@;

        protected override Interrupt DecodeInterrupt(int number)
        {
            throw InvalidInterruptNumberException;
        }

#pragma warning disable 649
        [Import]
        private readonly Action<uint> TlibSetEntryPoint;

        [Import(Name = "tlib_set_register_value_32")]
        private readonly Action<int, uint> SetRegisterValue32;

        [Import(Name = "tlib_get_register_value_32")]
        private readonly Func<int, uint> GetRegisterValue32;
#pragma warning restore 649

        private uint entryPoint;
        private bool entryPointSet;
        private readonly List<GDBFeatureDescriptor> gdbFeatures = new List<GDBFeatureDescriptor>();

        private static readonly Dictionary<@CLASS@Registers, CPURegister> mapping = new Dictionary<@CLASS@Registers, CPURegister>
        {
@MAPPING@        };
    }

    public enum @CLASS@Registers
    {
@ENUM@    }
}
)";

std::string registersH(const QemuTarget& target) {
    std::ostringstream text;
    text << cHeader(target, "The CPU's registers, by number") << "\n#pragma once\n\n#include \"cpu-defs.h\"\n\n"
         << "typedef enum {\n";
    for (int number = 0; number < target.regCount; ++number) {
        text << "    R_" << number << "_32 = " << number << ",\n";
    }
    text << "    PC_32 = " << target.regCount << ",\n} Registers;\n";
    return text.str();
}

// The check before a privileged instruction: a lower mode raises the
// system file's violation.
std::string checkMode(const QemuTarget& target) {
    if (!target.privileged || !target.system || target.system->privilege.violation.empty()) {
        return "";
    }
    return "\n/* A privileged instruction below its mode raises " + target.system->privilege.violation +
           ". */\nvoid HELPER(check_mode)(CPUArchState *env, uint32_t lowest)\n{\n    if (" + target.name +
           "_mode(env) < lowest) {\n        raise_at(env, " + exceptionMacro(target, target.system->privilege.violation) +
           ", (uintptr_t)GETPC());\n    }\n}\n";
}

std::string helperH(const QemuTarget& target) {
    std::ostringstream text;
    text << cHeader(target, "The translator's helpers") << "\n#include \"def-helper.h\"\n\n"
         << "DEF_HELPER_2(raise, void, env, i32)\n";
    if (target.privileged && target.system) {
        text << "DEF_HELPER_2(check_mode, void, env, i32)\n";
    }
    for (const auto& [space, bits] : target.spaces) {
        text << "DEF_HELPER_2(" << space << "_read, i32, env, i32)\n"
             << "DEF_HELPER_3(" << space << "_write, void, env, i32, i32)\n";
    }
    text << "\n#include \"def-helper.h\"\n";
    return text.str();
}

// update_irq as QEMU's pieces write it, with tlib's pending flag: the
// function alone, from the interrupt inputs' functions.
std::string updateIrq(const QemuTarget& target, const std::string& functions) {
    std::string const start = "void " + target.name + "_update_irq(CPUArchState *env)\n{\n";
    auto const first = functions.find(start);
    if (first == std::string::npos) {
        return "";
    }
    std::string text = functions.substr(first, functions.find("\n}\n", first) + 3 - first);
    auto replace = [&text](const std::string& from, const std::string& to) {
        for (auto place = text.find(from); place != std::string::npos; place = text.find(from, place + to.size())) {
            text.replace(place, from.size(), to);
        }
    };
    replace("    BQL_LOCK_GUARD();\n", "");
    replace("cpu_interrupt(cs, CPU_INTERRUPT_HARD)", "set_interrupt_pending(env, CPU_INTERRUPT_HARD)");
    replace("cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD)", "clear_interrupt_pending(env, CPU_INTERRUPT_HARD)");
    replace("    CPUState *cs = env;\n", "");
    return text + "\n";
}

// The C# class's name: the target's, capitalized (`riscva` is `Riscva`).
std::string className(const QemuTarget& target) {
    std::string name = target.name;
    name[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    return name;
}

// Renode's GDB server writes its target description from the class's
// feature: `debug.gdb`'s, as ptsim's QEMU model's gdb-xml file has it. A
// register is the number the class gives it, a general one's or the PC's.
std::string gdbFeature(const QemuTarget& target, Problems& problems) {
    if (target.gdbFeature.empty()) {
        return "";
    }
    std::ostringstream text;
    text << "\n                var feature = new GDBFeatureDescriptor(\"" << target.gdbFeature << "\");\n";
    for (const GdbEntry& entry : target.gdb) {
        if (!entry.pc && entry.general < 0) {
            problems.emplace_back("ptsim renode: debug.gdb's '" + entry.name + "' reads '" + entry.reg +
                                  "', which the class doesn't expose; only the general registers and the PC are");
            continue;
        }
        text << "                feature.Registers.Add(new GDBRegisterDescriptor(" << (entry.pc ? target.regCount : entry.general)
             << ", " << kWordBits << ", \"" << entry.name << "\", \"" << entry.type << "\"));\n";
    }
    text << "                gdbFeatures.Add(feature);\n";
    return text.str();
}

std::string cpuCs(const QemuTarget& target, Problems& problems) {
    std::string const cls = className(target);
    std::string enumeration;
    std::string mapping;
    auto add = [&](const std::string& name, int number) {
        enumeration += "        " + name + " = " + std::to_string(number) + ",\n";
        mapping += "            { " + cls + "Registers." + name + ", new CPURegister(" + std::to_string(number) +
                   ", " + std::to_string(kWordBits) + ", isGeneral: true, isReadonly: false, aliases: new [] { \"" + name +
                   "\" }) },\n";
    };
    for (int number = 0; number < target.regCount; ++number) {
        add("R" + std::to_string(number), number);
    }
    add("PC", target.regCount);
    return fileHeader(target, "The CPU class", "//") +
           fill(kCpuCs, {{"CLASS", cls},
                         {"NAME", target.name},
                         {"GDBARCHITECTURE", target.gdbArchitecture.empty() ? "Architecture" : "\"" + target.gdbArchitecture + "\""},
                         {"GDBFEATURE", gdbFeature(target, problems)},
                         {"ENDIAN", target.bigEndian ? "BigEndian" : "LittleEndian"},
                         {"ENUM", enumeration},
                         {"MAPPING", mapping}});
}

} // namespace

std::map<std::string, std::string> renodeFiles(const QemuTarget& target, Problems& problems) {
    if (target.regBits != kWordBits) {
        problems.emplace_back("ptsim renode writes 32-bit CPUs only, not " + std::to_string(target.regBits));
    }
    if (target.bigEndian) {
        problems.emplace_back("ptsim renode writes little-endian CPUs only for now");
    }
    std::map<std::string, std::string> values = cpuValues(target, problems);
    for (auto& [key, value] : values) {
        value = inTlib(value);
    }
    values["UPDATEIRQ"] = updateIrq(target, values["IRQFUNCS"]);
    values["LAST"] = std::to_string(target.regCount - 1);
    values["CHECKMODE"] = checkMode(target);
    values["LENGTHFIELD"] = target.shortBits == 0 ? "" : "    int len;        /* this instruction's bytes */\n";
    std::map<std::string, std::string> files;
    files["cpu.h"] = cHeader(target, "The CPU's state") + fill(kCpuH, values);
    files["cpu_registers.h"] = registersH(target);
    files["cpu_registers.c"] = cHeader(target, "The CPU's registers, by number") + fill(kRegistersC, values);
    files["helper.h"] = helperH(target);
    files["helper.c"] = cHeader(target, "The CPU's reset, interrupts and memory") + fill(kHelperC, values);
    files["op_helper.c"] = cHeader(target, "The translator's helpers") + fill(kOpHelperC, values);
    files["translate.c"] = translateTlibC(target, problems);
    files[className(target) + ".cs"] = cpuCs(target, problems);
    files["arch_exports.h"] = cHeader(target, "What Renode calls of the CPU") +
                              "\n#pragma once\n\n#include <stdint.h>\n\nvoid tlib_set_entry_point(uint32_t entry_point);\n";
    files["arch_exports.c"] = cHeader(target, "What Renode calls of the CPU") +
                              "\n#include <stdint.h>\n\n#include \"cpu.h\"\n#include \"unwind.h\"\n\n"
                              "void tlib_set_entry_point(uint32_t entry_point)\n{\n    cpu->pc = entry_point;\n    cpu->delay = 0;\n}\n\n"
                              "EXC_VOID_1(tlib_set_entry_point, uint32_t, entry_point)\n";
    files["arch_callbacks.h"] = cHeader(target, "What the CPU calls of Renode") +
                                "\n#pragma once\n\n#include <stdint.h>\n\nvoid tlib_on_cpu_halted(void);\n";
    files["arch_callbacks.c"] = cHeader(target, "What the CPU calls of Renode") +
                                "\n#include \"arch_callbacks.h\"\n#include \"callbacks.h\"\n\n"
                                "DEFAULT_VOID_HANDLER1(void tlib_on_cpu_halted, void)\n";
    return files;
}

} // namespace ptsim

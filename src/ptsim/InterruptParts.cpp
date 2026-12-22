// The CPU's interrupt inputs (plan 0.3:E18.T63): the board's lines into
// them, which pending input is taken and when, and a timer in the CPU, all
// from the system file. Written fresh for ptsim: the text below is ptasm's,
// under its licence.

#include <algorithm>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/SystemFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

// The place's bits where they sit in its register.
std::string bitsAt(const Place& place) {
    return hex(mask(place.hi - place.lo + 1) << static_cast<unsigned>(place.lo)) + "u";
}

// The inputs in the order they are taken: by priority, 1 first, then the
// rest by name.
std::vector<std::pair<std::string, const ptasm::SystemInterrupt*>> byPriority(const ptasm::System& system) {
    std::vector<std::pair<std::string, const ptasm::SystemInterrupt*>> inputs;
    inputs.reserve(system.interrupts.size());
    for (const auto& [name, input] : system.interrupts) {
        inputs.emplace_back(name, &input);
    }
    std::ranges::stable_sort(inputs, [](const auto& left, const auto& right) {
        return left.second->priority.value_or(std::numeric_limits<int>::max()) <
               right.second->priority.value_or(std::numeric_limits<int>::max());
    });
    return inputs;
}

// The condition under which an input is taken: pending, each enable set,
// and the mode allowing it (privilege.interruptEnable).
std::string takenWhen(const QemuTarget& target, const ptasm::System& system, const ptasm::SystemInterrupt& input,
                      Problems& problems) {
    Place const pending = placeOf(target, input.pending, problems);
    if (pending.reg == nullptr) {
        return "false";
    }
    std::string lines = readPlace(target, pending);
    std::vector<std::string> terms;
    for (const std::string& enable : input.enable) {
        Place const place = placeOf(target, enable, problems);
        if (place.reg == nullptr) {
            continue;
        }
        if (input.lines > 0 && enable.find('.') == std::string::npos) {
            lines.insert(0, "(");
            lines += " & " + readPlace(target, place);
            lines += ")"; // a bit for each line
        } else {
            terms.push_back(readPlace(target, place));
        }
    }
    std::string condition = input.lines > 0 ? lines + " != 0" : lines;
    for (const std::string& term : terms) {
        condition += " && " + term;
    }
    for (const auto& [mode, field] : system.privilege.interruptEnable) {
        auto const value = system.privilege.modes.find(mode);
        Place const place = placeOf(target, field, problems);
        if (value != system.privilege.modes.end() && place.reg != nullptr) {
            std::string const current = target.name + "_mode(env)";
            condition += " && (" + current + " < " + std::to_string(value->second) + " || " + readPlace(target, place) +
                         ")";
        }
    }
    return condition;
}

// update_irq: QEMU's CPU_INTERRUPT_HARD while any input is pending, so
// exec_interrupt is asked at the next instruction boundary.
std::string updateIrq(const QemuTarget& target, const ptasm::System& system, Problems& problems) {
    std::vector<std::string> pending;
    for (const auto& [name, input] : system.interrupts) {
        Place const place = placeOf(target, input.pending, problems);
        if (place.reg != nullptr) {
            pending.push_back(readPlace(target, place) + (input.lines > 0 ? " != 0" : ""));
        }
    }
    std::ostringstream text;
    text << "\n/* CPU_INTERRUPT_HARD while an input is pending: exec_interrupt then\n"
         << "   takes the first its enables and the mode allow. */\n"
         << "void " << target.name << "_update_irq(CPUArchState *env)\n{\n"
         << "    CPUState *cs = env_cpu(env);\n    bool pending = false;\n\n";
    for (const std::string& term : pending) {
        text << "    pending = pending || " << term << ";\n";
    }
    text << "    BQL_LOCK_GUARD();\n    if (pending) {\n        cpu_interrupt(cs, CPU_INTERRUPT_HARD);\n"
         << "    } else {\n        cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD);\n    }\n}\n";
    return text.str();
}

// A board's line into an input: its level is the input's pending bit, or
// for an input with lines, the line's bit in its pending register.
std::string lineHandler(const QemuTarget& target, const std::string& name, const ptasm::SystemInterrupt& input,
                        Problems& problems) {
    Place const pending = placeOf(target, input.pending, problems);
    if (pending.reg == nullptr) {
        return "";
    }
    std::ostringstream text;
    text << "\n/* The board's line" << (input.lines > 0 ? "s" : "") << " into " << name << ": "
         << (input.lines > 0 ? "line n's level is bit n of " : "its level is ") << input.pending << ". */\n"
         << "static void " << target.name << "_irq_" << ident(name) << "(void *opaque, int line, int level)\n{\n"
         << "    CPUArchState *env = cpu_env(CPU(opaque));\n";
    std::string const reg = readOf(target, *pending.reg);
    std::string const bit = input.lines > 0 ? "(1u << line)" : bitsAt(pending);
    text << "    uint32_t value = level ? " << reg << " | " << bit << " : " << reg << " & ~" << bit << ";\n\n"
         << "    " << rawWrite(target, *pending.reg, "value") << "\n"
         << "    " << target.name << "_update_irq(env);\n}\n";
    return text.str();
}

// exec_interrupt: the first input by priority that may be taken.
std::string execInterrupt(const QemuTarget& target, const ptasm::System& system, Problems& problems) {
    std::ostringstream text;
    text << "    CPUArchState *env = cpu_env(cs);\n\n"
         << "    if (!(request & CPU_INTERRUPT_HARD)) {\n        return false;\n    }\n";
    for (const auto& [name, input] : byPriority(system)) {
        text << "    if (" << takenWhen(target, system, *input, problems) << ") { /* " << name << " */\n"
             << "        env->irq_taken = 1;\n";
        if (input->number) {
            text << "        env->irq_number = " << *input->number << ";\n";
        }
        text << "        cs->exception_index = " << exceptionMacro(target, input->raises) << ";\n"
             << "        " << target.name << "_cpu_do_interrupt(cs);\n        return true;\n    }\n";
    }
    text << "    return false;\n";
    return text.str();
}

// The modes of a timer's mode field, by their names.
std::string modeCase(const ptasm::SystemField& field, const std::string& mode) {
    auto const found = field.values.find(mode);
    return found == field.values.end() ? "" : "    case " + std::to_string(found->second) + ": /* " + mode + " */\n";
}

const char* const kTimer = R"(
/* The timer raising @INPUT@: @COUNT@ counts at clock-hz; when its low
   bits match @COMPARE@ with @ENABLE@ set, the match sets @PENDING@, and
   @MODE@ says what follows. */
static uint64_t @NAME@_timer_ticks(const CPUArchState *env, int64_t now)
{
    return muldiv64(now - env->timer_base, env->clock_hz, NANOSECONDS_PER_SECOND);
}

uint32_t @NAME@_timer_count(const CPUArchState *env)
{
    if (!env->timer_counting || env->clock_hz == 0) {
        return env->timer_count;
    }
    return (uint32_t)@NAME@_timer_ticks(env, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* The next match, when counting. */
static void @NAME@_timer_schedule(CPUArchState *env)
{
    if (!env->timer_counting || env->clock_hz == 0) {
        timer_del(env->timer);
        return;
    }
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t ticks = @NAME@_timer_ticks(env, now);
    uint64_t delta = ((uint64_t)@COMPAREVALUE@ - ticks) & @COMPAREMASK@;

    if (delta == 0) {
        delta = @COMPAREMASK@ + 1;
    }
    timer_mod(env->timer, env->timer_base + (int64_t)muldiv64(ticks + delta, NANOSECONDS_PER_SECOND, env->clock_hz) + 1);
}

static void @NAME@_timer_stop(CPUArchState *env)
{
    env->timer_count = @NAME@_timer_count(env);
    env->timer_counting = 0;
}

static void @NAME@_timer_start(CPUArchState *env)
{
    if (!env->timer_counting && env->clock_hz != 0) {
        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                          (int64_t)muldiv64(env->timer_count, NANOSECONDS_PER_SECOND, env->clock_hz);
        env->timer_counting = 1;
    }
}

void @NAME@_timer_set_count(CPUArchState *env, uint32_t value)
{
    if (env->timer_counting && env->clock_hz != 0) {
        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                          (int64_t)muldiv64(value, NANOSECONDS_PER_SECOND, env->clock_hz);
    } else {
        env->timer_count = value;
    }
    @NAME@_timer_schedule(env);
}

/* A write to @MODEREG@: a change of mode starts or stops the count. */
void @NAME@_timer_control(CPUArchState *env, uint32_t old)
{
    uint32_t mode = @MODEVALUE@;

    if (mode != ((old >> @MODELO@) & @MODEMASK@)) {
        switch (mode) {
@DISABLED@            @NAME@_timer_stop(env);
            break;
        default:
            @NAME@_timer_start(env);
            break;
        }
    }
    @NAME@_timer_schedule(env);
}

static void @NAME@_timer_expired(void *opaque)
{
    CPUState *cs = opaque;
    CPUArchState *env = cpu_env(cs);

    if (@ENABLEVALUE@) {
        @SETPENDING@
        @NAME@_update_irq(env);
    }
    switch (@MODEVALUE@) {
@RESTART@        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        break;
@ONESHOT@        @NAME@_timer_stop(env);
        break;
    default:
        break;
    }
    @NAME@_timer_schedule(env);
    qemu_cpu_kick(cs);
}
)";

// A modes's case, or a case no value reaches when the field doesn't name it.
std::string caseOr(const ptasm::SystemField& field, const std::string& mode) {
    std::string const found = modeCase(field, mode);
    return found.empty() ? "    case -1: /* no " + mode + " */\n" : found;
}

// The timer's functions, for the input it raises.
std::string timerFunctions(const QemuTarget& target, const std::string& name, const ptasm::SystemInterrupt& input,
                           const ptasm::SystemTimer& timer, Problems& problems) {
    Place const compare = placeOf(target, timer.compare, problems);
    Place const mode = placeOf(target, timer.mode, problems);
    Place const enable = placeOf(target, timer.enable, problems);
    Place const pending = placeOf(target, input.pending, problems);
    const ptasm::SystemRegister* modeReg = mode.reg == nullptr ? nullptr : systemRegisterOf(target, *mode.reg);
    if (compare.reg == nullptr || mode.reg == nullptr || enable.reg == nullptr || pending.reg == nullptr ||
        modeReg == nullptr) {
        return "";
    }
    const ptasm::SystemField& field = modeReg->fields.at(timer.mode.substr(timer.mode.find('.') + 1));
    std::string const disabled = modeCase(field, "disabled");
    return fill(kTimer, {{"NAME", target.name},
                         {"INPUT", name},
                         {"COUNT", timer.count},
                         {"COMPARE", timer.compare},
                         {"ENABLE", timer.enable},
                         {"PENDING", input.pending},
                         {"MODE", timer.mode},
                         {"MODEREG", mode.reg->name},
                         {"COMPAREVALUE", readPlace(target, compare)},
                         {"COMPAREMASK", hex(mask(compare.hi - compare.lo + 1)) + "u"},
                         {"MODEVALUE", readPlace(target, mode)},
                         {"MODELO", std::to_string(mode.lo)},
                         {"MODEMASK", hex(mask(mode.hi - mode.lo + 1)) + "u"},
                         {"DISABLED", disabled.empty() ? "    case -1: /* no disabled */\n" : "    " + disabled},
                         {"ENABLEVALUE", readPlace(target, enable)},
                         {"SETPENDING", rawWrite(target, *pending.reg,
                                                 readOf(target, *pending.reg) + " | " + bitsAt(pending))},
                         {"RESTART", caseOr(field, "restart")},
                         {"ONESHOT", caseOr(field, "oneShot")}});
}

} // namespace

std::map<std::string, std::string> interruptParts(const QemuTarget& target, Problems& problems) {
    std::map<std::string, std::string> values = {
        {"IRQSTATE", ""},  {"IRQKEEP", ""},  {"IRQDECLS", ""}, {"IRQFUNCS", ""},      {"IRQINCLUDES", ""},
        {"IRQREALIZE", ""}, {"IRQRESET", ""}, {"IRQPROP", ""},
        {"EXECINTERRUPT", "    return false;\n"},
    };
    if (!target.system || target.system->interrupts.empty()) {
        return values;
    }
    const ptasm::System& system = *target.system;
    std::string const name = target.name;
    values["IRQSTATE"] = "    uint32_t irq_taken;   /* the exception being taken is an interrupt */\n"
                         "    uint32_t irq_number;  /* and the number it saves */\n";
    values["IRQDECLS"] = "\nvoid " + name + "_update_irq(CPUArchState *env);\n";
    values["IRQINCLUDES"] = "#include \"qemu/main-loop.h\"\n";
    std::ostringstream functions;
    std::ostringstream realize;
    functions << updateIrq(target, system, problems);
    for (const auto& [input, entry] : system.interrupts) {
        if (entry.timer) {
            if (!values["IRQKEEP"].empty()) {
                problems.emplace_back(InFile::system, "interrupt '" + input + "': ptsim writes one timer in the CPU");
                continue;
            }
            values["IRQSTATE"] += "    int64_t timer_base;    /* when the timer's count was 0 */\n"
                                  "    uint32_t timer_count;  /* its count while it isn't counting */\n"
                                  "    uint32_t timer_counting;\n";
            values["IRQKEEP"] = "    QEMUTimer *timer;      /* the timer's next match */\n"
                                "    uint32_t clock_hz;     /* its clock: the board's */\n";
            for (const char* declaration : {"uint32_t @_timer_count(const CPUArchState *env);\n",
                                            "void @_timer_set_count(CPUArchState *env, uint32_t value);\n",
                                            "void @_timer_control(CPUArchState *env, uint32_t old);\n"}) {
                std::string line = declaration;
                values["IRQDECLS"] += line.replace(line.find('@'), 1, name);
            }
            values["IRQINCLUDES"] += "#include \"qemu/timer.h\"\n";
            functions << timerFunctions(target, input, entry, *entry.timer, problems);
            realize << "    cpu_env(cs)->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, " << name << "_timer_expired, cs);\n";
            values["IRQRESET"] = "    if (env->timer != NULL) {\n        timer_del(env->timer);\n    }\n";
            values["IRQPROP"] = "    DEFINE_PROP_UINT32(\"clock-hz\", " + target.upper + "CPU, env.clock_hz, 0),\n";
            continue;
        }
        functions << lineHandler(target, input, entry, problems);
        realize << "    qdev_init_gpio_in_named(dev, " << name << "_irq_" << ident(input) << ", \"" << input << "\", "
                << std::max(entry.lines, 1) << ");\n";
    }
    values["IRQFUNCS"] = functions.str();
    values["IRQREALIZE"] = realize.str();
    values["EXECINTERRUPT"] = execInterrupt(target, system, problems);
    return values;
}

} // namespace ptsim

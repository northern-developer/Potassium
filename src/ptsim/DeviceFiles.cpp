// The devices ptsim writes itself, for a board whose QEMU models need
// QEMU's own CPU (plan 0.3:E18.T63): a CLINT and a PLIC, from the device
// catalogue's registers and the SiFive specifications. Written fresh for
// ptsim: the text below is ptasm's, under its licence.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Problem.h"
#include "ptasm/cpu/BoardFile.h"

#include "QemuTarget.h"

namespace ptsim {
namespace {

const char* const kClint = R"(
/*
 * The CLINT (riscv,clint0) for @NAME@'s boards: msip at @MSIP@, mtimecmp
 * at @MTIMECMP@ and mtime at @MTIME@, mtime counting at timebase-hz. Its
 * software output is msip's bit 0; its timer output is mtime >= mtimecmp.
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "qemu/timer.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"

#define TYPE_CLINT "@NAME@-clint"
OBJECT_DECLARE_SIMPLE_TYPE(ClintState, CLINT)

struct ClintState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    qemu_irq software;
    qemu_irq timer;
    QEMUTimer *alarm;
    uint64_t size;
    uint32_t timebase_hz;
    uint32_t msip;
    uint64_t mtimecmp;
    uint64_t mtime_offset; /* mtime less the virtual clock's ticks */
};

static uint64_t clint_mtime(ClintState *s)
{
    return muldiv64(qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL), s->timebase_hz, NANOSECONDS_PER_SECOND) + s->mtime_offset;
}

static void clint_update(ClintState *s)
{
    uint64_t now = clint_mtime(s);
    uint64_t wait;

    qemu_set_irq(s->software, s->msip & 1);
    if (now >= s->mtimecmp) {
        qemu_irq_raise(s->timer);
        timer_del(s->alarm);
        return;
    }
    qemu_irq_lower(s->timer);
    wait = s->mtimecmp - now;
    if (s->timebase_hz == 0 || wait > (uint64_t)INT32_MAX * s->timebase_hz) {
        timer_del(s->alarm); /* never, as a run goes */
        return;
    }
    timer_mod(s->alarm, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) +
                        (int64_t)muldiv64(wait, NANOSECONDS_PER_SECOND, s->timebase_hz) + 1);
}

static void clint_alarm(void *opaque)
{
    clint_update(opaque);
}

/* `value`'s bytes at `shift` of a 64-bit register, `size` of them. */
static uint64_t clint_deposit(uint64_t old, unsigned shift, unsigned size, uint64_t value)
{
    return size == 8 ? value : deposit64(old, shift * 8, size * 8, value);
}

static uint64_t clint_read(void *opaque, hwaddr addr, unsigned size)
{
    ClintState *s = opaque;
    uint64_t value;

    if (addr - @MSIP@ < 4) {
        value = s->msip;
    } else if (addr - @MTIMECMP@ < 8) {
        value = s->mtimecmp >> ((addr - @MTIMECMP@) * 8);
    } else if (addr - @MTIME@ < 8) {
        value = clint_mtime(s) >> ((addr - @MTIME@) * 8);
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "@NAME@-clint: no register at 0x%" HWADDR_PRIx "\n", addr);
        return 0;
    }
    return size == 8 ? value : value & 0xffffffffu;
}

static void clint_write(void *opaque, hwaddr addr, uint64_t value, unsigned size)
{
    ClintState *s = opaque;

    if (addr - @MSIP@ < 4) {
        s->msip = value & 1;
    } else if (addr - @MTIMECMP@ < 8) {
        s->mtimecmp = clint_deposit(s->mtimecmp, addr - @MTIMECMP@, size, value);
    } else if (addr - @MTIME@ < 8) {
        uint64_t mtime = clint_deposit(clint_mtime(s), addr - @MTIME@, size, value);

        s->mtime_offset = mtime - (clint_mtime(s) - s->mtime_offset);
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "@NAME@-clint: no register at 0x%" HWADDR_PRIx "\n", addr);
        return;
    }
    clint_update(s);
}

static const MemoryRegionOps clint_ops = {
    .read = clint_read,
    .write = clint_write,
    .endianness = @ENDIAN@,
    .valid = { .min_access_size = 4, .max_access_size = 8 },
    .impl = { .min_access_size = 4, .max_access_size = 8 },
};

static void clint_realize(DeviceState *dev, Error **errp)
{
    ClintState *s = CLINT(dev);

    memory_region_init_io(&s->mmio, OBJECT(dev), &clint_ops, s, TYPE_CLINT, s->size);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->mmio);
    qdev_init_gpio_out_named(dev, &s->software, "software", 1);
    qdev_init_gpio_out_named(dev, &s->timer, "timer", 1);
    s->alarm = timer_new_ns(QEMU_CLOCK_VIRTUAL, clint_alarm, s);
}

static void clint_reset(DeviceState *dev)
{
    ClintState *s = CLINT(dev);

    s->msip = 0;
    s->mtimecmp = UINT64_MAX;
    s->mtime_offset = 0;
    timer_del(s->alarm);
}

static const Property clint_properties[] = {
    DEFINE_PROP_UINT64("size", ClintState, size, @SIZE@),
    DEFINE_PROP_UINT32("timebase-hz", ClintState, timebase_hz, @TIMEBASE@),
};

static void clint_class_init(ObjectClass *oc, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(oc);

    dc->realize = clint_realize;
    device_class_set_legacy_reset(dc, clint_reset);
    device_class_set_props(dc, clint_properties);
}

static const TypeInfo clint_info = {
    .name = TYPE_CLINT,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(ClintState),
    .class_init = clint_class_init,
};

static void clint_register_types(void)
{
    type_register_static(&clint_info);
}

type_init(clint_register_types)
)";

const char* const kPlic = R"(
/*
 * The PLIC (sifive,plic-1.0.0) for @NAME@'s boards: @LINES@ lines, line 0
 * none; a context for each output (@OUTPUTS@). A line going high makes it
 * pending; a claim takes the pending, enabled line of highest priority
 * above the context's threshold and holds it until its completion, after
 * which a line still high is pending again. Each output is high while its
 * context has a line to claim.
 */

#include "qemu/osdep.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "hw/core/irq.h"
#include "hw/core/qdev-properties.h"
#include "hw/core/sysbus.h"

#define TYPE_PLIC "@NAME@-plic"
OBJECT_DECLARE_SIMPLE_TYPE(PlicState, PLIC)

#define PLIC_LINES @LINES@
#define PLIC_WORDS ((PLIC_LINES + 31) / 32)
#define PLIC_CONTEXTS @CONTEXTS@

struct PlicState {
    SysBusDevice parent_obj;

    MemoryRegion mmio;
    uint64_t size;
    qemu_irq out[PLIC_CONTEXTS];
    uint32_t priority[PLIC_LINES];
    uint32_t pending[PLIC_WORDS];
    uint32_t claimed[PLIC_WORDS];
    uint32_t level[PLIC_WORDS];
    uint32_t enable[PLIC_CONTEXTS][PLIC_WORDS];
    uint32_t threshold[PLIC_CONTEXTS];
};

/* Each context's registers, in output order: @OUTPUTS@. */
static const hwaddr plic_enable_at[PLIC_CONTEXTS] = { @ENABLES@ };
static const hwaddr plic_threshold_at[PLIC_CONTEXTS] = { @THRESHOLDS@ };
static const hwaddr plic_claim_at[PLIC_CONTEXTS] = { @CLAIMS@ };
static const char *const plic_outputs[PLIC_CONTEXTS] = { @OUTPUTNAMES@ };

static bool plic_bit(const uint32_t *words, int line)
{
    return (words[line / 32] >> (line % 32)) & 1;
}

static void plic_set_bit(uint32_t *words, int line, bool value)
{
    words[line / 32] = deposit32(words[line / 32], line % 32, 1, value);
}

/* The line a context would claim: 0 for none. */
static int plic_best(PlicState *s, int context)
{
    int best = 0;
    uint32_t highest = s->threshold[context];

    for (int line = 1; line < PLIC_LINES; line++) {
        if (plic_bit(s->pending, line) && !plic_bit(s->claimed, line) && plic_bit(s->enable[context], line) &&
            s->priority[line] > highest) {
            best = line;
            highest = s->priority[line];
        }
    }
    return best;
}

static void plic_update(PlicState *s)
{
    for (int context = 0; context < PLIC_CONTEXTS; context++) {
        qemu_set_irq(s->out[context], plic_best(s, context) != 0);
    }
}

static void plic_line(void *opaque, int line, int level)
{
    PlicState *s = opaque;

    plic_set_bit(s->level, line, level != 0);
    if (level && !plic_bit(s->claimed, line)) {
        plic_set_bit(s->pending, line, true);
    }
    plic_update(s);
}

/* The context whose register `addr` is, by the table `at`: -1 for none. */
static int plic_context(const hwaddr *at, hwaddr addr, hwaddr bytes)
{
    for (int context = 0; context < PLIC_CONTEXTS; context++) {
        if (addr >= at[context] && addr < at[context] + bytes) {
            return context;
        }
    }
    return -1;
}

static uint64_t plic_read(void *opaque, hwaddr addr, unsigned size)
{
    PlicState *s = opaque;
    int context;

    if (addr - @PRIORITY@ < PLIC_LINES * 4) {
        return s->priority[(addr - @PRIORITY@) / 4];
    }
    if (addr - @PENDING@ < PLIC_WORDS * 4) {
        return s->pending[(addr - @PENDING@) / 4];
    }
    if ((context = plic_context(plic_enable_at, addr, PLIC_WORDS * 4)) >= 0) {
        return s->enable[context][(addr - plic_enable_at[context]) / 4];
    }
    if ((context = plic_context(plic_threshold_at, addr, 4)) >= 0) {
        return s->threshold[context];
    }
    if ((context = plic_context(plic_claim_at, addr, 4)) >= 0) {
        int line = plic_best(s, context);

        if (line != 0) {
            plic_set_bit(s->pending, line, false);
            plic_set_bit(s->claimed, line, true);
            plic_update(s);
        }
        return line;
    }
    qemu_log_mask(LOG_GUEST_ERROR, "@NAME@-plic: no register at 0x%" HWADDR_PRIx "\n", addr);
    return 0;
}

static void plic_write(void *opaque, hwaddr addr, uint64_t value, unsigned size)
{
    PlicState *s = opaque;
    int context;

    if (addr - @PRIORITY@ < PLIC_LINES * 4) {
        if (addr != @PRIORITY@) { /* line 0 is none */
            s->priority[(addr - @PRIORITY@) / 4] = value;
        }
    } else if ((context = plic_context(plic_enable_at, addr, PLIC_WORDS * 4)) >= 0) {
        s->enable[context][(addr - plic_enable_at[context]) / 4] = value & (addr == plic_enable_at[context] ? ~1u : ~0u);
    } else if ((context = plic_context(plic_threshold_at, addr, 4)) >= 0) {
        s->threshold[context] = value;
    } else if ((context = plic_context(plic_claim_at, addr, 4)) >= 0) {
        if (value > 0 && value < PLIC_LINES && plic_bit(s->claimed, value)) {
            plic_set_bit(s->claimed, value, false); /* completed */
            if (plic_bit(s->level, value)) {
                plic_set_bit(s->pending, value, true);
            }
        }
    } else {
        qemu_log_mask(LOG_GUEST_ERROR, "@NAME@-plic: no register at 0x%" HWADDR_PRIx "\n", addr);
        return;
    }
    plic_update(s);
}

static const MemoryRegionOps plic_ops = {
    .read = plic_read,
    .write = plic_write,
    .endianness = @ENDIAN@,
    .valid = { .min_access_size = 4, .max_access_size = 4 },
    .impl = { .min_access_size = 4, .max_access_size = 4 },
};

static void plic_realize(DeviceState *dev, Error **errp)
{
    PlicState *s = PLIC(dev);

    memory_region_init_io(&s->mmio, OBJECT(dev), &plic_ops, s, TYPE_PLIC, s->size);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->mmio);
    qdev_init_gpio_in(dev, plic_line, PLIC_LINES);
    for (int context = 0; context < PLIC_CONTEXTS; context++) {
        qdev_init_gpio_out_named(dev, &s->out[context], plic_outputs[context], 1);
    }
}

static void plic_reset(DeviceState *dev)
{
    PlicState *s = PLIC(dev);

    memset(s->priority, 0, sizeof(s->priority));
    memset(s->pending, 0, sizeof(s->pending));
    memset(s->claimed, 0, sizeof(s->claimed));
    memset(s->enable, 0, sizeof(s->enable));
    memset(s->threshold, 0, sizeof(s->threshold));
}

static const Property plic_properties[] = {
    DEFINE_PROP_UINT64("size", PlicState, size, @SIZE@),
};

static void plic_class_init(ObjectClass *oc, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(oc);

    dc->realize = plic_realize;
    device_class_set_legacy_reset(dc, plic_reset);
    device_class_set_props(dc, plic_properties);
}

static const TypeInfo plic_info = {
    .name = TYPE_PLIC,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(PlicState),
    .class_init = plic_class_init,
};

static void plic_register_types(void)
{
    type_register_static(&plic_info);
}

type_init(plic_register_types)
)";

// A register's offset in the device, after the scale; nullopt when the
// type has no such register.
std::optional<uint64_t> offsetOf(const ptasm::DeviceType& type, const std::string& name) {
    auto const found = type.registers.find(name);
    if (found == type.registers.end()) {
        return std::nullopt;
    }
    return static_cast<uint64_t>(found->second.offset) * static_cast<uint64_t>(type.scale);
}

std::optional<std::string> clint(const QemuTarget& target, const std::string& typeName, const ptasm::DeviceType& type,
                                 const std::string& endian, Problems& problems) {
    std::map<std::string, std::string> values = {{"NAME", target.name}, {"ENDIAN", endian}, {"SIZE", hex(type.size)}};
    for (const auto& [key, name] : {std::pair{"MSIP", "msip"}, {"MTIMECMP", "mtimecmp"}, {"MTIME", "mtime"}}) {
        std::optional<uint64_t> const offset = offsetOf(type, name);
        if (!offset) {
            problems.emplace_back(InFile::devices, "device type '" + typeName + "': ptsim's CLINT needs a register '" + name + "'");
            return std::nullopt;
        }
        values[key] = hex(*offset);
    }
    auto const timebase = type.props.find("timebaseHz");
    values["TIMEBASE"] = std::to_string(timebase == type.props.end() ? 0 : timebase->second);
    return fill(kClint, values);
}

std::optional<std::string> plic(const QemuTarget& target, const std::string& typeName, const ptasm::DeviceType& type,
                                const std::string& endian, Problems& problems) {
    std::map<std::string, std::string> values = {{"NAME", target.name},
                                                 {"ENDIAN", endian},
                                                 {"SIZE", hex(type.size)},
                                                 {"LINES", std::to_string(type.lines)},
                                                 {"CONTEXTS", std::to_string(type.outputs.size())}};
    std::string outputs;
    std::map<std::string, std::string> tables;
    for (const std::string& output : type.outputs) {
        outputs += outputs.empty() ? output : ", " + output;
        tables["OUTPUTNAMES"] += "\"" + output;
        tables["OUTPUTNAMES"] += "\", ";
        for (const auto& [key, prefix] : {std::pair{"ENABLES", "enable_"}, {"THRESHOLDS", "threshold_"}, {"CLAIMS", "claim_"}}) {
            std::optional<uint64_t> const offset = offsetOf(type, prefix + output);
            if (!offset) {
                std::string problem = "device type '" + typeName + "': ptsim's PLIC needs a register '" + prefix;
                problem += output;
                problem += "' for its output '";
                problem += output;
                problem += "'";
                problems.emplace_back(InFile::devices, std::move(problem));
                return std::nullopt;
            }
            tables[key] += hex(*offset) + ", ";
        }
    }
    for (const auto& [key, name] : {std::pair{"PRIORITY", "priority"}, {"PENDING", "pending"}}) {
        std::optional<uint64_t> const offset = offsetOf(type, name);
        if (!offset) {
            problems.emplace_back(InFile::devices, "device type '" + typeName + "': ptsim's PLIC needs a register '" + name + "'");
            return std::nullopt;
        }
        values[key] = hex(*offset);
    }
    values["OUTPUTS"] = outputs;
    for (auto& [key, table] : tables) {
        values[key] = table.substr(0, table.size() - 2);
    }
    return fill(kPlic, values);
}

} // namespace

std::optional<OwnDevice> ownDevice(const QemuTarget& target, const std::string& typeName, const ptasm::DeviceType& type,
                                   bool bigEndian, Problems& problems) {
    std::string const endian = bigEndian ? "DEVICE_BIG_ENDIAN" : "DEVICE_LITTLE_ENDIAN";
    if (type.compatible == "riscv,clint0") {
        std::optional<std::string> source = clint(target, typeName, type, endian, problems);
        if (!source) {
            return std::nullopt;
        }
        return OwnDevice{.file = "clint.c", .type = target.name + "-clint", .source = std::move(*source)};
    }
    if (type.compatible == "sifive,plic-1.0.0") {
        std::optional<std::string> source = plic(target, typeName, type, endian, problems);
        if (!source) {
            return std::nullopt;
        }
        return OwnDevice{.file = "plic.c", .type = target.name + "-plic", .source = std::move(*source)};
    }
    return std::nullopt;
}

} // namespace ptsim

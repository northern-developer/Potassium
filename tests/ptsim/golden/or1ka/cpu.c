/*
 * The CPU for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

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
#include "qemu/main-loop.h"
#include "qemu/timer.h"
#include "hw/core/qdev-properties.h"

#include "exec/page-protection.h"
#include "hw/core/sysemu-cpu-ops.h"
#endif

/* CPU_INTERRUPT_HARD while an input is pending: exec_interrupt then
   takes the first its enables and the mode allow. */
void or1ka_update_irq(CPUArchState *env)
{
    CPUState *cs = env_cpu(env);
    bool pending = false;

    pending = pending || env->reg_PICSR != 0;
    pending = pending || ((env->reg_TTMR >> 28) & 0x1);
    BQL_LOCK_GUARD();
    if (pending) {
        cpu_interrupt(cs, CPU_INTERRUPT_HARD);
    } else {
        cpu_reset_interrupt(cs, CPU_INTERRUPT_HARD);
    }
}

/* The board's lines into external: line n's level is bit n of PICSR. */
static void or1ka_irq_external(void *opaque, int line, int level)
{
    CPUArchState *env = cpu_env(CPU(opaque));
    uint32_t value = level ? env->reg_PICSR | (1u << line) : env->reg_PICSR & ~(1u << line);

    env->reg_PICSR = value;
    or1ka_update_irq(env);
}

/* The timer raising tick: TTCR counts at clock-hz; when its low
   bits match TTMR.TP with TTMR.IE set, the match sets TTMR.IP, and
   TTMR.M says what follows. */
static uint64_t or1ka_timer_ticks(const CPUArchState *env, int64_t now)
{
    return muldiv64(now - env->timer_base, env->clock_hz, NANOSECONDS_PER_SECOND);
}

uint32_t or1ka_timer_count(const CPUArchState *env)
{
    if (!env->timer_counting || env->clock_hz == 0) {
        return env->timer_count;
    }
    return (uint32_t)or1ka_timer_ticks(env, qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL));
}

/* The next match, when counting. */
static void or1ka_timer_schedule(CPUArchState *env)
{
    if (!env->timer_counting || env->clock_hz == 0) {
        timer_del(env->timer);
        return;
    }
    int64_t now = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
    uint64_t ticks = or1ka_timer_ticks(env, now);
    uint64_t delta = ((uint64_t)((env->reg_TTMR >> 0) & 0xfffffff) - ticks) & 0xfffffffu;

    if (delta == 0) {
        delta = 0xfffffffu + 1;
    }
    timer_mod(env->timer, env->timer_base + (int64_t)muldiv64(ticks + delta, NANOSECONDS_PER_SECOND, env->clock_hz) + 1);
}

static void or1ka_timer_stop(CPUArchState *env)
{
    env->timer_count = or1ka_timer_count(env);
    env->timer_counting = 0;
}

static void or1ka_timer_start(CPUArchState *env)
{
    if (!env->timer_counting && env->clock_hz != 0) {
        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                          (int64_t)muldiv64(env->timer_count, NANOSECONDS_PER_SECOND, env->clock_hz);
        env->timer_counting = 1;
    }
}

void or1ka_timer_set_count(CPUArchState *env, uint32_t value)
{
    if (env->timer_counting && env->clock_hz != 0) {
        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL) -
                          (int64_t)muldiv64(value, NANOSECONDS_PER_SECOND, env->clock_hz);
    } else {
        env->timer_count = value;
    }
    or1ka_timer_schedule(env);
}

/* A write to TTMR: a change of mode starts or stops the count. */
void or1ka_timer_control(CPUArchState *env, uint32_t old)
{
    uint32_t mode = ((env->reg_TTMR >> 30) & 0x3);

    if (mode != ((old >> 30) & 0x3u)) {
        switch (mode) {
        case 0: /* disabled */
            or1ka_timer_stop(env);
            break;
        default:
            or1ka_timer_start(env);
            break;
        }
    }
    or1ka_timer_schedule(env);
}

static void or1ka_timer_expired(void *opaque)
{
    CPUState *cs = opaque;
    CPUArchState *env = cpu_env(cs);

    if (((env->reg_TTMR >> 29) & 0x1)) {
        env->reg_TTMR = env->reg_TTMR | 0x10000000u;
        or1ka_update_irq(env);
    }
    switch (((env->reg_TTMR >> 30) & 0x3)) {
    case 1: /* restart */
        env->timer_base = qemu_clock_get_ns(QEMU_CLOCK_VIRTUAL);
        break;
    case 2: /* oneShot */
        or1ka_timer_stop(env);
        break;
    default:
        break;
    }
    or1ka_timer_schedule(env);
    qemu_cpu_kick(cs);
}

static void or1ka_cpu_set_pc(CPUState *cs, vaddr value)
{
    CPUArchState *env = cpu_env(cs);

    env->pc = value;
    env->delay = 0;
}

static vaddr or1ka_cpu_get_pc(CPUState *cs)
{
    return cpu_env(cs)->pc;
}

/* A block is made for its address and the delay slot it starts in. */
static TCGTBCPUState or1ka_get_tb_cpu_state(CPUState *cs)
{
    CPUArchState *env = cpu_env(cs);

    return (TCGTBCPUState){ .pc = env->pc, .flags = env->delay };
}

static void or1ka_cpu_synchronize_from_tb(CPUState *cs, const TranslationBlock *tb)
{
    tcg_debug_assert(!tcg_cflags_has(cs, CF_PCREL));
    cpu_env(cs)->pc = tb->pc;
}

static void or1ka_restore_state_to_opc(CPUState *cs, const TranslationBlock *tb, const uint64_t *data)
{
    CPUArchState *env = cpu_env(cs);

    env->pc = data[0];
    env->delay = data[1];
}

static int or1ka_cpu_mmu_index(CPUState *cs, bool ifetch)
{
    return 0;
}

static void or1ka_cpu_reset_hold(Object *obj, ResetType type)
{
    CPUState *cs = CPU(obj);
    CPUArchState *env = cpu_env(cs);
    OR1KACPUClass *klass = OR1KA_CPU_GET_CLASS(obj);

    if (klass->parent_phases.hold) {
        klass->parent_phases.hold(obj, type);
    }
    if (env->timer != NULL) {
        timer_del(env->timer);
    }
    memset(env, 0, offsetof(CPUArchState, end_reset_fields));
    env->pc = 0x100;
    or1ka_set_SR(env, 0x8001u);
    cs->exception_index = -1;
}

static void or1ka_cpu_realizefn(DeviceState *dev, Error **errp)
{
    CPUState *cs = CPU(dev);
    OR1KACPUClass *klass = OR1KA_CPU_GET_CLASS(dev);
    Error *local_err = NULL;

    cpu_common_realize(cs, &local_err);
    if (local_err != NULL) {
        error_propagate(errp, local_err);
        return;
    }
    qdev_init_gpio_in_named(dev, or1ka_irq_external, "external", 32);
    cpu_env(cs)->timer = timer_new_ns(QEMU_CLOCK_VIRTUAL, or1ka_timer_expired, cs);
    qemu_init_vcpu(cs);
    cpu_reset(cs);
    klass->parent_realize(dev, errp);
}

static ObjectClass *or1ka_cpu_class_by_name(const char *model)
{
    g_autofree char *name = g_strdup_printf(OR1KA_CPU_TYPE_NAME("%s"), model);

    return object_class_by_name(name);
}

static void or1ka_cpu_dump_state(CPUState *cs, FILE *f, int flags)
{
    CPUArchState *env = cpu_env(cs);

    qemu_fprintf(f, "PC=%08x\n", env->pc);
    for (int i = 0; i < 32; i++) {
        qemu_fprintf(f, "R%02d=%08x%c", i, env->gpr[i], (i % 4) == 3 ? '\n' : ' ');
    }
}

/* GDB's name for the architecture. */
static const char *or1ka_cpu_gdb_arch_name(CPUState *cs)
{
    return "or1k";
}

/* GDB's registers: in org.gnu.gdb.or1k.group0's order. */
static int or1ka_cpu_gdb_read_register(CPUState *cs, GByteArray *buf, int n)
{
    CPUArchState *env = cpu_env(cs);

    switch (n) {
    case 0: /* r0 */
        return gdb_get_reg32(buf, 0x0);
    case 32: /* ppc */
        return gdb_get_reg32(buf, env->reg_PPC);
    case 33: /* npc */
        return gdb_get_reg32(buf, env->pc);
    case 34: /* sr */
        return gdb_get_reg32(buf, or1ka_get_SR(env));
    default:
        if (n < 32) {
            return gdb_get_reg32(buf, env->gpr[n]);
        }
        return 0;
    }
}

static int or1ka_cpu_gdb_write_register(CPUState *cs, uint8_t *buf, int n)
{
    CPUArchState *env = cpu_env(cs);
    uint32_t value = ldl_be_p(buf);

    switch (n) {
    case 0: /* r0 */
        break;
    case 32: /* ppc */
        env->reg_PPC = value;
        break;
    case 33: /* npc */
        if (env->pc != value) {
            env->pc = value;
            env->delay = 0;
        }
        break;
    case 34: /* sr */
        or1ka_set_SR(env, value);
        break;
    default:
        if (n < 32) {
            env->gpr[n] = value;
        }
        break;
    }
    return 4;
}

#ifndef CONFIG_USER_ONLY
static bool or1ka_cpu_has_work(CPUState *cs)
{
    return cpu_test_interrupt(cs, CPU_INTERRUPT_HARD);
}

/* Without an MMU, every address is its own. */
static bool or1ka_cpu_translate_for_debug(CPUState *cs, vaddr addr, TranslateForDebugResult *result)
{
    result->physaddr = addr;
    result->attrs = MEMTXATTRS_UNSPECIFIED;
    result->lg_page_size = TARGET_PAGE_BITS;
    return true;
}

static bool or1ka_cpu_tlb_fill(CPUState *cs, vaddr addr, int size, MMUAccessType access_type, int mmu_idx,
                                 bool probe, uintptr_t retaddr)
{
    tlb_set_page(cs, addr & TARGET_PAGE_MASK, addr & TARGET_PAGE_MASK, PAGE_READ | PAGE_WRITE | PAGE_EXEC,
                 mmu_idx, TARGET_PAGE_SIZE);
    return true;
}

static void or1ka_cpu_do_interrupt(CPUState *cs);

static bool or1ka_cpu_exec_interrupt(CPUState *cs, int request)
{
    CPUArchState *env = cpu_env(cs);

    if (!(request & CPU_INTERRUPT_HARD)) {
        return false;
    }
    if (((env->reg_TTMR >> 28) & 0x1) && ((or1ka_get_SR(env) >> 1) & 0x1)) { /* tick */
        env->irq_taken = 1;
        cs->exception_index = OR1KA_EXCP_TICK;
        or1ka_cpu_do_interrupt(cs);
        return true;
    }
    if ((env->reg_PICSR & env->reg_PICMR) != 0 && ((or1ka_get_SR(env) >> 2) & 0x1)) { /* external */
        env->irq_taken = 1;
        cs->exception_index = OR1KA_EXCP_INTERRUPT;
        or1ka_cpu_do_interrupt(cs);
        return true;
    }
    return false;
}

static void or1ka_cpu_do_interrupt(CPUState *cs)
{
    CPUArchState *env = cpu_env(cs);
    bool slot = env->delay != 0;
    bool has_address = false;
    uint32_t pc = env->pc;
    uint32_t address = 0;
    uint32_t number;
    uint32_t vector;

    switch (cs->exception_index) {
    case OR1KA_EXCP_BUS_ERROR:
        vector = 0x200;
        number = 2;
        address = env->fault;
        has_address = true;
        break;
    case OR1KA_EXCP_DATA_PAGE_FAULT:
        vector = 0x300;
        number = 3;
        address = env->fault;
        has_address = true;
        break;
    case OR1KA_EXCP_INSN_PAGE_FAULT:
        vector = 0x400;
        number = 4;
        address = env->pc;
        has_address = true;
        break;
    case OR1KA_EXCP_TICK:
        vector = 0x500;
        number = 5;
        if (!env->irq_taken) {
            pc = env->pc + 4;
        }
        break;
    case OR1KA_EXCP_ALIGNMENT:
        vector = 0x600;
        number = 6;
        address = env->fault;
        has_address = true;
        break;
    case OR1KA_EXCP_ILLEGAL:
        vector = 0x700;
        number = 7;
        address = env->pc;
        has_address = true;
        break;
    case OR1KA_EXCP_INTERRUPT:
        vector = 0x800;
        number = 8;
        if (!env->irq_taken) {
            pc = env->pc + 4;
        }
        break;
    case OR1KA_EXCP_DTLB_MISS:
        vector = 0x900;
        number = 9;
        address = env->fault;
        has_address = true;
        break;
    case OR1KA_EXCP_ITLB_MISS:
        vector = 0xa00;
        number = 10;
        address = env->pc;
        has_address = true;
        break;
    case OR1KA_EXCP_RANGE:
        vector = 0xb00;
        number = 11;
        break;
    case OR1KA_EXCP_SYSCALL:
        vector = 0xc00;
        number = 12;
        pc = env->pc + 4;
        break;
    case OR1KA_EXCP_FPE:
        vector = 0xd00;
        number = 13;
        pc = env->pc + 4;
        break;
    case OR1KA_EXCP_BREAKPOINT:
        vector = 0xe00;
        number = 14;
        break;
    default:
        cs->exception_index = -1;
        return;
    }
    if (slot) {
        pc = env->pc - 4; /* the jump's own address */
    }
    (void)number;
    uint32_t save_0 = address;
    uint32_t save_1 = pc;
    uint32_t save_2 = or1ka_get_SR(env);

    if (has_address) {
        or1ka_put_EEAR(env, save_0);
    }
    or1ka_put_EPCR(env, save_1);
    or1ka_put_ESR(env, save_2);
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x20) | ((0x0u & 0x1) << 5));
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x4) | ((0x0u & 0x1) << 2));
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x40) | ((0x0u & 0x1) << 6));
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x1) | ((0x1u & 0x1) << 0));
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x2) | ((0x0u & 0x1) << 1));
    or1ka_put_SR(env, (or1ka_get_SR(env) & ~0x2000) | ((slot & 0x1) << 13));
    env->pc = vector;
    env->delay = 0;
    env->irq_taken = 0;
    cs->exception_index = -1;
}

/* A misaligned load or store raises the system file's exception. */
static G_NORETURN void or1ka_cpu_do_unaligned_access(CPUState *cs, vaddr addr, MMUAccessType access_type, int mmu_idx,
    uintptr_t retaddr)
{
    cpu_env(cs)->fault = addr;
    cs->exception_index = access_type == MMU_DATA_STORE ? OR1KA_EXCP_ALIGNMENT : OR1KA_EXCP_ALIGNMENT;
    cpu_loop_exit_restore(cs, retaddr);
}

static const struct SysemuCPUOps or1ka_sysemu_ops = {
    .has_work = or1ka_cpu_has_work,
    .translate_for_debug = or1ka_cpu_translate_for_debug,
};
#endif

static const TCGCPUOps or1ka_tcg_ops = {
    .guest_default_memory_order = 0,
    .mttcg_supported = true,

    .initialize = or1ka_translate_init,
    .translate_code = or1ka_translate_code,
    .get_tb_cpu_state = or1ka_get_tb_cpu_state,
    .synchronize_from_tb = or1ka_cpu_synchronize_from_tb,
    .restore_state_to_opc = or1ka_restore_state_to_opc,
    .mmu_index = or1ka_cpu_mmu_index,
#ifndef CONFIG_USER_ONLY
    .tlb_fill = or1ka_cpu_tlb_fill,
    .pointer_wrap = cpu_pointer_wrap_uint32,
    .cpu_exec_interrupt = or1ka_cpu_exec_interrupt,
    .cpu_exec_reset = cpu_reset,
    .do_interrupt = or1ka_cpu_do_interrupt,
    .do_unaligned_access = or1ka_cpu_do_unaligned_access,
#endif
};


static const Property or1ka_cpu_properties[] = {
    DEFINE_PROP_UINT32("clock-hz", OR1KACPU, env.clock_hz, 0),
};

static void or1ka_cpu_class_init(ObjectClass *oc, const void *data)
{
    OR1KACPUClass *klass = OR1KA_CPU_CLASS(oc);
    CPUClass *cc = CPU_CLASS(klass);
    DeviceClass *dc = DEVICE_CLASS(oc);
    ResettableClass *rc = RESETTABLE_CLASS(oc);

    device_class_set_parent_realize(dc, or1ka_cpu_realizefn, &klass->parent_realize);
    resettable_class_set_parent_phases(rc, NULL, or1ka_cpu_reset_hold, NULL, &klass->parent_phases);
    device_class_set_props(dc, or1ka_cpu_properties);

    cc->class_by_name = or1ka_cpu_class_by_name;
    cc->dump_state = or1ka_cpu_dump_state;
    cc->set_pc = or1ka_cpu_set_pc;
    cc->get_pc = or1ka_cpu_get_pc;
    cc->gdb_read_register = or1ka_cpu_gdb_read_register;
    cc->gdb_write_register = or1ka_cpu_gdb_write_register;
    cc->gdb_arch_name = or1ka_cpu_gdb_arch_name;
    cc->gdb_core_xml_file = "or1ka-core.xml";
#ifndef CONFIG_USER_ONLY
    cc->sysemu_ops = &or1ka_sysemu_ops;
#endif
    cc->tcg_ops = &or1ka_tcg_ops;
}

static const TypeInfo or1ka_cpu_types[] = {
    {
        .name = TYPE_OR1KA_CPU,
        .parent = TYPE_CPU,
        .instance_size = sizeof(OR1KACPU),
        .instance_align = __alignof(OR1KACPU),
        .abstract = true,
        .class_size = sizeof(OR1KACPUClass),
        .class_init = or1ka_cpu_class_init,
    },
    {
        .name = OR1KA_CPU_TYPE_NAME("any"),
        .parent = TYPE_OR1KA_CPU,
    },
};

DEFINE_TYPES(or1ka_cpu_types)

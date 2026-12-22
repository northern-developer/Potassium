/*
 * The CPU's state for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#ifndef OR1KA_CPU_H
#define OR1KA_CPU_H

#include "cpu-qom.h"
#include "exec/cpu-common.h"
#include "exec/cpu-interrupt.h"

/* The exceptions, the system file's, by number. */
enum {
    OR1KA_EXCP_BUS_ERROR,
    OR1KA_EXCP_DATA_PAGE_FAULT,
    OR1KA_EXCP_INSN_PAGE_FAULT,
    OR1KA_EXCP_TICK,
    OR1KA_EXCP_ALIGNMENT,
    OR1KA_EXCP_ILLEGAL,
    OR1KA_EXCP_INTERRUPT,
    OR1KA_EXCP_DTLB_MISS,
    OR1KA_EXCP_ITLB_MISS,
    OR1KA_EXCP_RANGE,
    OR1KA_EXCP_SYSCALL,
    OR1KA_EXCP_FPE,
    OR1KA_EXCP_BREAKPOINT,
    OR1KA_EXCP_COUNT,
};

/* A word that doesn't decode raises illegal. */
#define OR1KA_EXCP_DECODE OR1KA_EXCP_ILLEGAL

typedef struct CPUArchState {
    uint32_t gpr[32];  /* the general registers */
    uint32_t pc;        /* the next instruction's address */
    uint32_t jmp_pc;    /* where a jump goes once its delay slot is done */
    uint32_t delay;     /* instructions until then; 0 for none */
    uint32_t flag_CY;  /* SR's CY, 0 or 1 */
    uint32_t flag_F;  /* SR's F, 0 or 1 */
    uint32_t flag_OV;  /* SR's OV, 0 or 1 */
    uint32_t reg_EPCR;  /* EPCR */
    uint32_t reg_ESR;  /* ESR */
    uint32_t reg_SR;  /* SR, its flags apart */
    uint32_t reg_CPUCFGR;  /* CPUCFGR */
    uint32_t reg_EEAR;  /* EEAR */
    uint32_t reg_NPC;  /* NPC */
    uint32_t reg_PICMR;  /* PICMR */
    uint32_t reg_PICSR;  /* PICSR */
    uint32_t reg_PPC;  /* PPC */
    uint32_t reg_TTCR;  /* TTCR */
    uint32_t reg_TTMR;  /* TTMR */
    uint32_t reg_UPR;  /* UPR */
    uint32_t reg_VR;  /* VR */
    uint32_t fault;     /* a data exception's address */
    uint32_t irq_taken;   /* the exception being taken is an interrupt */
    uint32_t irq_number;  /* and the number it saves */
    int64_t timer_base;    /* when the timer's count was 0 */
    uint32_t timer_count;  /* its count while it isn't counting */
    uint32_t timer_counting;

    /* Fields up to here are cleared by a reset. */
    struct {} end_reset_fields;
    QEMUTimer *timer;      /* the timer's next match */
    uint32_t clock_hz;     /* its clock: the board's */
} CPUOR1KAState;

struct OR1KACPUClass {
    CPUClass parent_class;

    DeviceRealize parent_realize;
    ResettablePhases parent_phases;
};

struct ArchCPU {
    CPUState parent_obj;

    CPUArchState env;
};

void or1ka_translate_init(void);
void or1ka_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc, void *host_pc);

#define CPU_RESOLVING_TYPE TYPE_OR1KA_CPU

void or1ka_update_irq(CPUArchState *env);
uint32_t or1ka_timer_count(const CPUArchState *env);
void or1ka_timer_set_count(CPUArchState *env, uint32_t value);
void or1ka_timer_control(CPUArchState *env, uint32_t old);

static inline uint32_t or1ka_get_SR(const CPUArchState *env)
{
    return env->reg_SR
        | (env->flag_CY << 10)
        | (env->flag_F << 9)
        | (env->flag_OV << 11);
}

static inline void or1ka_set_SR(CPUArchState *env, uint32_t value)
{
    env->flag_CY = (value >> 10) & 1;
    env->flag_F = (value >> 9) & 1;
    env->flag_OV = (value >> 11) & 1;
    env->reg_SR = value & 0xfffff1ff;
}

static inline void or1ka_put_EPCR(CPUArchState *env, uint32_t value)
{
    env->reg_EPCR = value;
}

static inline void or1ka_put_ESR(CPUArchState *env, uint32_t value)
{
    env->reg_ESR = value;
}

static inline void or1ka_put_SR(CPUArchState *env, uint32_t value)
{
    value = (value & ~0x8000u) | 0x8000u;
    or1ka_set_SR(env, value);
}

static inline void or1ka_put_CPUCFGR(CPUArchState *env, uint32_t value)
{
    /* read-only: a write leaves it unchanged */
}

static inline void or1ka_put_EEAR(CPUArchState *env, uint32_t value)
{
    env->reg_EEAR = value;
}

static inline void or1ka_put_NPC(CPUArchState *env, uint32_t value)
{
    env->reg_NPC = value;
}

static inline void or1ka_put_PICMR(CPUArchState *env, uint32_t value)
{
    env->reg_PICMR = value;
}

static inline void or1ka_put_PICSR(CPUArchState *env, uint32_t value)
{
    /* levelStatus: its bits are its lines' levels; a write changes nothing */
}

static inline void or1ka_put_PPC(CPUArchState *env, uint32_t value)
{
    /* read-only: a write leaves it unchanged */
}

static inline void or1ka_put_TTCR(CPUArchState *env, uint32_t value)
{
    or1ka_timer_set_count(env, value);
}

static inline void or1ka_put_TTMR(CPUArchState *env, uint32_t value)
{
    uint32_t old = env->reg_TTMR;

    value = (value & ~0x10000000u) | (old & value & 0x10000000u); /* a 0 clears TTMR.IP, a 1 keeps it */
    env->reg_TTMR = value;
    or1ka_timer_control(env, old);
    or1ka_update_irq(env);
}

static inline void or1ka_put_UPR(CPUArchState *env, uint32_t value)
{
    /* read-only: a write leaves it unchanged */
}

static inline void or1ka_put_VR(CPUArchState *env, uint32_t value)
{
    /* read-only: a write leaves it unchanged */
}

/* The privilege mode: SR.SM. */
static inline uint32_t or1ka_mode(const CPUArchState *env)
{
    return ((or1ka_get_SR(env) >> 0) & 0x1);
}

#endif

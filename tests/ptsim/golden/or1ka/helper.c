/*
 * The translator's helpers for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "qemu/osdep.h"
#include "qemu/log.h"
#include "cpu.h"
#include "accel/tcg/cpu-loop.h"
#include "exec/helper-proto.h"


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

/* The spr space's registers, by address. */
uint32_t HELPER(spr_read)(CPUArchState *env, uint32_t address)
{
    switch (address) {
    case 0x0: /* VR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_VR;
    case 0x1: /* UPR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_UPR;
    case 0x2: /* CPUCFGR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_CPUCFGR;
    case 0x10: /* NPC */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_NPC;
    case 0x11: /* SR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return or1ka_get_SR(env);
    case 0x12: /* PPC */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_PPC;
    case 0x20: /* EPCR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_EPCR;
    case 0x30: /* EEAR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_EEAR;
    case 0x40: /* ESR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_ESR;
    case 0x4800: /* PICMR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_PICMR;
    case 0x4802: /* PICSR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_PICSR;
    case 0x5000: /* TTMR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return env->reg_TTMR;
    case 0x5001: /* TTCR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        return or1ka_timer_count(env);
    default:
        return 0;
    }
}

void HELPER(spr_write)(CPUArchState *env, uint32_t address, uint32_t value)
{
    switch (address) {
    case 0x0: /* VR */
        or1ka_put_VR(env, value);
        break;
    case 0x1: /* UPR */
        or1ka_put_UPR(env, value);
        break;
    case 0x2: /* CPUCFGR */
        or1ka_put_CPUCFGR(env, value);
        break;
    case 0x10: /* NPC */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_NPC(env, value);
        env->pc = value; /* jump */
        env->delay = 0;
        cpu_loop_exit(env_cpu(env));
    case 0x11: /* SR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_SR(env, value);
        break;
    case 0x12: /* PPC */
        or1ka_put_PPC(env, value);
        break;
    case 0x20: /* EPCR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_EPCR(env, value);
        break;
    case 0x30: /* EEAR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_EEAR(env, value);
        break;
    case 0x40: /* ESR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_ESR(env, value);
        break;
    case 0x4800: /* PICMR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_PICMR(env, value);
        break;
    case 0x4802: /* PICSR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_PICSR(env, value);
        break;
    case 0x5000: /* TTMR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_TTMR(env, value);
        break;
    case 0x5001: /* TTCR */
        if (or1ka_mode(env) < 1) {
            raise_at(env, OR1KA_EXCP_ILLEGAL, GETPC());
        }
        or1ka_put_TTCR(env, value);
        break;
    default:
        break;
    }
}

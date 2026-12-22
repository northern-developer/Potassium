/*
 * The translator for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "qemu/osdep.h"
#include "cpu.h"
#include "tcg/tcg-op.h"
#include "exec/translator.h"
#include "exec/translation-block.h"
#include "exec/target_page.h"
#include "exec/helper-proto.h"
#include "exec/helper-gen.h"

#define HELPER_H "helper.h"
#include "exec/helper-info.c.inc"
#undef HELPER_H

#define DISAS_JUMP DISAS_TARGET_0   /* leave through jmp_pc */
#define DISAS_UPDATE DISAS_TARGET_1 /* leave after this instruction: the state changed */

typedef struct DisasContext {
    DisasContextBase base;
    uint32_t pc;    /* this instruction's address */
    int delay;      /* instructions until jmp_pc is taken; 0 for none */
    int mem_idx;
} DisasContext;

static int ex_shift_2(DisasContext *ctx, int value)
{
    return value << 2;
}

#include "decode-insns.c.inc"

static TCGv_i32 cpu_pc;
static TCGv_i32 cpu_jmp_pc;
static TCGv_i32 cpu_delay;
static TCGv_i32 cpu_gpr[32];
static TCGv_i32 cpu_flag_CY;
static TCGv_i32 cpu_flag_F;
static TCGv_i32 cpu_flag_OV;
static TCGv_i32 cpu_reg_EPCR;
static TCGv_i32 cpu_reg_ESR;
static TCGv_i32 cpu_reg_SR;

void or1ka_translate_init(void)
{
    static const char * const names[32] = {
        "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
        "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
        "r16", "r17", "r18", "r19", "r20", "r21", "r22", "r23",
        "r24", "r25", "r26", "r27", "r28", "r29", "r30", "r31",
    };

    cpu_pc = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, pc), "pc");
    cpu_jmp_pc = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, jmp_pc), "jmp_pc");
    cpu_delay = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, delay), "delay");
    cpu_flag_CY = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, flag_CY), "CY");
    cpu_flag_F = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, flag_F), "F");
    cpu_flag_OV = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, flag_OV), "OV");
    cpu_reg_EPCR = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, reg_EPCR), "EPCR");
    cpu_reg_ESR = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, reg_ESR), "ESR");
    cpu_reg_SR = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, reg_SR), "SR");
    for (int i = 0; i < 32; i++) {
        cpu_gpr[i] = tcg_global_mem_new_i32(tcg_env, offsetof(CPUArchState, gpr[i]), names[i]);
    }
}

/* A general register's value; one that reads as a constant gives it. */
static inline TCGv_i32 gpr(int n)
{
    if (n == 0) {
        return tcg_constant_i32(0x0);
    }
    return cpu_gpr[n];
}

/* A write to a general register; one that reads as a constant keeps it. */
static inline void gen_set_gpr(int n, TCGv_i32 value)
{
    if (n == 0) {
        return;
    }
    tcg_gen_mov_i32(cpu_gpr[n], value);
}

static inline void gen_set_EPCR(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_EPCR, value);
}

static inline void gen_set_ESR(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_ESR, value);
}

/* SR: its flags are kept apart, each 0 or 1. */
static inline void gen_get_SR(TCGv_i32 out)
{
    tcg_gen_mov_i32(out, cpu_reg_SR);
    tcg_gen_deposit_i32(out, out, cpu_flag_CY, 10, 1);
    tcg_gen_deposit_i32(out, out, cpu_flag_F, 9, 1);
    tcg_gen_deposit_i32(out, out, cpu_flag_OV, 11, 1);
}

static inline void gen_set_SR(TCGv_i32 value)
{
    TCGv_i32 put = tcg_temp_new_i32();

    tcg_gen_andi_i32(put, value, 0xffff7fff);
    tcg_gen_ori_i32(put, put, 0x8000);
    value = put;
    tcg_gen_extract_i32(cpu_flag_CY, value, 10, 1);
    tcg_gen_extract_i32(cpu_flag_F, value, 9, 1);
    tcg_gen_extract_i32(cpu_flag_OV, value, 11, 1);
    tcg_gen_andi_i32(cpu_reg_SR, value, 0xfffff1ff);
}

/* An exception, raised with the state before the instruction. */
static inline void gen_raise(DisasContext *ctx, int exception)
{
    tcg_gen_movi_i32(cpu_pc, ctx->pc);
    tcg_gen_movi_i32(cpu_delay, ctx->delay);
    gen_helper_raise(tcg_env, tcg_constant_i32(exception));
}

static bool trans_l_add(DisasContext *ctx, arg_l_add *a)
{
    /* L.ADD: set(rD, add(rA, rB)); set(CY, uaddo(rA, rB)); set(OV, saddo(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), gpr(a->rB));
    TCGv_i32 t1 = tcg_temp_new_i32();
    TCGv_i32 t2 = tcg_temp_new_i32();
    tcg_gen_add_i32(t2, gpr(a->rA), gpr(a->rB));
    tcg_gen_setcond_i32(TCG_COND_LTU, t1, t2, gpr(a->rA));
    TCGv_i32 t3 = tcg_temp_new_i32();
    TCGv_i32 t4 = tcg_temp_new_i32();
    TCGv_i32 t5 = tcg_temp_new_i32();
    TCGv_i32 t6 = tcg_temp_new_i32();
    tcg_gen_add_i32(t4, gpr(a->rA), gpr(a->rB));
    tcg_gen_xor_i32(t5, t4, gpr(a->rA));
    tcg_gen_xor_i32(t6, gpr(a->rA), gpr(a->rB));
    tcg_gen_andc_i32(t5, t5, t6);
    tcg_gen_shri_i32(t3, t5, 31);
    gen_set_gpr(a->rD, t0);
    tcg_gen_mov_i32(cpu_flag_CY, t1);
    tcg_gen_mov_i32(cpu_flag_OV, t3);
    return true;
}

static bool trans_l_addc(DisasContext *ctx, arg_l_addc *a)
{
    /* L.ADDC: set(rD, add(add(rA, rB), CY)); set(CY, uaddo_carry(rA, rB, CY)); set(OV, saddo_carry(rA, rB, CY)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), gpr(a->rB));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_add_i32(t1, t0, cpu_flag_CY);
    TCGv_i32 t2 = tcg_temp_new_i32();
    TCGv_i32 t3 = tcg_temp_new_i32();
    tcg_gen_add2_i32(t3, t2, gpr(a->rA), tcg_constant_i32(0), gpr(a->rB), tcg_constant_i32(0));
    tcg_gen_add2_i32(t3, t2, t3, t2, cpu_flag_CY, tcg_constant_i32(0));
    tcg_gen_andi_i32(t2, t2, 1);
    TCGv_i32 t4 = tcg_temp_new_i32();
    TCGv_i32 t5 = tcg_temp_new_i32();
    TCGv_i32 t6 = tcg_temp_new_i32();
    TCGv_i32 t7 = tcg_temp_new_i32();
    tcg_gen_add_i32(t5, gpr(a->rA), gpr(a->rB));
    tcg_gen_add_i32(t5, t5, cpu_flag_CY);
    tcg_gen_xor_i32(t6, t5, gpr(a->rA));
    tcg_gen_xor_i32(t7, gpr(a->rA), gpr(a->rB));
    tcg_gen_andc_i32(t6, t6, t7);
    tcg_gen_shri_i32(t4, t6, 31);
    gen_set_gpr(a->rD, t1);
    tcg_gen_mov_i32(cpu_flag_CY, t2);
    tcg_gen_mov_i32(cpu_flag_OV, t4);
    return true;
}

static bool trans_l_addi(DisasContext *ctx, arg_l_addi *a)
{
    /* L.ADDI: set(rD, add(rA, imm16)); set(CY, uaddo(rA, imm16)); set(OV, saddo(rA, imm16)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    TCGv_i32 t2 = tcg_temp_new_i32();
    tcg_gen_add_i32(t2, gpr(a->rA), tcg_constant_i32(a->imm16));
    tcg_gen_setcond_i32(TCG_COND_LTU, t1, t2, gpr(a->rA));
    TCGv_i32 t3 = tcg_temp_new_i32();
    TCGv_i32 t4 = tcg_temp_new_i32();
    TCGv_i32 t5 = tcg_temp_new_i32();
    TCGv_i32 t6 = tcg_temp_new_i32();
    tcg_gen_add_i32(t4, gpr(a->rA), tcg_constant_i32(a->imm16));
    tcg_gen_xor_i32(t5, t4, gpr(a->rA));
    tcg_gen_xor_i32(t6, gpr(a->rA), tcg_constant_i32(a->imm16));
    tcg_gen_andc_i32(t5, t5, t6);
    tcg_gen_shri_i32(t3, t5, 31);
    gen_set_gpr(a->rD, t0);
    tcg_gen_mov_i32(cpu_flag_CY, t1);
    tcg_gen_mov_i32(cpu_flag_OV, t3);
    return true;
}

static bool trans_l_addic(DisasContext *ctx, arg_l_addic *a)
{
    /* L.ADDIC: set(rD, add(add(rA, imm16), CY)); set(CY, uaddo_carry(rA, imm16, CY)); set(OV, saddo_carry(rA, imm16, CY)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_add_i32(t1, t0, cpu_flag_CY);
    TCGv_i32 t2 = tcg_temp_new_i32();
    TCGv_i32 t3 = tcg_temp_new_i32();
    tcg_gen_add2_i32(t3, t2, gpr(a->rA), tcg_constant_i32(0), tcg_constant_i32(a->imm16), tcg_constant_i32(0));
    tcg_gen_add2_i32(t3, t2, t3, t2, cpu_flag_CY, tcg_constant_i32(0));
    tcg_gen_andi_i32(t2, t2, 1);
    TCGv_i32 t4 = tcg_temp_new_i32();
    TCGv_i32 t5 = tcg_temp_new_i32();
    TCGv_i32 t6 = tcg_temp_new_i32();
    TCGv_i32 t7 = tcg_temp_new_i32();
    tcg_gen_add_i32(t5, gpr(a->rA), tcg_constant_i32(a->imm16));
    tcg_gen_add_i32(t5, t5, cpu_flag_CY);
    tcg_gen_xor_i32(t6, t5, gpr(a->rA));
    tcg_gen_xor_i32(t7, gpr(a->rA), tcg_constant_i32(a->imm16));
    tcg_gen_andc_i32(t6, t6, t7);
    tcg_gen_shri_i32(t4, t6, 31);
    gen_set_gpr(a->rD, t1);
    tcg_gen_mov_i32(cpu_flag_CY, t2);
    tcg_gen_mov_i32(cpu_flag_OV, t4);
    return true;
}

static bool trans_l_and(DisasContext *ctx, arg_l_and *a)
{
    /* L.AND: set(rD, and(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rA), gpr(a->rB));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_andi(DisasContext *ctx, arg_l_andi *a)
{
    /* L.ANDI: set(rD, and(rA, k16)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rA), tcg_constant_i32(a->k16));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_bf(DisasContext *ctx, arg_l_bf *a)
{
    /* L.BF: if(F, set(PC, n26)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, cpu_flag_F);
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGLabel *skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_mov_i32(t1, tcg_constant_i32(ctx->pc + a->n26));
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    {
        TCGLabel *skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t1);
        gen_set_label(skip1);
    }
    ctx->delay = 2;
    return true;
}

static bool trans_l_bnf(DisasContext *ctx, arg_l_bnf *a)
{
    /* L.BNF: if(zero(F), set(PC, n26)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcondi_i32(TCG_COND_EQ, t0, cpu_flag_F, 0);
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGLabel *skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_mov_i32(t1, tcg_constant_i32(ctx->pc + a->n26));
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    {
        TCGLabel *skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t1);
        gen_set_label(skip1);
    }
    ctx->delay = 2;
    return true;
}

static bool trans_l_j(DisasContext *ctx, arg_l_j *a)
{
    /* L.J: set(PC, n26) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, tcg_constant_i32(ctx->pc + a->n26));
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    tcg_gen_mov_i32(cpu_jmp_pc, t0);
    ctx->delay = 2;
    return true;
}

static bool trans_l_jal(DisasContext *ctx, arg_l_jal *a)
{
    /* L.JAL: set(R9, pc.next); set(PC, n26) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, tcg_constant_i32(ctx->pc + 8));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, tcg_constant_i32(ctx->pc + a->n26));
    gen_set_gpr(9, t0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    tcg_gen_mov_i32(cpu_jmp_pc, t1);
    ctx->delay = 2;
    return true;
}

static bool trans_l_jalr(DisasContext *ctx, arg_l_jalr *a)
{
    /* L.JALR: set(R9, pc.next); set(PC, rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, tcg_constant_i32(ctx->pc + 8));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, gpr(a->rB));
    gen_set_gpr(9, t0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    tcg_gen_mov_i32(cpu_jmp_pc, t1);
    ctx->delay = 2;
    return true;
}

static bool trans_l_jr(DisasContext *ctx, arg_l_jr *a)
{
    /* L.JR: set(PC, rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, gpr(a->rB));
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 8);
    tcg_gen_mov_i32(cpu_jmp_pc, t0);
    ctx->delay = 2;
    return true;
}

static bool trans_l_lbs(DisasContext *ctx, arg_l_lbs *a)
{
    /* L.LBS: set(rD, load.s8(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_SB);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_lbz(DisasContext *ctx, arg_l_lbz *a)
{
    /* L.LBZ: set(rD, load.u8(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UB);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_lhs(DisasContext *ctx, arg_l_lhs *a)
{
    /* L.LHS: set(rD, load.s16(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_SW | MO_ALIGN);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_lhz(DisasContext *ctx, arg_l_lhz *a)
{
    /* L.LHZ: set(rD, load.u16(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UW | MO_ALIGN);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_lws(DisasContext *ctx, arg_l_lws *a)
{
    /* L.LWS: set(rD, load.s32(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_SL | MO_ALIGN);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_lwz(DisasContext *ctx, arg_l_lwz *a)
{
    /* L.LWZ: set(rD, load.u32(add(rA, imm16))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_qemu_ld_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UL | MO_ALIGN);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_mfspr(DisasContext *ctx, arg_l_mfspr *a)
{
    /* L.MFSPR: set(rD, reg(spr, or(rA, k16_plain))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_or_i32(t0, gpr(a->rA), tcg_constant_i32(a->k16_plain));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xffff);
    TCGv_i32 t2 = tcg_temp_new_i32();
    gen_helper_spr_read(t2, tcg_env, t1);
    gen_set_gpr(a->rD, t2);
    return true;
}

static bool trans_l_movhi(DisasContext *ctx, arg_l_movhi *a)
{
    /* L.MOVHI: set(rD, shl(movhi_k, 16)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_shl_i32(t0, tcg_constant_i32(a->movhi_k), tcg_constant_i32(0x10));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_mtspr(DisasContext *ctx, arg_l_mtspr *a)
{
    /* L.MTSPR: set(reg(spr, or(rA, mtspr_k)), rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_or_i32(t0, gpr(a->rA), tcg_constant_i32(a->mtspr_k));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xffff);
    TCGv_i32 t2 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t2, gpr(a->rB));
    gen_helper_spr_write(tcg_env, t1, t2);
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    return true;
}

static bool trans_l_mul(DisasContext *ctx, arg_l_mul *a)
{
    /* L.MUL: set(rD, mul(rA, rB)); set(OV, smulo(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mul_i32(t0, gpr(a->rA), gpr(a->rB));
    TCGv_i32 t1 = tcg_temp_new_i32();
    TCGv_i32 t2 = tcg_temp_new_i32();
    TCGv_i32 t3 = tcg_temp_new_i32();
    tcg_gen_muls2_i32(t2, t3, gpr(a->rA), gpr(a->rB));
    tcg_gen_sari_i32(t2, t2, 31);
    tcg_gen_setcond_i32(TCG_COND_NE, t1, t3, t2);
    gen_set_gpr(a->rD, t0);
    tcg_gen_mov_i32(cpu_flag_OV, t1);
    return true;
}

static bool trans_l_nop(DisasContext *ctx, arg_l_nop *a)
{
    /* L.NOP:  */
    return true;
}

static bool trans_l_or(DisasContext *ctx, arg_l_or *a)
{
    /* L.OR: set(rD, or(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_or_i32(t0, gpr(a->rA), gpr(a->rB));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_ori(DisasContext *ctx, arg_l_ori *a)
{
    /* L.ORI: set(rD, or(rA, k16)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_or_i32(t0, gpr(a->rA), tcg_constant_i32(a->k16));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_rfe(DisasContext *ctx, arg_l_rfe *a)
{
    /* L.RFE: set(PC, EPCR); set(SR, ESR) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t0, cpu_reg_EPCR);
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, cpu_reg_ESR);
    gen_set_SR(t1);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    tcg_gen_mov_i32(cpu_jmp_pc, t0);
    ctx->delay = 1;
    return true;
}

static bool trans_l_sb(DisasContext *ctx, arg_l_sb *a)
{
    /* L.SB: store.8(add(rA, store_imm), rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->store_imm));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, gpr(a->rB));
    tcg_gen_qemu_st_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UB);
    return true;
}

static bool trans_l_sfeq(DisasContext *ctx, arg_l_sfeq *a)
{
    /* L.SFEQ: set(F, setcc(rA, rB, eq)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_EQ, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfges(DisasContext *ctx, arg_l_sfges *a)
{
    /* L.SFGES: set(F, setcc(rA, rB, ge)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GE, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfgeu(DisasContext *ctx, arg_l_sfgeu *a)
{
    /* L.SFGEU: set(F, setcc(rA, rB, uge)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GEU, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfgts(DisasContext *ctx, arg_l_sfgts *a)
{
    /* L.SFGTS: set(F, setcc(rA, rB, gt)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GT, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfgtu(DisasContext *ctx, arg_l_sfgtu *a)
{
    /* L.SFGTU: set(F, setcc(rA, rB, ugt)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GTU, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfles(DisasContext *ctx, arg_l_sfles *a)
{
    /* L.SFLES: set(F, setcc(rA, rB, le)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LE, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfleu(DisasContext *ctx, arg_l_sfleu *a)
{
    /* L.SFLEU: set(F, setcc(rA, rB, ule)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LEU, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sflts(DisasContext *ctx, arg_l_sflts *a)
{
    /* L.SFLTS: set(F, setcc(rA, rB, lt)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LT, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfltu(DisasContext *ctx, arg_l_sfltu *a)
{
    /* L.SFLTU: set(F, setcc(rA, rB, ult)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LTU, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sfne(DisasContext *ctx, arg_l_sfne *a)
{
    /* L.SFNE: set(F, setcc(rA, rB, ne)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t0, gpr(a->rA), gpr(a->rB));
    tcg_gen_mov_i32(cpu_flag_F, t0);
    return true;
}

static bool trans_l_sh(DisasContext *ctx, arg_l_sh *a)
{
    /* L.SH: store.16(add(rA, store_imm), rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->store_imm));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, gpr(a->rB));
    tcg_gen_qemu_st_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UW | MO_ALIGN);
    return true;
}

static bool trans_l_sll(DisasContext *ctx, arg_l_sll *a)
{
    /* L.SLL: set(rD, shl(rA, and(rB, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rB), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_shl_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_slli(DisasContext *ctx, arg_l_slli *a)
{
    /* L.SLLI: set(rD, shl(rA, and(shift_l, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, tcg_constant_i32(a->shift_l), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_shl_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_sra(DisasContext *ctx, arg_l_sra *a)
{
    /* L.SRA: set(rD, sra(rA, and(rB, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rB), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_sar_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_srai(DisasContext *ctx, arg_l_srai *a)
{
    /* L.SRAI: set(rD, sra(rA, and(shift_l, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, tcg_constant_i32(a->shift_l), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_sar_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_srl(DisasContext *ctx, arg_l_srl *a)
{
    /* L.SRL: set(rD, srl(rA, and(rB, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rB), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_shr_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_srli(DisasContext *ctx, arg_l_srli *a)
{
    /* L.SRLI: set(rD, srl(rA, and(shift_l, 31))) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_and_i32(t0, tcg_constant_i32(a->shift_l), tcg_constant_i32(0x1f));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_shr_i32(t1, gpr(a->rA), t0);
    gen_set_gpr(a->rD, t1);
    return true;
}

static bool trans_l_sub(DisasContext *ctx, arg_l_sub *a)
{
    /* L.SUB: set(rD, sub(rA, rB)); set(CY, usubo(rA, rB)); set(OV, ssubo(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_sub_i32(t0, gpr(a->rA), gpr(a->rB));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LTU, t1, gpr(a->rA), gpr(a->rB));
    TCGv_i32 t2 = tcg_temp_new_i32();
    TCGv_i32 t3 = tcg_temp_new_i32();
    TCGv_i32 t4 = tcg_temp_new_i32();
    TCGv_i32 t5 = tcg_temp_new_i32();
    tcg_gen_sub_i32(t3, gpr(a->rA), gpr(a->rB));
    tcg_gen_xor_i32(t4, gpr(a->rA), gpr(a->rB));
    tcg_gen_xor_i32(t5, gpr(a->rA), t3);
    tcg_gen_and_i32(t4, t4, t5);
    tcg_gen_shri_i32(t2, t4, 31);
    gen_set_gpr(a->rD, t0);
    tcg_gen_mov_i32(cpu_flag_CY, t1);
    tcg_gen_mov_i32(cpu_flag_OV, t2);
    return true;
}

static bool trans_l_sw(DisasContext *ctx, arg_l_sw *a)
{
    /* L.SW: store.32(add(rA, store_imm), rB) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rA), tcg_constant_i32(a->store_imm));
    TCGv_i32 t1 = tcg_temp_new_i32();
    tcg_gen_mov_i32(t1, gpr(a->rB));
    tcg_gen_qemu_st_i32(t1, t0, ctx->mem_idx, MO_BE | MO_UL | MO_ALIGN);
    return true;
}

static bool trans_l_sys(DisasContext *ctx, arg_l_sys *a)
{
    /* L.SYS: trap(syscall, k16_plain) */
    gen_raise(ctx, OR1KA_EXCP_SYSCALL);
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static bool trans_l_trap(DisasContext *ctx, arg_l_trap *a)
{
    /* L.TRAP: trap(breakpoint, k16_plain) */
    gen_raise(ctx, OR1KA_EXCP_BREAKPOINT);
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static bool trans_l_xor(DisasContext *ctx, arg_l_xor *a)
{
    /* L.XOR: set(rD, xor(rA, rB)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_xor_i32(t0, gpr(a->rA), gpr(a->rB));
    gen_set_gpr(a->rD, t0);
    return true;
}

static bool trans_l_xori(DisasContext *ctx, arg_l_xori *a)
{
    /* L.XORI: set(rD, xor(rA, imm16)) */
    TCGv_i32 t0 = tcg_temp_new_i32();
    tcg_gen_xor_i32(t0, gpr(a->rA), tcg_constant_i32(a->imm16));
    gen_set_gpr(a->rD, t0);
    return true;
}

static void or1ka_tr_init_disas_context(DisasContextBase *base, CPUState *cs)
{
    DisasContext *ctx = container_of(base, DisasContext, base);
    int bound = -(base->pc_first | TARGET_PAGE_MASK) / 4;

    ctx->mem_idx = 0;
    ctx->delay = base->tb->flags;
    base->max_insns = MIN(base->max_insns, bound);
}

static void or1ka_tr_tb_start(DisasContextBase *base, CPUState *cs)
{
}

static void or1ka_tr_insn_start(DisasContextBase *base, CPUState *cs)
{
    DisasContext *ctx = container_of(base, DisasContext, base);

    tcg_gen_insn_start(base->pc_next, ctx->delay, 0);
}

static void or1ka_tr_translate_insn(DisasContextBase *base, CPUState *cs)
{
    DisasContext *ctx = container_of(base, DisasContext, base);
    uint32_t insn;

    ctx->pc = base->pc_next;
    insn = translator_ldl_end(cpu_env(cs), base, ctx->pc, MO_BE);
    if (!decode(ctx, insn)) {
        gen_raise(ctx, OR1KA_EXCP_DECODE);
        base->is_jmp = DISAS_NORETURN;
    }
    base->pc_next += 4;
    if (ctx->delay > 0 && --ctx->delay == 0 && base->is_jmp != DISAS_NORETURN) {
        base->is_jmp = DISAS_JUMP;
    }
}

static void or1ka_tr_tb_stop(DisasContextBase *base, CPUState *cs)
{
    DisasContext *ctx = container_of(base, DisasContext, base);

    if (base->is_jmp == DISAS_NORETURN) {
        return;
    }
    tcg_gen_st_i32(tcg_constant_i32(base->pc_next - 4), tcg_env, offsetof(CPUArchState, reg_PPC)); /* previousPc */
    switch (base->is_jmp) {
    case DISAS_JUMP:
        tcg_gen_mov_i32(cpu_pc, cpu_jmp_pc);
        break;
    default:
        tcg_gen_movi_i32(cpu_pc, base->pc_next);
        break;
    }
    tcg_gen_movi_i32(cpu_delay, ctx->delay);
    if (base->is_jmp == DISAS_UPDATE) {
        tcg_gen_exit_tb(NULL, 0); /* the state changed: an interrupt may now be taken */
        return;
    }
    tcg_gen_lookup_and_goto_ptr();
}

static const TranslatorOps or1ka_tr_ops = {
    .init_disas_context = or1ka_tr_init_disas_context,
    .tb_start = or1ka_tr_tb_start,
    .insn_start = or1ka_tr_insn_start,
    .translate_insn = or1ka_tr_translate_insn,
    .tb_stop = or1ka_tr_tb_stop,
};

void or1ka_translate_code(CPUState *cs, TranslationBlock *tb, int *max_insns, vaddr pc,
    void *host_pc)
{
    DisasContext ctx;

    translator_loop(cs, tb, max_insns, pc, host_pc, &or1ka_tr_ops, &ctx.base, TCG_TYPE_VA);
}

/*
 * The translator for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "bit_helper.h"
#include "cpu.h"
#include "tcg-op.h"
#include "tb-helper.h"

static int ex_shift_1(DisasContext *ctx, int value)
{
    return value << 1;
}

#include "decode-insns.c.inc"

static TCGv_i32 cpu_pc;
static TCGv_i32 cpu_jmp_pc;
static TCGv_i32 cpu_delay;
static TCGv_i32 cpu_gpr[32];
static TCGv_i32 cpu_reg_mepc;
static TCGv_i32 cpu_reg_mstatus;
static TCGv_i32 cpu_reg_priv;
static TCGv_i32 cpu_reg_sepc;

void translate_init(void)
{
    static const char * const names[32] = {
        "r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7",
        "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
        "r16", "r17", "r18", "r19", "r20", "r21", "r22", "r23",
        "r24", "r25", "r26", "r27", "r28", "r29", "r30", "r31",
    };

    cpu_pc = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, pc), "pc");
    cpu_jmp_pc = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, jmp_pc), "jmp_pc");
    cpu_delay = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, delay), "delay");
    cpu_reg_mepc = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, reg_mepc), "mepc");
    cpu_reg_mstatus = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, reg_mstatus), "mstatus");
    cpu_reg_priv = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, reg_priv), "priv");
    cpu_reg_sepc = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, reg_sepc), "sepc");
    for (int i = 0; i < 32; i++) {
        cpu_gpr[i] = tcg_global_mem_new_i32(TCG_AREG0, offsetof(CPUArchState, gpr[i]), names[i]);
    }
}

static TCGv_i32 gpr_constant_0;

static inline void gen_gpr_constants_new(void)
{
    gpr_constant_0 = tcg_const_local_i32(0x0);
}

static inline void gen_gpr_constants_free(void)
{
    tcg_temp_free_i32(gpr_constant_0);
}

/* A general register's value; one that reads as a constant gives it. */
static inline TCGv_i32 gpr(int n)
{
    if (n == 0) {
        return gpr_constant_0;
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

static inline void gen_set_mepc(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_mepc, value);
}

static inline void gen_set_mstatus(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_mstatus, value);
}

static inline void gen_set_priv(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_priv, value);
}

static inline void gen_set_sepc(TCGv_i32 value)
{
    tcg_gen_mov_i32(cpu_reg_sepc, value);
}

/* An exception, raised with the state before the instruction. */
static inline void gen_raise(DisasContext *ctx, int exception)
{
    TCGv_i32 number = tcg_const_local_i32(exception);

    tcg_gen_movi_i32(cpu_pc, ctx->pc);
    tcg_gen_movi_i32(cpu_delay, ctx->delay);
    gen_helper_raise(cpu_env, number);
    tcg_temp_free_i32(number);
}

static bool trans_add(DisasContext *ctx, arg_add *a)
{
    /* ADD: set(rd, add(rs1, rs2)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_addi(DisasContext *ctx, arg_addi *a)
{
    /* ADDI: set(rd, add(rs1, i_imm)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_and(DisasContext *ctx, arg_and *a)
{
    /* AND: set(rd, and(rs1, rs2)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_andi(DisasContext *ctx, arg_andi *a)
{
    /* ANDI: set(rd, and(rs1, i_imm)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_auipc(DisasContext *ctx, arg_auipc *a)
{
    /* AUIPC: set(rd, add(PC, shl(u_imm, 12))) */
    TCGv_i32 t0 = tcg_const_local_i32(ctx->pc);
    TCGv_i32 t1 = tcg_const_local_i32(a->u_imm);
    TCGv_i32 t2 = tcg_const_local_i32(0xc);
    TCGv_i32 t3 = tcg_temp_local_new_i32();
    tcg_gen_shl_i32(t3, t1, t2);
    TCGv_i32 t4 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t4, t0, t3);
    gen_set_gpr(a->rd, t4);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    return true;
}

static bool trans_beq(DisasContext *ctx, arg_beq *a)
{
    /* BEQ: if(setcc(rs1, rs2, eq), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_EQ, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_bge(DisasContext *ctx, arg_bge *a)
{
    /* BGE: if(setcc(rs1, rs2, ge), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GE, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_bgeu(DisasContext *ctx, arg_bgeu *a)
{
    /* BGEU: if(setcc(rs1, rs2, uge), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_GEU, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_blt(DisasContext *ctx, arg_blt *a)
{
    /* BLT: if(setcc(rs1, rs2, lt), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LT, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_bltu(DisasContext *ctx, arg_bltu *a)
{
    /* BLTU: if(setcc(rs1, rs2, ult), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LTU, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_bne(DisasContext *ctx, arg_bne *a)
{
    /* BNE: if(setcc(rs1, rs2, ne), set(PC, b_off)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t0, gpr(a->rs1), gpr(a->rs2));
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t1, 0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t2, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip0);
    tcg_gen_movi_i32(t1, ctx->pc + a->b_off);
    tcg_gen_mov_i32(t2, t1);
    gen_set_label(skip0);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t0, 0, skip1);
        tcg_gen_mov_i32(cpu_jmp_pc, t2);
        gen_set_label(skip1);
    }
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_csrrc(DisasContext *ctx, arg_csrrc *a)
{
    /* CSRRC: set(rd, reg(csr, csr)); if(setcc(number(rs1), 0, ne), set(reg(csr, csr), andn(reg(csr, csr), rs1))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->csr);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xfff);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t2, cpu_env, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->rs1);
    TCGv_i32 t4 = tcg_const_local_i32(0x0);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t5, t3, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t6, 0);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t7, 0);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t8, 0);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t9, 0);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t10, 0);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t11, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip0);
    tcg_gen_movi_i32(t6, a->csr);
    tcg_gen_andi_i32(t7, t6, 0xfff);
    tcg_gen_movi_i32(t8, a->csr);
    tcg_gen_andi_i32(t9, t8, 0xfff);
    gen_helper_csr_read(t10, cpu_env, t9);
    tcg_gen_andc_i32(t11, t10, gpr(a->rs1));
    gen_set_label(skip0);
    gen_set_gpr(a->rd, t2);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip1);
        gen_helper_csr_write(cpu_env, t7, t11);
        gen_set_label(skip1);
    }
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    return true;
}

static bool trans_csrrci(DisasContext *ctx, arg_csrrci *a)
{
    /* CSRRCI: set(rd, reg(csr, csr)); if(setcc(zimm, 0, ne), set(reg(csr, csr), andn(reg(csr, csr), zimm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->csr);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xfff);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t2, cpu_env, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->zimm);
    TCGv_i32 t4 = tcg_const_local_i32(0x0);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t5, t3, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t6, 0);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t7, 0);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t8, 0);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t9, 0);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t10, 0);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t11, 0);
    TCGv_i32 t12 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t12, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip0);
    tcg_gen_movi_i32(t6, a->csr);
    tcg_gen_andi_i32(t7, t6, 0xfff);
    tcg_gen_movi_i32(t8, a->csr);
    tcg_gen_andi_i32(t9, t8, 0xfff);
    gen_helper_csr_read(t10, cpu_env, t9);
    tcg_gen_movi_i32(t11, a->zimm);
    tcg_gen_andc_i32(t12, t10, t11);
    gen_set_label(skip0);
    gen_set_gpr(a->rd, t2);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip1);
        gen_helper_csr_write(cpu_env, t7, t12);
        gen_set_label(skip1);
    }
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    tcg_temp_free_i32(t12);
    return true;
}

static bool trans_csrrs(DisasContext *ctx, arg_csrrs *a)
{
    /* CSRRS: set(rd, reg(csr, csr)); if(setcc(number(rs1), 0, ne), set(reg(csr, csr), or(reg(csr, csr), rs1))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->csr);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xfff);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t2, cpu_env, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->rs1);
    TCGv_i32 t4 = tcg_const_local_i32(0x0);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t5, t3, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t6, 0);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t7, 0);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t8, 0);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t9, 0);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t10, 0);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t11, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip0);
    tcg_gen_movi_i32(t6, a->csr);
    tcg_gen_andi_i32(t7, t6, 0xfff);
    tcg_gen_movi_i32(t8, a->csr);
    tcg_gen_andi_i32(t9, t8, 0xfff);
    gen_helper_csr_read(t10, cpu_env, t9);
    tcg_gen_or_i32(t11, t10, gpr(a->rs1));
    gen_set_label(skip0);
    gen_set_gpr(a->rd, t2);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip1);
        gen_helper_csr_write(cpu_env, t7, t11);
        gen_set_label(skip1);
    }
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    return true;
}

static bool trans_csrrsi(DisasContext *ctx, arg_csrrsi *a)
{
    /* CSRRSI: set(rd, reg(csr, csr)); if(setcc(zimm, 0, ne), set(reg(csr, csr), or(reg(csr, csr), zimm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->csr);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t1, t0, 0xfff);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t2, cpu_env, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->zimm);
    TCGv_i32 t4 = tcg_const_local_i32(0x0);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t5, t3, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t6, 0);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t7, 0);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t8, 0);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t9, 0);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t10, 0);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t11, 0);
    TCGv_i32 t12 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t12, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip0);
    tcg_gen_movi_i32(t6, a->csr);
    tcg_gen_andi_i32(t7, t6, 0xfff);
    tcg_gen_movi_i32(t8, a->csr);
    tcg_gen_andi_i32(t9, t8, 0xfff);
    gen_helper_csr_read(t10, cpu_env, t9);
    tcg_gen_movi_i32(t11, a->zimm);
    tcg_gen_or_i32(t12, t10, t11);
    gen_set_label(skip0);
    gen_set_gpr(a->rd, t2);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip1);
        gen_helper_csr_write(cpu_env, t7, t12);
        gen_set_label(skip1);
    }
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    tcg_temp_free_i32(t12);
    return true;
}

static bool trans_csrrw(DisasContext *ctx, arg_csrrw *a)
{
    /* CSRRW: set(rd, select(setcc(number(rd), 0, ne), reg(csr, csr), rd)); set(reg(csr, csr), rs1) */
    TCGv_i32 t0 = tcg_const_local_i32(a->rd);
    TCGv_i32 t1 = tcg_const_local_i32(0x0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t2, t0, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->csr);
    TCGv_i32 t4 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t4, t3, 0xfff);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t5, cpu_env, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    TCGv_i32 t7 = tcg_const_local_i32(0);
    tcg_gen_movcond_i32(TCG_COND_NE, t6, t2, t7, t5, gpr(a->rd));
    TCGv_i32 t8 = tcg_const_local_i32(a->csr);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t9, t8, 0xfff);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t10, gpr(a->rs1));
    gen_set_gpr(a->rd, t6);
    gen_helper_csr_write(cpu_env, t9, t10);
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    return true;
}

static bool trans_csrrwi(DisasContext *ctx, arg_csrrwi *a)
{
    /* CSRRWI: set(rd, select(setcc(number(rd), 0, ne), reg(csr, csr), rd)); set(reg(csr, csr), zimm) */
    TCGv_i32 t0 = tcg_const_local_i32(a->rd);
    TCGv_i32 t1 = tcg_const_local_i32(0x0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t2, t0, t1);
    TCGv_i32 t3 = tcg_const_local_i32(a->csr);
    TCGv_i32 t4 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t4, t3, 0xfff);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    gen_helper_csr_read(t5, cpu_env, t4);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    TCGv_i32 t7 = tcg_const_local_i32(0);
    tcg_gen_movcond_i32(TCG_COND_NE, t6, t2, t7, t5, gpr(a->rd));
    TCGv_i32 t8 = tcg_const_local_i32(a->csr);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_andi_i32(t9, t8, 0xfff);
    TCGv_i32 t10 = tcg_const_local_i32(a->zimm);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t11, t10);
    gen_set_gpr(a->rd, t6);
    gen_helper_csr_write(cpu_env, t9, t11);
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    return true;
}

static bool trans_ebreak(DisasContext *ctx, arg_ebreak *a)
{
    /* EBREAK: trap(breakpoint) */
    gen_raise(ctx, RISCVA_EXCP_BREAKPOINT);
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static bool trans_ecall(DisasContext *ctx, arg_ecall *a)
{
    /* ECALL: trap(syscall) */
    gen_raise(ctx, RISCVA_EXCP_SYSCALL);
    ctx->base.is_jmp = DISAS_NORETURN;
    return true;
}

static bool trans_fence(DisasContext *ctx, arg_fence *a)
{
    /* FENCE: fence() */
    tcg_gen_mb(TCG_MO_ALL | TCG_BAR_SC);
    return true;
}

static bool trans_fence_i(DisasContext *ctx, arg_fence_i *a)
{
    /* FENCE.I: helper(fence_i) */
    /* helper(fence_i): the block ends, so what was written is translated afresh */
    if (ctx->base.is_jmp == DISAS_NEXT) {
        ctx->base.is_jmp = DISAS_UPDATE;
    }
    return true;
}

static bool trans_jal(DisasContext *ctx, arg_jal *a)
{
    /* JAL: set(rd, pc.next); set(PC, j_off) */
    TCGv_i32 t0 = tcg_const_local_i32(ctx->pc + 4);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t1, t0);
    TCGv_i32 t2 = tcg_const_local_i32(ctx->pc + a->j_off);
    TCGv_i32 t3 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t3, t2);
    gen_set_gpr(a->rd, t1);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    tcg_gen_mov_i32(cpu_jmp_pc, t3);
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    return true;
}

static bool trans_jalr(DisasContext *ctx, arg_jalr *a)
{
    /* JALR: set(rd, pc.next); set(PC, and(add(rs1, i_imm), -2)) */
    TCGv_i32 t0 = tcg_const_local_i32(ctx->pc + 4);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t1, t0);
    TCGv_i32 t2 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t3 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t3, gpr(a->rs1), t2);
    TCGv_i32 t4 = tcg_const_local_i32(0xfffffffe);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t5, t3, t4);
    gen_set_gpr(a->rd, t1);
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    tcg_gen_mov_i32(cpu_jmp_pc, t5);
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    return true;
}

static bool trans_lb(DisasContext *ctx, arg_lb *a)
{
    /* LB: set(rd, load.s8(add(rs1, i_imm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_qemu_ld_i32(t2, t1, ctx->mem_idx, MO_LE | MO_SB);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_lbu(DisasContext *ctx, arg_lbu *a)
{
    /* LBU: set(rd, load.u8(add(rs1, i_imm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_qemu_ld_i32(t2, t1, ctx->mem_idx, MO_LE | MO_UB);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_lh(DisasContext *ctx, arg_lh *a)
{
    /* LH: set(rd, load.s16(add(rs1, i_imm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_qemu_ld_i32(t2, t1, ctx->mem_idx, MO_LE | MO_SW);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_lhu(DisasContext *ctx, arg_lhu *a)
{
    /* LHU: set(rd, load.u16(add(rs1, i_imm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_qemu_ld_i32(t2, t1, ctx->mem_idx, MO_LE | MO_UW);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_lui(DisasContext *ctx, arg_lui *a)
{
    /* LUI: set(rd, shl(u_imm, 12)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->u_imm);
    TCGv_i32 t1 = tcg_const_local_i32(0xc);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_shl_i32(t2, t0, t1);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_lw(DisasContext *ctx, arg_lw *a)
{
    /* LW: set(rd, load.s32(add(rs1, i_imm))) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_qemu_ld_i32(t2, t1, ctx->mem_idx, MO_LE | MO_SL);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_mret(DisasContext *ctx, arg_mret *a)
{
    /* MRET: if(setcc(mstatus.MPP, 3, ne), set(mstatus.MPRV, 0)); set(PC, mepc); set(priv, mstatus.MPP); set(mstatus.MIE, mstatus.MPIE); set(mstatus.MPIE, 1); set(mstatus.MPP, 0) */
    TCGv_i32 t0 = tcg_const_local_i32(3);
    gen_helper_check_mode(cpu_env, t0);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t1, cpu_reg_mstatus);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t2, t1, 11, 2);
    TCGv_i32 t3 = tcg_const_local_i32(0x3);
    TCGv_i32 t4 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_NE, t4, t2, t3);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t5, 0);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_movi_i32(t6, 0);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t4, 0, skip0);
    tcg_gen_movi_i32(t5, 0x0);
    tcg_gen_mov_i32(t6, t5);
    gen_set_label(skip0);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t7, cpu_reg_mepc);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t8, cpu_reg_mstatus);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t9, t8, 11, 2);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t10, cpu_reg_mstatus);
    TCGv_i32 t11 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t11, t10, 7, 1);
    TCGv_i32 t12 = tcg_const_local_i32(0x1);
    TCGv_i32 t13 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t13, t12);
    TCGv_i32 t14 = tcg_const_local_i32(0x0);
    TCGv_i32 t15 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t15, t14);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t4, 0, skip1);
        {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t6, 17, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
        gen_set_label(skip1);
    }
    gen_set_priv(t9);
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t11, 3, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t13, 7, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t15, 11, 2);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    tcg_gen_mov_i32(cpu_jmp_pc, t7);
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    tcg_temp_free_i32(t12);
    tcg_temp_free_i32(t13);
    tcg_temp_free_i32(t14);
    tcg_temp_free_i32(t15);
    return true;
}

static bool trans_or(DisasContext *ctx, arg_or *a)
{
    /* OR: set(rd, or(rs1, rs2)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_or_i32(t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_ori(DisasContext *ctx, arg_ori *a)
{
    /* ORI: set(rd, or(rs1, i_imm)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_or_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_sb(DisasContext *ctx, arg_sb *a)
{
    /* SB: store.8(add(rs1, s_imm), rs2) */
    TCGv_i32 t0 = tcg_const_local_i32(a->s_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t2, gpr(a->rs2));
    tcg_gen_qemu_st_i32(t2, t1, ctx->mem_idx, MO_LE | MO_UB);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_sh(DisasContext *ctx, arg_sh *a)
{
    /* SH: store.16(add(rs1, s_imm), rs2) */
    TCGv_i32 t0 = tcg_const_local_i32(a->s_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t2, gpr(a->rs2));
    tcg_gen_qemu_st_i32(t2, t1, ctx->mem_idx, MO_LE | MO_UW);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_sll(DisasContext *ctx, arg_sll *a)
{
    /* SLL: set(rd, shl(rs1, and(rs2, 31))) */
    TCGv_i32 t0 = tcg_const_local_i32(0x1f);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t1, gpr(a->rs2), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_shl_i32(t2, gpr(a->rs1), t1);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_slli(DisasContext *ctx, arg_slli *a)
{
    /* SLLI: set(rd, shl(rs1, shamt)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->shamt);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_shl_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_slt(DisasContext *ctx, arg_slt *a)
{
    /* SLT: set(rd, setcc(rs1, rs2, lt)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LT, t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_slti(DisasContext *ctx, arg_slti *a)
{
    /* SLTI: set(rd, setcc(rs1, i_imm, lt)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LT, t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_sltiu(DisasContext *ctx, arg_sltiu *a)
{
    /* SLTIU: set(rd, setcc(rs1, i_imm, ult)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LTU, t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_sltu(DisasContext *ctx, arg_sltu *a)
{
    /* SLTU: set(rd, setcc(rs1, rs2, ult)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_LTU, t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_sra(DisasContext *ctx, arg_sra *a)
{
    /* SRA: set(rd, sra(rs1, and(rs2, 31))) */
    TCGv_i32 t0 = tcg_const_local_i32(0x1f);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t1, gpr(a->rs2), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_sar_i32(t2, gpr(a->rs1), t1);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_srai(DisasContext *ctx, arg_srai *a)
{
    /* SRAI: set(rd, sra(rs1, shamt)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->shamt);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_sar_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_sret(DisasContext *ctx, arg_sret *a)
{
    /* SRET: if(and(mstatus.TSR, setcc(priv, 1, eq)), trap(illegal_instruction)); set(PC, sepc); set(priv, mstatus.SPP); set(mstatus.SIE, mstatus.SPIE); set(mstatus.SPIE, 1); set(mstatus.SPP, 0); set(mstatus.MPRV, 0) */
    TCGv_i32 t0 = tcg_const_local_i32(1);
    gen_helper_check_mode(cpu_env, t0);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t1, cpu_reg_mstatus);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t2, t1, 22, 1);
    TCGv_i32 t3 = tcg_const_local_i32(0x1);
    TCGv_i32 t4 = tcg_temp_local_new_i32();
    tcg_gen_setcond_i32(TCG_COND_EQ, t4, cpu_reg_priv, t3);
    TCGv_i32 t5 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t5, t2, t4);
    int skip0 = gen_new_label();
    tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip0);
    gen_set_label(skip0);
    TCGv_i32 t6 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t6, cpu_reg_sepc);
    TCGv_i32 t7 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t7, cpu_reg_mstatus);
    TCGv_i32 t8 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t8, t7, 8, 1);
    TCGv_i32 t9 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t9, cpu_reg_mstatus);
    TCGv_i32 t10 = tcg_temp_local_new_i32();
    tcg_gen_extract_i32(t10, t9, 5, 1);
    TCGv_i32 t11 = tcg_const_local_i32(0x1);
    TCGv_i32 t12 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t12, t11);
    TCGv_i32 t13 = tcg_const_local_i32(0x0);
    TCGv_i32 t14 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t14, t13);
    TCGv_i32 t15 = tcg_const_local_i32(0x0);
    TCGv_i32 t16 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t16, t15);
    {
        int skip1 = gen_new_label();
        tcg_gen_brcondi_i32(TCG_COND_EQ, t5, 0, skip1);
        gen_raise(ctx, RISCVA_EXCP_ILLEGAL_INSTRUCTION);
        gen_set_label(skip1);
    }
    gen_set_priv(t8);
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t10, 1, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t12, 5, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t14, 8, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    {
        TCGv_i32 whole = tcg_temp_local_new_i32();

        tcg_gen_mov_i32(whole, cpu_reg_mstatus);
        tcg_gen_deposit_i32(whole, whole, t16, 17, 1);
        gen_set_mstatus(whole);
        tcg_temp_free_i32(whole);
    }
    tcg_gen_movi_i32(cpu_jmp_pc, ctx->pc + 4);
    tcg_gen_mov_i32(cpu_jmp_pc, t6);
    ctx->delay = 1;
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    tcg_temp_free_i32(t3);
    tcg_temp_free_i32(t4);
    tcg_temp_free_i32(t5);
    tcg_temp_free_i32(t6);
    tcg_temp_free_i32(t7);
    tcg_temp_free_i32(t8);
    tcg_temp_free_i32(t9);
    tcg_temp_free_i32(t10);
    tcg_temp_free_i32(t11);
    tcg_temp_free_i32(t12);
    tcg_temp_free_i32(t13);
    tcg_temp_free_i32(t14);
    tcg_temp_free_i32(t15);
    tcg_temp_free_i32(t16);
    return true;
}

static bool trans_srl(DisasContext *ctx, arg_srl *a)
{
    /* SRL: set(rd, srl(rs1, and(rs2, 31))) */
    TCGv_i32 t0 = tcg_const_local_i32(0x1f);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_and_i32(t1, gpr(a->rs2), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_shr_i32(t2, gpr(a->rs1), t1);
    gen_set_gpr(a->rd, t2);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_srli(DisasContext *ctx, arg_srli *a)
{
    /* SRLI: set(rd, srl(rs1, shamt)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->shamt);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_shr_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

static bool trans_sub(DisasContext *ctx, arg_sub *a)
{
    /* SUB: set(rd, sub(rs1, rs2)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_sub_i32(t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_sw(DisasContext *ctx, arg_sw *a)
{
    /* SW: store.32(add(rs1, s_imm), rs2) */
    TCGv_i32 t0 = tcg_const_local_i32(a->s_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_add_i32(t1, gpr(a->rs1), t0);
    TCGv_i32 t2 = tcg_temp_local_new_i32();
    tcg_gen_mov_i32(t2, gpr(a->rs2));
    tcg_gen_qemu_st_i32(t2, t1, ctx->mem_idx, MO_LE | MO_UL);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    tcg_temp_free_i32(t2);
    return true;
}

static bool trans_wfi(DisasContext *ctx, arg_wfi *a)
{
    /* WFI: helper(wfi) */
    /* helper(wfi): a no-op, as an implementation may make it */
    return true;
}

static bool trans_xor(DisasContext *ctx, arg_xor *a)
{
    /* XOR: set(rd, xor(rs1, rs2)) */
    TCGv_i32 t0 = tcg_temp_local_new_i32();
    tcg_gen_xor_i32(t0, gpr(a->rs1), gpr(a->rs2));
    gen_set_gpr(a->rd, t0);
    tcg_temp_free_i32(t0);
    return true;
}

static bool trans_xori(DisasContext *ctx, arg_xori *a)
{
    /* XORI: set(rd, xor(rs1, i_imm)) */
    TCGv_i32 t0 = tcg_const_local_i32(a->i_imm);
    TCGv_i32 t1 = tcg_temp_local_new_i32();
    tcg_gen_xor_i32(t1, gpr(a->rs1), t0);
    gen_set_gpr(a->rd, t1);
    tcg_temp_free_i32(t0);
    tcg_temp_free_i32(t1);
    return true;
}

/* The PC as the state holds it, before each instruction. */
void gen_sync_pc(DisasContext *ctx)
{
    tcg_gen_movi_i32(cpu_pc, ctx->base.pc);
}

void setup_disas_context(DisasContextBase *base, CPUState *env)
{
    DisasContext *ctx = (DisasContext *)base;

    base->mem_idx = 0;
    ctx->mem_idx = 0;
    ctx->delay = 0;
}

int gen_breakpoint(DisasContextBase *base, CPUBreakpoint *bp)
{
    DisasContext *ctx = (DisasContext *)base;

    tcg_gen_insn_start(base->pc);
    ctx->pc = base->pc;
    gen_raise(ctx, EXCP_DEBUG);
    base->pc += 4;
    base->is_jmp = DISAS_NORETURN;
    return 1;
}

int gen_intermediate_code(CPUState *env, DisasContextBase *base)
{
    DisasContext *ctx = (DisasContext *)base;
    uint32_t insn;

    tcg_gen_insn_start(base->pc);
    ctx->pc = base->pc;
    ctx->mem_idx = base->mem_idx;
    insn = ldl_code(ctx->pc);
    gen_gpr_constants_new();
    if (!decode(ctx, insn)) {
        gen_raise(ctx, RISCVA_EXCP_DECODE);
        base->is_jmp = DISAS_NORETURN;
    }
    gen_gpr_constants_free();
    base->pc += 4;
    base->tb->size += 4;
    if (ctx->delay > 0 && --ctx->delay == 0 && base->is_jmp != DISAS_NORETURN) {
        base->is_jmp = DISAS_JUMP;
    }
    return (base->pc - (base->tb->pc & TARGET_PAGE_MASK)) < TARGET_PAGE_SIZE;
}

uint32_t gen_intermediate_code_epilogue(CPUState *env, DisasContextBase *base)
{
    switch (base->is_jmp) {
    case DISAS_NORETURN:
        break;
    case DISAS_JUMP:
        tcg_gen_mov_i32(cpu_pc, cpu_jmp_pc);
        gen_exit_tb_no_chaining(base->tb);
        break;
    default: /* the next instruction, or the state changed: an interrupt may now be taken */
        tcg_gen_movi_i32(cpu_pc, base->pc);
        gen_exit_tb_no_chaining(base->tb);
        break;
    }
    return 0;
}

void restore_state_to_opc(CPUState *env, TranslationBlock *tb, target_ulong *data)
{
    env->pc = data[0];
    env->delay = 0;
}

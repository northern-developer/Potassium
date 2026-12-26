/*
 * The translator's helpers for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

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

/* A privileged instruction below its mode raises illegal_instruction. */
void HELPER(check_mode)(CPUArchState *env, uint32_t lowest)
{
    if (riscva_mode(env) < lowest) {
        raise_at(env, RISCVA_EXCP_ILLEGAL_INSTRUCTION, (uintptr_t)GETPC());
    }
}

/* RISC-V's CSR numbers: bits 9:8 the lowest mode, 11:10 = 3 read-only. */
static void check_address(CPUArchState *env, uint32_t address, bool write, uintptr_t retaddr)
{
    if (riscva_mode(env) < ((address >> 8) & 3) || (write && ((address >> 10) & 3) == 3)) {
        raise_at(env, RISCVA_EXCP_ILLEGAL_INSTRUCTION, retaddr);
    }
}

/* The csr space's registers, by address. */
uint32_t HELPER(csr_read)(CPUArchState *env, uint32_t address)
{
    switch (address) {
    case 0x1: /* fflags */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_fflags;
    case 0x2: /* frm */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_frm;
    case 0x3: /* fcsr */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_fcsr;
    case 0x8: /* vstart */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstart;
    case 0x9: /* vxsat */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vxsat;
    case 0xa: /* vxrm */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vxrm;
    case 0xf: /* vcsr */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vcsr;
    case 0x11: /* ssp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_ssp;
    case 0x15: /* seed */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_seed;
    case 0x17: /* jvt */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_jvt;
    case 0x100: /* sstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sstatus;
    case 0x104: /* sie */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sie;
    case 0x105: /* stvec */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stvec;
    case 0x106: /* scounteren */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_scounteren;
    case 0x10a: /* senvcfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_senvcfg;
    case 0x10c: /* sstateen0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sstateen0;
    case 0x10d: /* sstateen1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sstateen1;
    case 0x10e: /* sstateen2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sstateen2;
    case 0x10f: /* sstateen3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sstateen3;
    case 0x114: /* sieh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sieh;
    case 0x120: /* scountinhibit */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_scountinhibit;
    case 0x140: /* sscratch */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sscratch;
    case 0x141: /* sepc */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sepc;
    case 0x142: /* scause */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_scause;
    case 0x143: /* stval */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stval;
    case 0x144: /* sip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sip;
    case 0x14d: /* stimecmp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stimecmp;
    case 0x14e: /* sctrctl */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sctrctl;
    case 0x14f: /* sctrstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sctrstatus;
    case 0x150: /* siselect */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_siselect;
    case 0x151: /* sireg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg;
    case 0x152: /* sireg2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg2;
    case 0x153: /* sireg3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg3;
    case 0x154: /* siph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_siph;
    case 0x155: /* sireg4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg4;
    case 0x156: /* sireg5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg5;
    case 0x157: /* sireg6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sireg6;
    case 0x15c: /* stopei */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stopei;
    case 0x15d: /* stimecmph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stimecmph;
    case 0x15f: /* sctrdepth */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_sctrdepth;
    case 0x180: /* satp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_satp;
    case 0x181: /* srmcfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_srmcfg;
    case 0x200: /* vsstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsstatus;
    case 0x204: /* vsie */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsie;
    case 0x205: /* vstvec */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstvec;
    case 0x214: /* vsieh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsieh;
    case 0x240: /* vsscratch */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsscratch;
    case 0x241: /* vsepc */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsepc;
    case 0x242: /* vscause */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vscause;
    case 0x243: /* vstval */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstval;
    case 0x244: /* vsip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsip;
    case 0x24d: /* vstimecmp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstimecmp;
    case 0x24e: /* vsctrctl */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsctrctl;
    case 0x250: /* vsiselect */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsiselect;
    case 0x251: /* vsireg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg;
    case 0x252: /* vsireg2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg2;
    case 0x253: /* vsireg3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg3;
    case 0x254: /* vsiph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsiph;
    case 0x255: /* vsireg4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg4;
    case 0x256: /* vsireg5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg5;
    case 0x257: /* vsireg6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsireg6;
    case 0x25c: /* vstopei */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstopei;
    case 0x25d: /* vstimecmph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstimecmph;
    case 0x280: /* vsatp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vsatp;
    case 0x300: /* mstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstatus;
    case 0x301: /* misa */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_misa;
    case 0x302: /* medeleg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_medeleg;
    case 0x303: /* mideleg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mideleg;
    case 0x304: /* mie */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mie;
    case 0x305: /* mtvec */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtvec;
    case 0x306: /* mcounteren */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcounteren;
    case 0x308: /* mvien */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mvien;
    case 0x309: /* mvip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mvip;
    case 0x30a: /* menvcfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_menvcfg;
    case 0x30c: /* mstateen0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen0;
    case 0x30d: /* mstateen1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen1;
    case 0x30e: /* mstateen2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen2;
    case 0x30f: /* mstateen3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen3;
    case 0x310: /* mstatush */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstatush;
    case 0x312: /* medelegh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_medelegh;
    case 0x313: /* midelegh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_midelegh;
    case 0x314: /* mieh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mieh;
    case 0x318: /* mvienh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mvienh;
    case 0x319: /* mviph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mviph;
    case 0x31a: /* menvcfgh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_menvcfgh;
    case 0x31c: /* mstateen0h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen0h;
    case 0x31d: /* mstateen1h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen1h;
    case 0x31e: /* mstateen2h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen2h;
    case 0x31f: /* mstateen3h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mstateen3h;
    case 0x320: /* mcountinhibit */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcountinhibit;
    case 0x321: /* mcyclecfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcyclecfg;
    case 0x322: /* minstretcfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_minstretcfg;
    case 0x323: /* mhpmevent3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent3;
    case 0x324: /* mhpmevent4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent4;
    case 0x325: /* mhpmevent5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent5;
    case 0x326: /* mhpmevent6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent6;
    case 0x327: /* mhpmevent7 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent7;
    case 0x328: /* mhpmevent8 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent8;
    case 0x329: /* mhpmevent9 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent9;
    case 0x32a: /* mhpmevent10 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent10;
    case 0x32b: /* mhpmevent11 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent11;
    case 0x32c: /* mhpmevent12 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent12;
    case 0x32d: /* mhpmevent13 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent13;
    case 0x32e: /* mhpmevent14 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent14;
    case 0x32f: /* mhpmevent15 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent15;
    case 0x330: /* mhpmevent16 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent16;
    case 0x331: /* mhpmevent17 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent17;
    case 0x332: /* mhpmevent18 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent18;
    case 0x333: /* mhpmevent19 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent19;
    case 0x334: /* mhpmevent20 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent20;
    case 0x335: /* mhpmevent21 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent21;
    case 0x336: /* mhpmevent22 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent22;
    case 0x337: /* mhpmevent23 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent23;
    case 0x338: /* mhpmevent24 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent24;
    case 0x339: /* mhpmevent25 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent25;
    case 0x33a: /* mhpmevent26 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent26;
    case 0x33b: /* mhpmevent27 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent27;
    case 0x33c: /* mhpmevent28 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent28;
    case 0x33d: /* mhpmevent29 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent29;
    case 0x33e: /* mhpmevent30 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent30;
    case 0x33f: /* mhpmevent31 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent31;
    case 0x340: /* mscratch */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mscratch;
    case 0x341: /* mepc */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mepc;
    case 0x342: /* mcause */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcause;
    case 0x343: /* mtval */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtval;
    case 0x344: /* mip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mip;
    case 0x34a: /* mtinst */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtinst;
    case 0x34b: /* mtval2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtval2;
    case 0x34e: /* mctrctl */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mctrctl;
    case 0x350: /* miselect */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_miselect;
    case 0x351: /* mireg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg;
    case 0x352: /* mireg2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg2;
    case 0x353: /* mireg3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg3;
    case 0x354: /* miph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_miph;
    case 0x355: /* mireg4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg4;
    case 0x356: /* mireg5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg5;
    case 0x357: /* mireg6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mireg6;
    case 0x35c: /* mtopei */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtopei;
    case 0x3a0: /* pmpcfg0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg0;
    case 0x3a1: /* pmpcfg1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg1;
    case 0x3a2: /* pmpcfg2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg2;
    case 0x3a3: /* pmpcfg3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg3;
    case 0x3a4: /* pmpcfg4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg4;
    case 0x3a5: /* pmpcfg5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg5;
    case 0x3a6: /* pmpcfg6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg6;
    case 0x3a7: /* pmpcfg7 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg7;
    case 0x3a8: /* pmpcfg8 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg8;
    case 0x3a9: /* pmpcfg9 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg9;
    case 0x3aa: /* pmpcfg10 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg10;
    case 0x3ab: /* pmpcfg11 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg11;
    case 0x3ac: /* pmpcfg12 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg12;
    case 0x3ad: /* pmpcfg13 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg13;
    case 0x3ae: /* pmpcfg14 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg14;
    case 0x3af: /* pmpcfg15 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpcfg15;
    case 0x3b0: /* pmpaddr0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr0;
    case 0x3b1: /* pmpaddr1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr1;
    case 0x3b2: /* pmpaddr2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr2;
    case 0x3b3: /* pmpaddr3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr3;
    case 0x3b4: /* pmpaddr4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr4;
    case 0x3b5: /* pmpaddr5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr5;
    case 0x3b6: /* pmpaddr6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr6;
    case 0x3b7: /* pmpaddr7 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr7;
    case 0x3b8: /* pmpaddr8 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr8;
    case 0x3b9: /* pmpaddr9 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr9;
    case 0x3ba: /* pmpaddr10 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr10;
    case 0x3bb: /* pmpaddr11 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr11;
    case 0x3bc: /* pmpaddr12 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr12;
    case 0x3bd: /* pmpaddr13 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr13;
    case 0x3be: /* pmpaddr14 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr14;
    case 0x3bf: /* pmpaddr15 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr15;
    case 0x3c0: /* pmpaddr16 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr16;
    case 0x3c1: /* pmpaddr17 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr17;
    case 0x3c2: /* pmpaddr18 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr18;
    case 0x3c3: /* pmpaddr19 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr19;
    case 0x3c4: /* pmpaddr20 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr20;
    case 0x3c5: /* pmpaddr21 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr21;
    case 0x3c6: /* pmpaddr22 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr22;
    case 0x3c7: /* pmpaddr23 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr23;
    case 0x3c8: /* pmpaddr24 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr24;
    case 0x3c9: /* pmpaddr25 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr25;
    case 0x3ca: /* pmpaddr26 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr26;
    case 0x3cb: /* pmpaddr27 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr27;
    case 0x3cc: /* pmpaddr28 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr28;
    case 0x3cd: /* pmpaddr29 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr29;
    case 0x3ce: /* pmpaddr30 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr30;
    case 0x3cf: /* pmpaddr31 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr31;
    case 0x3d0: /* pmpaddr32 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr32;
    case 0x3d1: /* pmpaddr33 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr33;
    case 0x3d2: /* pmpaddr34 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr34;
    case 0x3d3: /* pmpaddr35 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr35;
    case 0x3d4: /* pmpaddr36 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr36;
    case 0x3d5: /* pmpaddr37 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr37;
    case 0x3d6: /* pmpaddr38 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr38;
    case 0x3d7: /* pmpaddr39 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr39;
    case 0x3d8: /* pmpaddr40 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr40;
    case 0x3d9: /* pmpaddr41 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr41;
    case 0x3da: /* pmpaddr42 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr42;
    case 0x3db: /* pmpaddr43 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr43;
    case 0x3dc: /* pmpaddr44 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr44;
    case 0x3dd: /* pmpaddr45 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr45;
    case 0x3de: /* pmpaddr46 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr46;
    case 0x3df: /* pmpaddr47 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr47;
    case 0x3e0: /* pmpaddr48 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr48;
    case 0x3e1: /* pmpaddr49 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr49;
    case 0x3e2: /* pmpaddr50 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr50;
    case 0x3e3: /* pmpaddr51 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr51;
    case 0x3e4: /* pmpaddr52 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr52;
    case 0x3e5: /* pmpaddr53 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr53;
    case 0x3e6: /* pmpaddr54 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr54;
    case 0x3e7: /* pmpaddr55 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr55;
    case 0x3e8: /* pmpaddr56 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr56;
    case 0x3e9: /* pmpaddr57 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr57;
    case 0x3ea: /* pmpaddr58 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr58;
    case 0x3eb: /* pmpaddr59 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr59;
    case 0x3ec: /* pmpaddr60 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr60;
    case 0x3ed: /* pmpaddr61 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr61;
    case 0x3ee: /* pmpaddr62 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr62;
    case 0x3ef: /* pmpaddr63 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_pmpaddr63;
    case 0x5a8: /* scontext */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_scontext;
    case 0x600: /* hstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstatus;
    case 0x602: /* hedeleg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hedeleg;
    case 0x603: /* hideleg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hideleg;
    case 0x604: /* hie */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hie;
    case 0x605: /* htimedelta */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_htimedelta;
    case 0x606: /* hcounteren */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hcounteren;
    case 0x607: /* hgeie */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hgeie;
    case 0x608: /* hvien */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hvien;
    case 0x609: /* hvictl */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hvictl;
    case 0x60a: /* henvcfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_henvcfg;
    case 0x60c: /* hstateen0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen0;
    case 0x60d: /* hstateen1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen1;
    case 0x60e: /* hstateen2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen2;
    case 0x60f: /* hstateen3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen3;
    case 0x612: /* hedelegh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hedelegh;
    case 0x613: /* hidelegh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hidelegh;
    case 0x615: /* htimedeltah */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_htimedeltah;
    case 0x618: /* hvienh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hvienh;
    case 0x61a: /* henvcfgh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_henvcfgh;
    case 0x61c: /* hstateen0h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen0h;
    case 0x61d: /* hstateen1h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen1h;
    case 0x61e: /* hstateen2h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen2h;
    case 0x61f: /* hstateen3h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hstateen3h;
    case 0x643: /* htval */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_htval;
    case 0x644: /* hip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hip;
    case 0x645: /* hvip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hvip;
    case 0x646: /* hviprio1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hviprio1;
    case 0x647: /* hviprio2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hviprio2;
    case 0x64a: /* htinst */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_htinst;
    case 0x655: /* hviph */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hviph;
    case 0x656: /* hviprio1h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hviprio1h;
    case 0x657: /* hviprio2h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hviprio2h;
    case 0x680: /* hgatp */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hgatp;
    case 0x6a8: /* hcontext */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hcontext;
    case 0x721: /* mcyclecfgh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcyclecfgh;
    case 0x722: /* minstretcfgh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_minstretcfgh;
    case 0x723: /* mhpmevent3h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent3h;
    case 0x724: /* mhpmevent4h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent4h;
    case 0x725: /* mhpmevent5h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent5h;
    case 0x726: /* mhpmevent6h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent6h;
    case 0x727: /* mhpmevent7h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent7h;
    case 0x728: /* mhpmevent8h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent8h;
    case 0x729: /* mhpmevent9h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent9h;
    case 0x72a: /* mhpmevent10h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent10h;
    case 0x72b: /* mhpmevent11h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent11h;
    case 0x72c: /* mhpmevent12h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent12h;
    case 0x72d: /* mhpmevent13h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent13h;
    case 0x72e: /* mhpmevent14h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent14h;
    case 0x72f: /* mhpmevent15h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent15h;
    case 0x730: /* mhpmevent16h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent16h;
    case 0x731: /* mhpmevent17h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent17h;
    case 0x732: /* mhpmevent18h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent18h;
    case 0x733: /* mhpmevent19h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent19h;
    case 0x734: /* mhpmevent20h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent20h;
    case 0x735: /* mhpmevent21h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent21h;
    case 0x736: /* mhpmevent22h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent22h;
    case 0x737: /* mhpmevent23h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent23h;
    case 0x738: /* mhpmevent24h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent24h;
    case 0x739: /* mhpmevent25h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent25h;
    case 0x73a: /* mhpmevent26h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent26h;
    case 0x73b: /* mhpmevent27h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent27h;
    case 0x73c: /* mhpmevent28h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent28h;
    case 0x73d: /* mhpmevent29h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent29h;
    case 0x73e: /* mhpmevent30h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent30h;
    case 0x73f: /* mhpmevent31h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmevent31h;
    case 0x740: /* mnscratch */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mnscratch;
    case 0x741: /* mnepc */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mnepc;
    case 0x742: /* mncause */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mncause;
    case 0x744: /* mnstatus */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mnstatus;
    case 0x747: /* mseccfg */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mseccfg;
    case 0x757: /* mseccfgh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mseccfgh;
    case 0x7a0: /* tselect */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tselect;
    case 0x7a1: /* tdata1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tdata1;
    case 0x7a2: /* tdata2 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tdata2;
    case 0x7a3: /* tdata3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tdata3;
    case 0x7a4: /* tinfo */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tinfo;
    case 0x7a5: /* tcontrol */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_tcontrol;
    case 0x7a8: /* mcontext */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcontext;
    case 0x7aa: /* mscontext */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mscontext;
    case 0x7b0: /* dcsr */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_dcsr;
    case 0x7b1: /* dpc */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_dpc;
    case 0x7b2: /* dscratch0 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_dscratch0;
    case 0x7b3: /* dscratch1 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_dscratch1;
    case 0xb00: /* mcycle */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcycle;
    case 0xb02: /* minstret */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_minstret;
    case 0xb03: /* mhpmcounter3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter3;
    case 0xb04: /* mhpmcounter4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter4;
    case 0xb05: /* mhpmcounter5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter5;
    case 0xb06: /* mhpmcounter6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter6;
    case 0xb07: /* mhpmcounter7 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter7;
    case 0xb08: /* mhpmcounter8 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter8;
    case 0xb09: /* mhpmcounter9 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter9;
    case 0xb0a: /* mhpmcounter10 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter10;
    case 0xb0b: /* mhpmcounter11 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter11;
    case 0xb0c: /* mhpmcounter12 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter12;
    case 0xb0d: /* mhpmcounter13 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter13;
    case 0xb0e: /* mhpmcounter14 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter14;
    case 0xb0f: /* mhpmcounter15 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter15;
    case 0xb10: /* mhpmcounter16 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter16;
    case 0xb11: /* mhpmcounter17 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter17;
    case 0xb12: /* mhpmcounter18 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter18;
    case 0xb13: /* mhpmcounter19 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter19;
    case 0xb14: /* mhpmcounter20 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter20;
    case 0xb15: /* mhpmcounter21 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter21;
    case 0xb16: /* mhpmcounter22 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter22;
    case 0xb17: /* mhpmcounter23 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter23;
    case 0xb18: /* mhpmcounter24 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter24;
    case 0xb19: /* mhpmcounter25 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter25;
    case 0xb1a: /* mhpmcounter26 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter26;
    case 0xb1b: /* mhpmcounter27 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter27;
    case 0xb1c: /* mhpmcounter28 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter28;
    case 0xb1d: /* mhpmcounter29 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter29;
    case 0xb1e: /* mhpmcounter30 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter30;
    case 0xb1f: /* mhpmcounter31 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter31;
    case 0xb80: /* mcycleh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mcycleh;
    case 0xb82: /* minstreth */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_minstreth;
    case 0xb83: /* mhpmcounter3h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter3h;
    case 0xb84: /* mhpmcounter4h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter4h;
    case 0xb85: /* mhpmcounter5h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter5h;
    case 0xb86: /* mhpmcounter6h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter6h;
    case 0xb87: /* mhpmcounter7h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter7h;
    case 0xb88: /* mhpmcounter8h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter8h;
    case 0xb89: /* mhpmcounter9h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter9h;
    case 0xb8a: /* mhpmcounter10h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter10h;
    case 0xb8b: /* mhpmcounter11h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter11h;
    case 0xb8c: /* mhpmcounter12h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter12h;
    case 0xb8d: /* mhpmcounter13h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter13h;
    case 0xb8e: /* mhpmcounter14h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter14h;
    case 0xb8f: /* mhpmcounter15h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter15h;
    case 0xb90: /* mhpmcounter16h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter16h;
    case 0xb91: /* mhpmcounter17h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter17h;
    case 0xb92: /* mhpmcounter18h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter18h;
    case 0xb93: /* mhpmcounter19h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter19h;
    case 0xb94: /* mhpmcounter20h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter20h;
    case 0xb95: /* mhpmcounter21h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter21h;
    case 0xb96: /* mhpmcounter22h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter22h;
    case 0xb97: /* mhpmcounter23h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter23h;
    case 0xb98: /* mhpmcounter24h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter24h;
    case 0xb99: /* mhpmcounter25h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter25h;
    case 0xb9a: /* mhpmcounter26h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter26h;
    case 0xb9b: /* mhpmcounter27h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter27h;
    case 0xb9c: /* mhpmcounter28h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter28h;
    case 0xb9d: /* mhpmcounter29h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter29h;
    case 0xb9e: /* mhpmcounter30h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter30h;
    case 0xb9f: /* mhpmcounter31h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhpmcounter31h;
    case 0xc00: /* cycle */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_cycle;
    case 0xc01: /* time */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_time;
    case 0xc02: /* instret */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_instret;
    case 0xc03: /* hpmcounter3 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter3;
    case 0xc04: /* hpmcounter4 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter4;
    case 0xc05: /* hpmcounter5 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter5;
    case 0xc06: /* hpmcounter6 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter6;
    case 0xc07: /* hpmcounter7 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter7;
    case 0xc08: /* hpmcounter8 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter8;
    case 0xc09: /* hpmcounter9 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter9;
    case 0xc0a: /* hpmcounter10 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter10;
    case 0xc0b: /* hpmcounter11 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter11;
    case 0xc0c: /* hpmcounter12 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter12;
    case 0xc0d: /* hpmcounter13 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter13;
    case 0xc0e: /* hpmcounter14 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter14;
    case 0xc0f: /* hpmcounter15 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter15;
    case 0xc10: /* hpmcounter16 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter16;
    case 0xc11: /* hpmcounter17 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter17;
    case 0xc12: /* hpmcounter18 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter18;
    case 0xc13: /* hpmcounter19 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter19;
    case 0xc14: /* hpmcounter20 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter20;
    case 0xc15: /* hpmcounter21 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter21;
    case 0xc16: /* hpmcounter22 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter22;
    case 0xc17: /* hpmcounter23 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter23;
    case 0xc18: /* hpmcounter24 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter24;
    case 0xc19: /* hpmcounter25 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter25;
    case 0xc1a: /* hpmcounter26 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter26;
    case 0xc1b: /* hpmcounter27 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter27;
    case 0xc1c: /* hpmcounter28 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter28;
    case 0xc1d: /* hpmcounter29 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter29;
    case 0xc1e: /* hpmcounter30 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter30;
    case 0xc1f: /* hpmcounter31 */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter31;
    case 0xc20: /* vl */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vl;
    case 0xc21: /* vtype */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vtype;
    case 0xc22: /* vlenb */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vlenb;
    case 0xc80: /* cycleh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_cycleh;
    case 0xc81: /* timeh */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_timeh;
    case 0xc82: /* instreth */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_instreth;
    case 0xc83: /* hpmcounter3h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter3h;
    case 0xc84: /* hpmcounter4h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter4h;
    case 0xc85: /* hpmcounter5h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter5h;
    case 0xc86: /* hpmcounter6h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter6h;
    case 0xc87: /* hpmcounter7h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter7h;
    case 0xc88: /* hpmcounter8h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter8h;
    case 0xc89: /* hpmcounter9h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter9h;
    case 0xc8a: /* hpmcounter10h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter10h;
    case 0xc8b: /* hpmcounter11h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter11h;
    case 0xc8c: /* hpmcounter12h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter12h;
    case 0xc8d: /* hpmcounter13h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter13h;
    case 0xc8e: /* hpmcounter14h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter14h;
    case 0xc8f: /* hpmcounter15h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter15h;
    case 0xc90: /* hpmcounter16h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter16h;
    case 0xc91: /* hpmcounter17h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter17h;
    case 0xc92: /* hpmcounter18h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter18h;
    case 0xc93: /* hpmcounter19h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter19h;
    case 0xc94: /* hpmcounter20h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter20h;
    case 0xc95: /* hpmcounter21h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter21h;
    case 0xc96: /* hpmcounter22h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter22h;
    case 0xc97: /* hpmcounter23h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter23h;
    case 0xc98: /* hpmcounter24h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter24h;
    case 0xc99: /* hpmcounter25h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter25h;
    case 0xc9a: /* hpmcounter26h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter26h;
    case 0xc9b: /* hpmcounter27h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter27h;
    case 0xc9c: /* hpmcounter28h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter28h;
    case 0xc9d: /* hpmcounter29h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter29h;
    case 0xc9e: /* hpmcounter30h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter30h;
    case 0xc9f: /* hpmcounter31h */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hpmcounter31h;
    case 0xda0: /* scountovf */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_scountovf;
    case 0xdb0: /* stopi */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_stopi;
    case 0xe12: /* hgeip */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_hgeip;
    case 0xeb0: /* vstopi */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_vstopi;
    case 0xf11: /* mvendorid */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mvendorid;
    case 0xf12: /* marchid */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_marchid;
    case 0xf13: /* mimpid */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mimpid;
    case 0xf14: /* mhartid */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mhartid;
    case 0xf15: /* mconfigptr */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mconfigptr;
    case 0xfb0: /* mtopi */
        check_address(env, address, false, (uintptr_t)GETPC());
        return env->reg_mtopi;
    default:
        raise_at(env, RISCVA_EXCP_ILLEGAL_INSTRUCTION, (uintptr_t)GETPC());
        return 0;
    }
}

void HELPER(csr_write)(CPUArchState *env, uint32_t address, uint32_t value)
{
    switch (address) {
    case 0x1: /* fflags */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_fflags(env, value);
        break;
    case 0x2: /* frm */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_frm(env, value);
        break;
    case 0x3: /* fcsr */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_fcsr(env, value);
        break;
    case 0x8: /* vstart */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstart(env, value);
        break;
    case 0x9: /* vxsat */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vxsat(env, value);
        break;
    case 0xa: /* vxrm */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vxrm(env, value);
        break;
    case 0xf: /* vcsr */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vcsr(env, value);
        break;
    case 0x11: /* ssp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_ssp(env, value);
        break;
    case 0x15: /* seed */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_seed(env, value);
        break;
    case 0x17: /* jvt */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_jvt(env, value);
        break;
    case 0x100: /* sstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sstatus(env, value);
        break;
    case 0x104: /* sie */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sie(env, value);
        break;
    case 0x105: /* stvec */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stvec(env, value);
        break;
    case 0x106: /* scounteren */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_scounteren(env, value);
        break;
    case 0x10a: /* senvcfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_senvcfg(env, value);
        break;
    case 0x10c: /* sstateen0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sstateen0(env, value);
        break;
    case 0x10d: /* sstateen1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sstateen1(env, value);
        break;
    case 0x10e: /* sstateen2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sstateen2(env, value);
        break;
    case 0x10f: /* sstateen3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sstateen3(env, value);
        break;
    case 0x114: /* sieh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sieh(env, value);
        break;
    case 0x120: /* scountinhibit */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_scountinhibit(env, value);
        break;
    case 0x140: /* sscratch */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sscratch(env, value);
        break;
    case 0x141: /* sepc */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sepc(env, value);
        break;
    case 0x142: /* scause */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_scause(env, value);
        break;
    case 0x143: /* stval */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stval(env, value);
        break;
    case 0x144: /* sip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sip(env, value);
        break;
    case 0x14d: /* stimecmp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stimecmp(env, value);
        break;
    case 0x14e: /* sctrctl */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sctrctl(env, value);
        break;
    case 0x14f: /* sctrstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sctrstatus(env, value);
        break;
    case 0x150: /* siselect */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_siselect(env, value);
        break;
    case 0x151: /* sireg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg(env, value);
        break;
    case 0x152: /* sireg2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg2(env, value);
        break;
    case 0x153: /* sireg3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg3(env, value);
        break;
    case 0x154: /* siph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_siph(env, value);
        break;
    case 0x155: /* sireg4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg4(env, value);
        break;
    case 0x156: /* sireg5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg5(env, value);
        break;
    case 0x157: /* sireg6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sireg6(env, value);
        break;
    case 0x15c: /* stopei */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stopei(env, value);
        break;
    case 0x15d: /* stimecmph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stimecmph(env, value);
        break;
    case 0x15f: /* sctrdepth */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_sctrdepth(env, value);
        break;
    case 0x180: /* satp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_satp(env, value);
        break;
    case 0x181: /* srmcfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_srmcfg(env, value);
        break;
    case 0x200: /* vsstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsstatus(env, value);
        break;
    case 0x204: /* vsie */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsie(env, value);
        break;
    case 0x205: /* vstvec */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstvec(env, value);
        break;
    case 0x214: /* vsieh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsieh(env, value);
        break;
    case 0x240: /* vsscratch */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsscratch(env, value);
        break;
    case 0x241: /* vsepc */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsepc(env, value);
        break;
    case 0x242: /* vscause */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vscause(env, value);
        break;
    case 0x243: /* vstval */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstval(env, value);
        break;
    case 0x244: /* vsip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsip(env, value);
        break;
    case 0x24d: /* vstimecmp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstimecmp(env, value);
        break;
    case 0x24e: /* vsctrctl */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsctrctl(env, value);
        break;
    case 0x250: /* vsiselect */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsiselect(env, value);
        break;
    case 0x251: /* vsireg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg(env, value);
        break;
    case 0x252: /* vsireg2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg2(env, value);
        break;
    case 0x253: /* vsireg3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg3(env, value);
        break;
    case 0x254: /* vsiph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsiph(env, value);
        break;
    case 0x255: /* vsireg4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg4(env, value);
        break;
    case 0x256: /* vsireg5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg5(env, value);
        break;
    case 0x257: /* vsireg6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsireg6(env, value);
        break;
    case 0x25c: /* vstopei */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstopei(env, value);
        break;
    case 0x25d: /* vstimecmph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstimecmph(env, value);
        break;
    case 0x280: /* vsatp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vsatp(env, value);
        break;
    case 0x300: /* mstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstatus(env, value);
        break;
    case 0x301: /* misa */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_misa(env, value);
        break;
    case 0x302: /* medeleg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_medeleg(env, value);
        break;
    case 0x303: /* mideleg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mideleg(env, value);
        break;
    case 0x304: /* mie */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mie(env, value);
        break;
    case 0x305: /* mtvec */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtvec(env, value);
        break;
    case 0x306: /* mcounteren */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcounteren(env, value);
        break;
    case 0x308: /* mvien */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mvien(env, value);
        break;
    case 0x309: /* mvip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mvip(env, value);
        break;
    case 0x30a: /* menvcfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_menvcfg(env, value);
        break;
    case 0x30c: /* mstateen0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen0(env, value);
        break;
    case 0x30d: /* mstateen1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen1(env, value);
        break;
    case 0x30e: /* mstateen2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen2(env, value);
        break;
    case 0x30f: /* mstateen3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen3(env, value);
        break;
    case 0x310: /* mstatush */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstatush(env, value);
        break;
    case 0x312: /* medelegh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_medelegh(env, value);
        break;
    case 0x313: /* midelegh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_midelegh(env, value);
        break;
    case 0x314: /* mieh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mieh(env, value);
        break;
    case 0x318: /* mvienh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mvienh(env, value);
        break;
    case 0x319: /* mviph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mviph(env, value);
        break;
    case 0x31a: /* menvcfgh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_menvcfgh(env, value);
        break;
    case 0x31c: /* mstateen0h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen0h(env, value);
        break;
    case 0x31d: /* mstateen1h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen1h(env, value);
        break;
    case 0x31e: /* mstateen2h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen2h(env, value);
        break;
    case 0x31f: /* mstateen3h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mstateen3h(env, value);
        break;
    case 0x320: /* mcountinhibit */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcountinhibit(env, value);
        break;
    case 0x321: /* mcyclecfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcyclecfg(env, value);
        break;
    case 0x322: /* minstretcfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_minstretcfg(env, value);
        break;
    case 0x323: /* mhpmevent3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent3(env, value);
        break;
    case 0x324: /* mhpmevent4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent4(env, value);
        break;
    case 0x325: /* mhpmevent5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent5(env, value);
        break;
    case 0x326: /* mhpmevent6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent6(env, value);
        break;
    case 0x327: /* mhpmevent7 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent7(env, value);
        break;
    case 0x328: /* mhpmevent8 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent8(env, value);
        break;
    case 0x329: /* mhpmevent9 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent9(env, value);
        break;
    case 0x32a: /* mhpmevent10 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent10(env, value);
        break;
    case 0x32b: /* mhpmevent11 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent11(env, value);
        break;
    case 0x32c: /* mhpmevent12 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent12(env, value);
        break;
    case 0x32d: /* mhpmevent13 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent13(env, value);
        break;
    case 0x32e: /* mhpmevent14 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent14(env, value);
        break;
    case 0x32f: /* mhpmevent15 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent15(env, value);
        break;
    case 0x330: /* mhpmevent16 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent16(env, value);
        break;
    case 0x331: /* mhpmevent17 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent17(env, value);
        break;
    case 0x332: /* mhpmevent18 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent18(env, value);
        break;
    case 0x333: /* mhpmevent19 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent19(env, value);
        break;
    case 0x334: /* mhpmevent20 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent20(env, value);
        break;
    case 0x335: /* mhpmevent21 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent21(env, value);
        break;
    case 0x336: /* mhpmevent22 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent22(env, value);
        break;
    case 0x337: /* mhpmevent23 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent23(env, value);
        break;
    case 0x338: /* mhpmevent24 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent24(env, value);
        break;
    case 0x339: /* mhpmevent25 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent25(env, value);
        break;
    case 0x33a: /* mhpmevent26 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent26(env, value);
        break;
    case 0x33b: /* mhpmevent27 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent27(env, value);
        break;
    case 0x33c: /* mhpmevent28 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent28(env, value);
        break;
    case 0x33d: /* mhpmevent29 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent29(env, value);
        break;
    case 0x33e: /* mhpmevent30 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent30(env, value);
        break;
    case 0x33f: /* mhpmevent31 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent31(env, value);
        break;
    case 0x340: /* mscratch */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mscratch(env, value);
        break;
    case 0x341: /* mepc */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mepc(env, value);
        break;
    case 0x342: /* mcause */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcause(env, value);
        break;
    case 0x343: /* mtval */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtval(env, value);
        break;
    case 0x344: /* mip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mip(env, value);
        break;
    case 0x34a: /* mtinst */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtinst(env, value);
        break;
    case 0x34b: /* mtval2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtval2(env, value);
        break;
    case 0x34e: /* mctrctl */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mctrctl(env, value);
        break;
    case 0x350: /* miselect */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_miselect(env, value);
        break;
    case 0x351: /* mireg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg(env, value);
        break;
    case 0x352: /* mireg2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg2(env, value);
        break;
    case 0x353: /* mireg3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg3(env, value);
        break;
    case 0x354: /* miph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_miph(env, value);
        break;
    case 0x355: /* mireg4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg4(env, value);
        break;
    case 0x356: /* mireg5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg5(env, value);
        break;
    case 0x357: /* mireg6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mireg6(env, value);
        break;
    case 0x35c: /* mtopei */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtopei(env, value);
        break;
    case 0x3a0: /* pmpcfg0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg0(env, value);
        break;
    case 0x3a1: /* pmpcfg1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg1(env, value);
        break;
    case 0x3a2: /* pmpcfg2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg2(env, value);
        break;
    case 0x3a3: /* pmpcfg3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg3(env, value);
        break;
    case 0x3a4: /* pmpcfg4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg4(env, value);
        break;
    case 0x3a5: /* pmpcfg5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg5(env, value);
        break;
    case 0x3a6: /* pmpcfg6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg6(env, value);
        break;
    case 0x3a7: /* pmpcfg7 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg7(env, value);
        break;
    case 0x3a8: /* pmpcfg8 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg8(env, value);
        break;
    case 0x3a9: /* pmpcfg9 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg9(env, value);
        break;
    case 0x3aa: /* pmpcfg10 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg10(env, value);
        break;
    case 0x3ab: /* pmpcfg11 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg11(env, value);
        break;
    case 0x3ac: /* pmpcfg12 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg12(env, value);
        break;
    case 0x3ad: /* pmpcfg13 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg13(env, value);
        break;
    case 0x3ae: /* pmpcfg14 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg14(env, value);
        break;
    case 0x3af: /* pmpcfg15 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpcfg15(env, value);
        break;
    case 0x3b0: /* pmpaddr0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr0(env, value);
        break;
    case 0x3b1: /* pmpaddr1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr1(env, value);
        break;
    case 0x3b2: /* pmpaddr2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr2(env, value);
        break;
    case 0x3b3: /* pmpaddr3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr3(env, value);
        break;
    case 0x3b4: /* pmpaddr4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr4(env, value);
        break;
    case 0x3b5: /* pmpaddr5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr5(env, value);
        break;
    case 0x3b6: /* pmpaddr6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr6(env, value);
        break;
    case 0x3b7: /* pmpaddr7 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr7(env, value);
        break;
    case 0x3b8: /* pmpaddr8 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr8(env, value);
        break;
    case 0x3b9: /* pmpaddr9 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr9(env, value);
        break;
    case 0x3ba: /* pmpaddr10 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr10(env, value);
        break;
    case 0x3bb: /* pmpaddr11 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr11(env, value);
        break;
    case 0x3bc: /* pmpaddr12 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr12(env, value);
        break;
    case 0x3bd: /* pmpaddr13 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr13(env, value);
        break;
    case 0x3be: /* pmpaddr14 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr14(env, value);
        break;
    case 0x3bf: /* pmpaddr15 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr15(env, value);
        break;
    case 0x3c0: /* pmpaddr16 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr16(env, value);
        break;
    case 0x3c1: /* pmpaddr17 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr17(env, value);
        break;
    case 0x3c2: /* pmpaddr18 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr18(env, value);
        break;
    case 0x3c3: /* pmpaddr19 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr19(env, value);
        break;
    case 0x3c4: /* pmpaddr20 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr20(env, value);
        break;
    case 0x3c5: /* pmpaddr21 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr21(env, value);
        break;
    case 0x3c6: /* pmpaddr22 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr22(env, value);
        break;
    case 0x3c7: /* pmpaddr23 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr23(env, value);
        break;
    case 0x3c8: /* pmpaddr24 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr24(env, value);
        break;
    case 0x3c9: /* pmpaddr25 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr25(env, value);
        break;
    case 0x3ca: /* pmpaddr26 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr26(env, value);
        break;
    case 0x3cb: /* pmpaddr27 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr27(env, value);
        break;
    case 0x3cc: /* pmpaddr28 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr28(env, value);
        break;
    case 0x3cd: /* pmpaddr29 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr29(env, value);
        break;
    case 0x3ce: /* pmpaddr30 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr30(env, value);
        break;
    case 0x3cf: /* pmpaddr31 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr31(env, value);
        break;
    case 0x3d0: /* pmpaddr32 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr32(env, value);
        break;
    case 0x3d1: /* pmpaddr33 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr33(env, value);
        break;
    case 0x3d2: /* pmpaddr34 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr34(env, value);
        break;
    case 0x3d3: /* pmpaddr35 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr35(env, value);
        break;
    case 0x3d4: /* pmpaddr36 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr36(env, value);
        break;
    case 0x3d5: /* pmpaddr37 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr37(env, value);
        break;
    case 0x3d6: /* pmpaddr38 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr38(env, value);
        break;
    case 0x3d7: /* pmpaddr39 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr39(env, value);
        break;
    case 0x3d8: /* pmpaddr40 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr40(env, value);
        break;
    case 0x3d9: /* pmpaddr41 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr41(env, value);
        break;
    case 0x3da: /* pmpaddr42 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr42(env, value);
        break;
    case 0x3db: /* pmpaddr43 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr43(env, value);
        break;
    case 0x3dc: /* pmpaddr44 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr44(env, value);
        break;
    case 0x3dd: /* pmpaddr45 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr45(env, value);
        break;
    case 0x3de: /* pmpaddr46 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr46(env, value);
        break;
    case 0x3df: /* pmpaddr47 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr47(env, value);
        break;
    case 0x3e0: /* pmpaddr48 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr48(env, value);
        break;
    case 0x3e1: /* pmpaddr49 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr49(env, value);
        break;
    case 0x3e2: /* pmpaddr50 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr50(env, value);
        break;
    case 0x3e3: /* pmpaddr51 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr51(env, value);
        break;
    case 0x3e4: /* pmpaddr52 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr52(env, value);
        break;
    case 0x3e5: /* pmpaddr53 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr53(env, value);
        break;
    case 0x3e6: /* pmpaddr54 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr54(env, value);
        break;
    case 0x3e7: /* pmpaddr55 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr55(env, value);
        break;
    case 0x3e8: /* pmpaddr56 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr56(env, value);
        break;
    case 0x3e9: /* pmpaddr57 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr57(env, value);
        break;
    case 0x3ea: /* pmpaddr58 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr58(env, value);
        break;
    case 0x3eb: /* pmpaddr59 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr59(env, value);
        break;
    case 0x3ec: /* pmpaddr60 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr60(env, value);
        break;
    case 0x3ed: /* pmpaddr61 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr61(env, value);
        break;
    case 0x3ee: /* pmpaddr62 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr62(env, value);
        break;
    case 0x3ef: /* pmpaddr63 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_pmpaddr63(env, value);
        break;
    case 0x5a8: /* scontext */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_scontext(env, value);
        break;
    case 0x600: /* hstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstatus(env, value);
        break;
    case 0x602: /* hedeleg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hedeleg(env, value);
        break;
    case 0x603: /* hideleg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hideleg(env, value);
        break;
    case 0x604: /* hie */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hie(env, value);
        break;
    case 0x605: /* htimedelta */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_htimedelta(env, value);
        break;
    case 0x606: /* hcounteren */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hcounteren(env, value);
        break;
    case 0x607: /* hgeie */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hgeie(env, value);
        break;
    case 0x608: /* hvien */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hvien(env, value);
        break;
    case 0x609: /* hvictl */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hvictl(env, value);
        break;
    case 0x60a: /* henvcfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_henvcfg(env, value);
        break;
    case 0x60c: /* hstateen0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen0(env, value);
        break;
    case 0x60d: /* hstateen1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen1(env, value);
        break;
    case 0x60e: /* hstateen2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen2(env, value);
        break;
    case 0x60f: /* hstateen3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen3(env, value);
        break;
    case 0x612: /* hedelegh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hedelegh(env, value);
        break;
    case 0x613: /* hidelegh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hidelegh(env, value);
        break;
    case 0x615: /* htimedeltah */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_htimedeltah(env, value);
        break;
    case 0x618: /* hvienh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hvienh(env, value);
        break;
    case 0x61a: /* henvcfgh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_henvcfgh(env, value);
        break;
    case 0x61c: /* hstateen0h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen0h(env, value);
        break;
    case 0x61d: /* hstateen1h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen1h(env, value);
        break;
    case 0x61e: /* hstateen2h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen2h(env, value);
        break;
    case 0x61f: /* hstateen3h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hstateen3h(env, value);
        break;
    case 0x643: /* htval */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_htval(env, value);
        break;
    case 0x644: /* hip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hip(env, value);
        break;
    case 0x645: /* hvip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hvip(env, value);
        break;
    case 0x646: /* hviprio1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hviprio1(env, value);
        break;
    case 0x647: /* hviprio2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hviprio2(env, value);
        break;
    case 0x64a: /* htinst */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_htinst(env, value);
        break;
    case 0x655: /* hviph */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hviph(env, value);
        break;
    case 0x656: /* hviprio1h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hviprio1h(env, value);
        break;
    case 0x657: /* hviprio2h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hviprio2h(env, value);
        break;
    case 0x680: /* hgatp */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hgatp(env, value);
        break;
    case 0x6a8: /* hcontext */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hcontext(env, value);
        break;
    case 0x721: /* mcyclecfgh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcyclecfgh(env, value);
        break;
    case 0x722: /* minstretcfgh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_minstretcfgh(env, value);
        break;
    case 0x723: /* mhpmevent3h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent3h(env, value);
        break;
    case 0x724: /* mhpmevent4h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent4h(env, value);
        break;
    case 0x725: /* mhpmevent5h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent5h(env, value);
        break;
    case 0x726: /* mhpmevent6h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent6h(env, value);
        break;
    case 0x727: /* mhpmevent7h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent7h(env, value);
        break;
    case 0x728: /* mhpmevent8h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent8h(env, value);
        break;
    case 0x729: /* mhpmevent9h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent9h(env, value);
        break;
    case 0x72a: /* mhpmevent10h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent10h(env, value);
        break;
    case 0x72b: /* mhpmevent11h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent11h(env, value);
        break;
    case 0x72c: /* mhpmevent12h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent12h(env, value);
        break;
    case 0x72d: /* mhpmevent13h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent13h(env, value);
        break;
    case 0x72e: /* mhpmevent14h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent14h(env, value);
        break;
    case 0x72f: /* mhpmevent15h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent15h(env, value);
        break;
    case 0x730: /* mhpmevent16h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent16h(env, value);
        break;
    case 0x731: /* mhpmevent17h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent17h(env, value);
        break;
    case 0x732: /* mhpmevent18h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent18h(env, value);
        break;
    case 0x733: /* mhpmevent19h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent19h(env, value);
        break;
    case 0x734: /* mhpmevent20h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent20h(env, value);
        break;
    case 0x735: /* mhpmevent21h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent21h(env, value);
        break;
    case 0x736: /* mhpmevent22h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent22h(env, value);
        break;
    case 0x737: /* mhpmevent23h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent23h(env, value);
        break;
    case 0x738: /* mhpmevent24h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent24h(env, value);
        break;
    case 0x739: /* mhpmevent25h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent25h(env, value);
        break;
    case 0x73a: /* mhpmevent26h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent26h(env, value);
        break;
    case 0x73b: /* mhpmevent27h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent27h(env, value);
        break;
    case 0x73c: /* mhpmevent28h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent28h(env, value);
        break;
    case 0x73d: /* mhpmevent29h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent29h(env, value);
        break;
    case 0x73e: /* mhpmevent30h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent30h(env, value);
        break;
    case 0x73f: /* mhpmevent31h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmevent31h(env, value);
        break;
    case 0x740: /* mnscratch */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mnscratch(env, value);
        break;
    case 0x741: /* mnepc */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mnepc(env, value);
        break;
    case 0x742: /* mncause */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mncause(env, value);
        break;
    case 0x744: /* mnstatus */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mnstatus(env, value);
        break;
    case 0x747: /* mseccfg */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mseccfg(env, value);
        break;
    case 0x757: /* mseccfgh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mseccfgh(env, value);
        break;
    case 0x7a0: /* tselect */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tselect(env, value);
        break;
    case 0x7a1: /* tdata1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tdata1(env, value);
        break;
    case 0x7a2: /* tdata2 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tdata2(env, value);
        break;
    case 0x7a3: /* tdata3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tdata3(env, value);
        break;
    case 0x7a4: /* tinfo */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tinfo(env, value);
        break;
    case 0x7a5: /* tcontrol */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_tcontrol(env, value);
        break;
    case 0x7a8: /* mcontext */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcontext(env, value);
        break;
    case 0x7aa: /* mscontext */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mscontext(env, value);
        break;
    case 0x7b0: /* dcsr */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_dcsr(env, value);
        break;
    case 0x7b1: /* dpc */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_dpc(env, value);
        break;
    case 0x7b2: /* dscratch0 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_dscratch0(env, value);
        break;
    case 0x7b3: /* dscratch1 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_dscratch1(env, value);
        break;
    case 0xb00: /* mcycle */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcycle(env, value);
        break;
    case 0xb02: /* minstret */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_minstret(env, value);
        break;
    case 0xb03: /* mhpmcounter3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter3(env, value);
        break;
    case 0xb04: /* mhpmcounter4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter4(env, value);
        break;
    case 0xb05: /* mhpmcounter5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter5(env, value);
        break;
    case 0xb06: /* mhpmcounter6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter6(env, value);
        break;
    case 0xb07: /* mhpmcounter7 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter7(env, value);
        break;
    case 0xb08: /* mhpmcounter8 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter8(env, value);
        break;
    case 0xb09: /* mhpmcounter9 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter9(env, value);
        break;
    case 0xb0a: /* mhpmcounter10 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter10(env, value);
        break;
    case 0xb0b: /* mhpmcounter11 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter11(env, value);
        break;
    case 0xb0c: /* mhpmcounter12 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter12(env, value);
        break;
    case 0xb0d: /* mhpmcounter13 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter13(env, value);
        break;
    case 0xb0e: /* mhpmcounter14 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter14(env, value);
        break;
    case 0xb0f: /* mhpmcounter15 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter15(env, value);
        break;
    case 0xb10: /* mhpmcounter16 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter16(env, value);
        break;
    case 0xb11: /* mhpmcounter17 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter17(env, value);
        break;
    case 0xb12: /* mhpmcounter18 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter18(env, value);
        break;
    case 0xb13: /* mhpmcounter19 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter19(env, value);
        break;
    case 0xb14: /* mhpmcounter20 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter20(env, value);
        break;
    case 0xb15: /* mhpmcounter21 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter21(env, value);
        break;
    case 0xb16: /* mhpmcounter22 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter22(env, value);
        break;
    case 0xb17: /* mhpmcounter23 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter23(env, value);
        break;
    case 0xb18: /* mhpmcounter24 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter24(env, value);
        break;
    case 0xb19: /* mhpmcounter25 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter25(env, value);
        break;
    case 0xb1a: /* mhpmcounter26 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter26(env, value);
        break;
    case 0xb1b: /* mhpmcounter27 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter27(env, value);
        break;
    case 0xb1c: /* mhpmcounter28 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter28(env, value);
        break;
    case 0xb1d: /* mhpmcounter29 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter29(env, value);
        break;
    case 0xb1e: /* mhpmcounter30 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter30(env, value);
        break;
    case 0xb1f: /* mhpmcounter31 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter31(env, value);
        break;
    case 0xb80: /* mcycleh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mcycleh(env, value);
        break;
    case 0xb82: /* minstreth */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_minstreth(env, value);
        break;
    case 0xb83: /* mhpmcounter3h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter3h(env, value);
        break;
    case 0xb84: /* mhpmcounter4h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter4h(env, value);
        break;
    case 0xb85: /* mhpmcounter5h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter5h(env, value);
        break;
    case 0xb86: /* mhpmcounter6h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter6h(env, value);
        break;
    case 0xb87: /* mhpmcounter7h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter7h(env, value);
        break;
    case 0xb88: /* mhpmcounter8h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter8h(env, value);
        break;
    case 0xb89: /* mhpmcounter9h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter9h(env, value);
        break;
    case 0xb8a: /* mhpmcounter10h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter10h(env, value);
        break;
    case 0xb8b: /* mhpmcounter11h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter11h(env, value);
        break;
    case 0xb8c: /* mhpmcounter12h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter12h(env, value);
        break;
    case 0xb8d: /* mhpmcounter13h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter13h(env, value);
        break;
    case 0xb8e: /* mhpmcounter14h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter14h(env, value);
        break;
    case 0xb8f: /* mhpmcounter15h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter15h(env, value);
        break;
    case 0xb90: /* mhpmcounter16h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter16h(env, value);
        break;
    case 0xb91: /* mhpmcounter17h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter17h(env, value);
        break;
    case 0xb92: /* mhpmcounter18h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter18h(env, value);
        break;
    case 0xb93: /* mhpmcounter19h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter19h(env, value);
        break;
    case 0xb94: /* mhpmcounter20h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter20h(env, value);
        break;
    case 0xb95: /* mhpmcounter21h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter21h(env, value);
        break;
    case 0xb96: /* mhpmcounter22h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter22h(env, value);
        break;
    case 0xb97: /* mhpmcounter23h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter23h(env, value);
        break;
    case 0xb98: /* mhpmcounter24h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter24h(env, value);
        break;
    case 0xb99: /* mhpmcounter25h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter25h(env, value);
        break;
    case 0xb9a: /* mhpmcounter26h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter26h(env, value);
        break;
    case 0xb9b: /* mhpmcounter27h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter27h(env, value);
        break;
    case 0xb9c: /* mhpmcounter28h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter28h(env, value);
        break;
    case 0xb9d: /* mhpmcounter29h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter29h(env, value);
        break;
    case 0xb9e: /* mhpmcounter30h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter30h(env, value);
        break;
    case 0xb9f: /* mhpmcounter31h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhpmcounter31h(env, value);
        break;
    case 0xc00: /* cycle */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_cycle(env, value);
        break;
    case 0xc01: /* time */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_time(env, value);
        break;
    case 0xc02: /* instret */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_instret(env, value);
        break;
    case 0xc03: /* hpmcounter3 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter3(env, value);
        break;
    case 0xc04: /* hpmcounter4 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter4(env, value);
        break;
    case 0xc05: /* hpmcounter5 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter5(env, value);
        break;
    case 0xc06: /* hpmcounter6 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter6(env, value);
        break;
    case 0xc07: /* hpmcounter7 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter7(env, value);
        break;
    case 0xc08: /* hpmcounter8 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter8(env, value);
        break;
    case 0xc09: /* hpmcounter9 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter9(env, value);
        break;
    case 0xc0a: /* hpmcounter10 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter10(env, value);
        break;
    case 0xc0b: /* hpmcounter11 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter11(env, value);
        break;
    case 0xc0c: /* hpmcounter12 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter12(env, value);
        break;
    case 0xc0d: /* hpmcounter13 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter13(env, value);
        break;
    case 0xc0e: /* hpmcounter14 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter14(env, value);
        break;
    case 0xc0f: /* hpmcounter15 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter15(env, value);
        break;
    case 0xc10: /* hpmcounter16 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter16(env, value);
        break;
    case 0xc11: /* hpmcounter17 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter17(env, value);
        break;
    case 0xc12: /* hpmcounter18 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter18(env, value);
        break;
    case 0xc13: /* hpmcounter19 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter19(env, value);
        break;
    case 0xc14: /* hpmcounter20 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter20(env, value);
        break;
    case 0xc15: /* hpmcounter21 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter21(env, value);
        break;
    case 0xc16: /* hpmcounter22 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter22(env, value);
        break;
    case 0xc17: /* hpmcounter23 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter23(env, value);
        break;
    case 0xc18: /* hpmcounter24 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter24(env, value);
        break;
    case 0xc19: /* hpmcounter25 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter25(env, value);
        break;
    case 0xc1a: /* hpmcounter26 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter26(env, value);
        break;
    case 0xc1b: /* hpmcounter27 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter27(env, value);
        break;
    case 0xc1c: /* hpmcounter28 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter28(env, value);
        break;
    case 0xc1d: /* hpmcounter29 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter29(env, value);
        break;
    case 0xc1e: /* hpmcounter30 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter30(env, value);
        break;
    case 0xc1f: /* hpmcounter31 */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter31(env, value);
        break;
    case 0xc20: /* vl */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vl(env, value);
        break;
    case 0xc21: /* vtype */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vtype(env, value);
        break;
    case 0xc22: /* vlenb */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vlenb(env, value);
        break;
    case 0xc80: /* cycleh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_cycleh(env, value);
        break;
    case 0xc81: /* timeh */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_timeh(env, value);
        break;
    case 0xc82: /* instreth */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_instreth(env, value);
        break;
    case 0xc83: /* hpmcounter3h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter3h(env, value);
        break;
    case 0xc84: /* hpmcounter4h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter4h(env, value);
        break;
    case 0xc85: /* hpmcounter5h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter5h(env, value);
        break;
    case 0xc86: /* hpmcounter6h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter6h(env, value);
        break;
    case 0xc87: /* hpmcounter7h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter7h(env, value);
        break;
    case 0xc88: /* hpmcounter8h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter8h(env, value);
        break;
    case 0xc89: /* hpmcounter9h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter9h(env, value);
        break;
    case 0xc8a: /* hpmcounter10h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter10h(env, value);
        break;
    case 0xc8b: /* hpmcounter11h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter11h(env, value);
        break;
    case 0xc8c: /* hpmcounter12h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter12h(env, value);
        break;
    case 0xc8d: /* hpmcounter13h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter13h(env, value);
        break;
    case 0xc8e: /* hpmcounter14h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter14h(env, value);
        break;
    case 0xc8f: /* hpmcounter15h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter15h(env, value);
        break;
    case 0xc90: /* hpmcounter16h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter16h(env, value);
        break;
    case 0xc91: /* hpmcounter17h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter17h(env, value);
        break;
    case 0xc92: /* hpmcounter18h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter18h(env, value);
        break;
    case 0xc93: /* hpmcounter19h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter19h(env, value);
        break;
    case 0xc94: /* hpmcounter20h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter20h(env, value);
        break;
    case 0xc95: /* hpmcounter21h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter21h(env, value);
        break;
    case 0xc96: /* hpmcounter22h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter22h(env, value);
        break;
    case 0xc97: /* hpmcounter23h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter23h(env, value);
        break;
    case 0xc98: /* hpmcounter24h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter24h(env, value);
        break;
    case 0xc99: /* hpmcounter25h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter25h(env, value);
        break;
    case 0xc9a: /* hpmcounter26h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter26h(env, value);
        break;
    case 0xc9b: /* hpmcounter27h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter27h(env, value);
        break;
    case 0xc9c: /* hpmcounter28h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter28h(env, value);
        break;
    case 0xc9d: /* hpmcounter29h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter29h(env, value);
        break;
    case 0xc9e: /* hpmcounter30h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter30h(env, value);
        break;
    case 0xc9f: /* hpmcounter31h */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hpmcounter31h(env, value);
        break;
    case 0xda0: /* scountovf */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_scountovf(env, value);
        break;
    case 0xdb0: /* stopi */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_stopi(env, value);
        break;
    case 0xe12: /* hgeip */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_hgeip(env, value);
        break;
    case 0xeb0: /* vstopi */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_vstopi(env, value);
        break;
    case 0xf11: /* mvendorid */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mvendorid(env, value);
        break;
    case 0xf12: /* marchid */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_marchid(env, value);
        break;
    case 0xf13: /* mimpid */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mimpid(env, value);
        break;
    case 0xf14: /* mhartid */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mhartid(env, value);
        break;
    case 0xf15: /* mconfigptr */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mconfigptr(env, value);
        break;
    case 0xfb0: /* mtopi */
        check_address(env, address, true, (uintptr_t)GETPC());
        riscva_put_mtopi(env, value);
        break;
    default:
        raise_at(env, RISCVA_EXCP_ILLEGAL_INSTRUCTION, (uintptr_t)GETPC());
        break;
    }
}

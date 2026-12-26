/*
 * The CPU's state for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#pragma once

#include "cpu_registers.h"
#include "cpu-defs.h"

#define TARGET_PAGE_BITS 12
#define TARGET_PHYS_ADDR_SPACE_BITS 32
#define NB_MMU_MODES 1

/* The exceptions, the system file's, by number. */
enum {
    RISCVA_EXCP_INSTRUCTION_MISALIGNED,
    RISCVA_EXCP_INTERRUPT,
    RISCVA_EXCP_SYSCALL,
    RISCVA_EXCP_INSTRUCTION_ACCESS_FAULT,
    RISCVA_EXCP_ILLEGAL_INSTRUCTION,
    RISCVA_EXCP_BREAKPOINT,
    RISCVA_EXCP_LOAD_MISALIGNED,
    RISCVA_EXCP_LOAD_ACCESS_FAULT,
    RISCVA_EXCP_STORE_MISALIGNED,
    RISCVA_EXCP_STORE_ACCESS_FAULT,
    RISCVA_EXCP_INSTRUCTION_PAGE_FAULT,
    RISCVA_EXCP_LOAD_PAGE_FAULT,
    RISCVA_EXCP_STORE_PAGE_FAULT,
    RISCVA_EXCP_COUNT,
};

/* A word that doesn't decode raises illegal_instruction. */
#define RISCVA_EXCP_DECODE RISCVA_EXCP_ILLEGAL_INSTRUCTION

/* The block ends with an exception raised: nothing more is written. */
#define DISAS_NORETURN DISAS_TB_JUMP

typedef struct DisasContext {
    struct DisasContextBase base;
    uint32_t pc;    /* this instruction's address */
    int delay;      /* instructions until jmp_pc is taken; 0 for none */
    int mem_idx;
} DisasContext;

/* tlib's CPU is its state; the pieces shared with QEMU's target name it so. */
typedef struct CPUState CPUArchState;

struct CPUState {
    uint32_t gpr[32];  /* the general registers */
    uint32_t pc;        /* the next instruction's address */
    uint32_t jmp_pc;    /* where a jump goes once its delay slot is done */
    uint32_t delay;     /* instructions until then; 0 for none */
    uint32_t reg_cycle;  /* cycle */
    uint32_t reg_cycleh;  /* cycleh */
    uint32_t reg_dcsr;  /* dcsr */
    uint32_t reg_dpc;  /* dpc */
    uint32_t reg_dscratch;  /* dscratch */
    uint32_t reg_dscratch0;  /* dscratch0 */
    uint32_t reg_dscratch1;  /* dscratch1 */
    uint32_t reg_fcsr;  /* fcsr */
    uint32_t reg_fflags;  /* fflags */
    uint32_t reg_frm;  /* frm */
    uint32_t reg_hcontext;  /* hcontext */
    uint32_t reg_hcounteren;  /* hcounteren */
    uint32_t reg_hedeleg;  /* hedeleg */
    uint32_t reg_hedelegh;  /* hedelegh */
    uint32_t reg_henvcfg;  /* henvcfg */
    uint32_t reg_henvcfgh;  /* henvcfgh */
    uint32_t reg_hgatp;  /* hgatp */
    uint32_t reg_hgeie;  /* hgeie */
    uint32_t reg_hgeip;  /* hgeip */
    uint32_t reg_hideleg;  /* hideleg */
    uint32_t reg_hidelegh;  /* hidelegh */
    uint32_t reg_hie;  /* hie */
    uint32_t reg_hip;  /* hip */
    uint32_t reg_hpmcounter10;  /* hpmcounter10 */
    uint32_t reg_hpmcounter10h;  /* hpmcounter10h */
    uint32_t reg_hpmcounter11;  /* hpmcounter11 */
    uint32_t reg_hpmcounter11h;  /* hpmcounter11h */
    uint32_t reg_hpmcounter12;  /* hpmcounter12 */
    uint32_t reg_hpmcounter12h;  /* hpmcounter12h */
    uint32_t reg_hpmcounter13;  /* hpmcounter13 */
    uint32_t reg_hpmcounter13h;  /* hpmcounter13h */
    uint32_t reg_hpmcounter14;  /* hpmcounter14 */
    uint32_t reg_hpmcounter14h;  /* hpmcounter14h */
    uint32_t reg_hpmcounter15;  /* hpmcounter15 */
    uint32_t reg_hpmcounter15h;  /* hpmcounter15h */
    uint32_t reg_hpmcounter16;  /* hpmcounter16 */
    uint32_t reg_hpmcounter16h;  /* hpmcounter16h */
    uint32_t reg_hpmcounter17;  /* hpmcounter17 */
    uint32_t reg_hpmcounter17h;  /* hpmcounter17h */
    uint32_t reg_hpmcounter18;  /* hpmcounter18 */
    uint32_t reg_hpmcounter18h;  /* hpmcounter18h */
    uint32_t reg_hpmcounter19;  /* hpmcounter19 */
    uint32_t reg_hpmcounter19h;  /* hpmcounter19h */
    uint32_t reg_hpmcounter20;  /* hpmcounter20 */
    uint32_t reg_hpmcounter20h;  /* hpmcounter20h */
    uint32_t reg_hpmcounter21;  /* hpmcounter21 */
    uint32_t reg_hpmcounter21h;  /* hpmcounter21h */
    uint32_t reg_hpmcounter22;  /* hpmcounter22 */
    uint32_t reg_hpmcounter22h;  /* hpmcounter22h */
    uint32_t reg_hpmcounter23;  /* hpmcounter23 */
    uint32_t reg_hpmcounter23h;  /* hpmcounter23h */
    uint32_t reg_hpmcounter24;  /* hpmcounter24 */
    uint32_t reg_hpmcounter24h;  /* hpmcounter24h */
    uint32_t reg_hpmcounter25;  /* hpmcounter25 */
    uint32_t reg_hpmcounter25h;  /* hpmcounter25h */
    uint32_t reg_hpmcounter26;  /* hpmcounter26 */
    uint32_t reg_hpmcounter26h;  /* hpmcounter26h */
    uint32_t reg_hpmcounter27;  /* hpmcounter27 */
    uint32_t reg_hpmcounter27h;  /* hpmcounter27h */
    uint32_t reg_hpmcounter28;  /* hpmcounter28 */
    uint32_t reg_hpmcounter28h;  /* hpmcounter28h */
    uint32_t reg_hpmcounter29;  /* hpmcounter29 */
    uint32_t reg_hpmcounter29h;  /* hpmcounter29h */
    uint32_t reg_hpmcounter3;  /* hpmcounter3 */
    uint32_t reg_hpmcounter30;  /* hpmcounter30 */
    uint32_t reg_hpmcounter30h;  /* hpmcounter30h */
    uint32_t reg_hpmcounter31;  /* hpmcounter31 */
    uint32_t reg_hpmcounter31h;  /* hpmcounter31h */
    uint32_t reg_hpmcounter3h;  /* hpmcounter3h */
    uint32_t reg_hpmcounter4;  /* hpmcounter4 */
    uint32_t reg_hpmcounter4h;  /* hpmcounter4h */
    uint32_t reg_hpmcounter5;  /* hpmcounter5 */
    uint32_t reg_hpmcounter5h;  /* hpmcounter5h */
    uint32_t reg_hpmcounter6;  /* hpmcounter6 */
    uint32_t reg_hpmcounter6h;  /* hpmcounter6h */
    uint32_t reg_hpmcounter7;  /* hpmcounter7 */
    uint32_t reg_hpmcounter7h;  /* hpmcounter7h */
    uint32_t reg_hpmcounter8;  /* hpmcounter8 */
    uint32_t reg_hpmcounter8h;  /* hpmcounter8h */
    uint32_t reg_hpmcounter9;  /* hpmcounter9 */
    uint32_t reg_hpmcounter9h;  /* hpmcounter9h */
    uint32_t reg_hstateen0;  /* hstateen0 */
    uint32_t reg_hstateen0h;  /* hstateen0h */
    uint32_t reg_hstateen1;  /* hstateen1 */
    uint32_t reg_hstateen1h;  /* hstateen1h */
    uint32_t reg_hstateen2;  /* hstateen2 */
    uint32_t reg_hstateen2h;  /* hstateen2h */
    uint32_t reg_hstateen3;  /* hstateen3 */
    uint32_t reg_hstateen3h;  /* hstateen3h */
    uint32_t reg_hstatus;  /* hstatus */
    uint32_t reg_htimedelta;  /* htimedelta */
    uint32_t reg_htimedeltah;  /* htimedeltah */
    uint32_t reg_htinst;  /* htinst */
    uint32_t reg_htval;  /* htval */
    uint32_t reg_hvictl;  /* hvictl */
    uint32_t reg_hvien;  /* hvien */
    uint32_t reg_hvienh;  /* hvienh */
    uint32_t reg_hvip;  /* hvip */
    uint32_t reg_hviph;  /* hviph */
    uint32_t reg_hviprio1;  /* hviprio1 */
    uint32_t reg_hviprio1h;  /* hviprio1h */
    uint32_t reg_hviprio2;  /* hviprio2 */
    uint32_t reg_hviprio2h;  /* hviprio2h */
    uint32_t reg_instret;  /* instret */
    uint32_t reg_instreth;  /* instreth */
    uint32_t reg_jvt;  /* jvt */
    uint32_t reg_marchid;  /* marchid */
    uint32_t reg_mcause;  /* mcause */
    uint32_t reg_mconfigptr;  /* mconfigptr */
    uint32_t reg_mcontext;  /* mcontext */
    uint32_t reg_mcounteren;  /* mcounteren */
    uint32_t reg_mcountinhibit;  /* mcountinhibit */
    uint32_t reg_mctrctl;  /* mctrctl */
    uint32_t reg_mcycle;  /* mcycle */
    uint32_t reg_mcyclecfg;  /* mcyclecfg */
    uint32_t reg_mcyclecfgh;  /* mcyclecfgh */
    uint32_t reg_mcycleh;  /* mcycleh */
    uint32_t reg_medeleg;  /* medeleg */
    uint32_t reg_medelegh;  /* medelegh */
    uint32_t reg_menvcfg;  /* menvcfg */
    uint32_t reg_menvcfgh;  /* menvcfgh */
    uint32_t reg_mepc;  /* mepc */
    uint32_t reg_mhartid;  /* mhartid */
    uint32_t reg_mhpmcounter10;  /* mhpmcounter10 */
    uint32_t reg_mhpmcounter10h;  /* mhpmcounter10h */
    uint32_t reg_mhpmcounter11;  /* mhpmcounter11 */
    uint32_t reg_mhpmcounter11h;  /* mhpmcounter11h */
    uint32_t reg_mhpmcounter12;  /* mhpmcounter12 */
    uint32_t reg_mhpmcounter12h;  /* mhpmcounter12h */
    uint32_t reg_mhpmcounter13;  /* mhpmcounter13 */
    uint32_t reg_mhpmcounter13h;  /* mhpmcounter13h */
    uint32_t reg_mhpmcounter14;  /* mhpmcounter14 */
    uint32_t reg_mhpmcounter14h;  /* mhpmcounter14h */
    uint32_t reg_mhpmcounter15;  /* mhpmcounter15 */
    uint32_t reg_mhpmcounter15h;  /* mhpmcounter15h */
    uint32_t reg_mhpmcounter16;  /* mhpmcounter16 */
    uint32_t reg_mhpmcounter16h;  /* mhpmcounter16h */
    uint32_t reg_mhpmcounter17;  /* mhpmcounter17 */
    uint32_t reg_mhpmcounter17h;  /* mhpmcounter17h */
    uint32_t reg_mhpmcounter18;  /* mhpmcounter18 */
    uint32_t reg_mhpmcounter18h;  /* mhpmcounter18h */
    uint32_t reg_mhpmcounter19;  /* mhpmcounter19 */
    uint32_t reg_mhpmcounter19h;  /* mhpmcounter19h */
    uint32_t reg_mhpmcounter20;  /* mhpmcounter20 */
    uint32_t reg_mhpmcounter20h;  /* mhpmcounter20h */
    uint32_t reg_mhpmcounter21;  /* mhpmcounter21 */
    uint32_t reg_mhpmcounter21h;  /* mhpmcounter21h */
    uint32_t reg_mhpmcounter22;  /* mhpmcounter22 */
    uint32_t reg_mhpmcounter22h;  /* mhpmcounter22h */
    uint32_t reg_mhpmcounter23;  /* mhpmcounter23 */
    uint32_t reg_mhpmcounter23h;  /* mhpmcounter23h */
    uint32_t reg_mhpmcounter24;  /* mhpmcounter24 */
    uint32_t reg_mhpmcounter24h;  /* mhpmcounter24h */
    uint32_t reg_mhpmcounter25;  /* mhpmcounter25 */
    uint32_t reg_mhpmcounter25h;  /* mhpmcounter25h */
    uint32_t reg_mhpmcounter26;  /* mhpmcounter26 */
    uint32_t reg_mhpmcounter26h;  /* mhpmcounter26h */
    uint32_t reg_mhpmcounter27;  /* mhpmcounter27 */
    uint32_t reg_mhpmcounter27h;  /* mhpmcounter27h */
    uint32_t reg_mhpmcounter28;  /* mhpmcounter28 */
    uint32_t reg_mhpmcounter28h;  /* mhpmcounter28h */
    uint32_t reg_mhpmcounter29;  /* mhpmcounter29 */
    uint32_t reg_mhpmcounter29h;  /* mhpmcounter29h */
    uint32_t reg_mhpmcounter3;  /* mhpmcounter3 */
    uint32_t reg_mhpmcounter30;  /* mhpmcounter30 */
    uint32_t reg_mhpmcounter30h;  /* mhpmcounter30h */
    uint32_t reg_mhpmcounter31;  /* mhpmcounter31 */
    uint32_t reg_mhpmcounter31h;  /* mhpmcounter31h */
    uint32_t reg_mhpmcounter3h;  /* mhpmcounter3h */
    uint32_t reg_mhpmcounter4;  /* mhpmcounter4 */
    uint32_t reg_mhpmcounter4h;  /* mhpmcounter4h */
    uint32_t reg_mhpmcounter5;  /* mhpmcounter5 */
    uint32_t reg_mhpmcounter5h;  /* mhpmcounter5h */
    uint32_t reg_mhpmcounter6;  /* mhpmcounter6 */
    uint32_t reg_mhpmcounter6h;  /* mhpmcounter6h */
    uint32_t reg_mhpmcounter7;  /* mhpmcounter7 */
    uint32_t reg_mhpmcounter7h;  /* mhpmcounter7h */
    uint32_t reg_mhpmcounter8;  /* mhpmcounter8 */
    uint32_t reg_mhpmcounter8h;  /* mhpmcounter8h */
    uint32_t reg_mhpmcounter9;  /* mhpmcounter9 */
    uint32_t reg_mhpmcounter9h;  /* mhpmcounter9h */
    uint32_t reg_mhpmevent10;  /* mhpmevent10 */
    uint32_t reg_mhpmevent10h;  /* mhpmevent10h */
    uint32_t reg_mhpmevent11;  /* mhpmevent11 */
    uint32_t reg_mhpmevent11h;  /* mhpmevent11h */
    uint32_t reg_mhpmevent12;  /* mhpmevent12 */
    uint32_t reg_mhpmevent12h;  /* mhpmevent12h */
    uint32_t reg_mhpmevent13;  /* mhpmevent13 */
    uint32_t reg_mhpmevent13h;  /* mhpmevent13h */
    uint32_t reg_mhpmevent14;  /* mhpmevent14 */
    uint32_t reg_mhpmevent14h;  /* mhpmevent14h */
    uint32_t reg_mhpmevent15;  /* mhpmevent15 */
    uint32_t reg_mhpmevent15h;  /* mhpmevent15h */
    uint32_t reg_mhpmevent16;  /* mhpmevent16 */
    uint32_t reg_mhpmevent16h;  /* mhpmevent16h */
    uint32_t reg_mhpmevent17;  /* mhpmevent17 */
    uint32_t reg_mhpmevent17h;  /* mhpmevent17h */
    uint32_t reg_mhpmevent18;  /* mhpmevent18 */
    uint32_t reg_mhpmevent18h;  /* mhpmevent18h */
    uint32_t reg_mhpmevent19;  /* mhpmevent19 */
    uint32_t reg_mhpmevent19h;  /* mhpmevent19h */
    uint32_t reg_mhpmevent20;  /* mhpmevent20 */
    uint32_t reg_mhpmevent20h;  /* mhpmevent20h */
    uint32_t reg_mhpmevent21;  /* mhpmevent21 */
    uint32_t reg_mhpmevent21h;  /* mhpmevent21h */
    uint32_t reg_mhpmevent22;  /* mhpmevent22 */
    uint32_t reg_mhpmevent22h;  /* mhpmevent22h */
    uint32_t reg_mhpmevent23;  /* mhpmevent23 */
    uint32_t reg_mhpmevent23h;  /* mhpmevent23h */
    uint32_t reg_mhpmevent24;  /* mhpmevent24 */
    uint32_t reg_mhpmevent24h;  /* mhpmevent24h */
    uint32_t reg_mhpmevent25;  /* mhpmevent25 */
    uint32_t reg_mhpmevent25h;  /* mhpmevent25h */
    uint32_t reg_mhpmevent26;  /* mhpmevent26 */
    uint32_t reg_mhpmevent26h;  /* mhpmevent26h */
    uint32_t reg_mhpmevent27;  /* mhpmevent27 */
    uint32_t reg_mhpmevent27h;  /* mhpmevent27h */
    uint32_t reg_mhpmevent28;  /* mhpmevent28 */
    uint32_t reg_mhpmevent28h;  /* mhpmevent28h */
    uint32_t reg_mhpmevent29;  /* mhpmevent29 */
    uint32_t reg_mhpmevent29h;  /* mhpmevent29h */
    uint32_t reg_mhpmevent3;  /* mhpmevent3 */
    uint32_t reg_mhpmevent30;  /* mhpmevent30 */
    uint32_t reg_mhpmevent30h;  /* mhpmevent30h */
    uint32_t reg_mhpmevent31;  /* mhpmevent31 */
    uint32_t reg_mhpmevent31h;  /* mhpmevent31h */
    uint32_t reg_mhpmevent3h;  /* mhpmevent3h */
    uint32_t reg_mhpmevent4;  /* mhpmevent4 */
    uint32_t reg_mhpmevent4h;  /* mhpmevent4h */
    uint32_t reg_mhpmevent5;  /* mhpmevent5 */
    uint32_t reg_mhpmevent5h;  /* mhpmevent5h */
    uint32_t reg_mhpmevent6;  /* mhpmevent6 */
    uint32_t reg_mhpmevent6h;  /* mhpmevent6h */
    uint32_t reg_mhpmevent7;  /* mhpmevent7 */
    uint32_t reg_mhpmevent7h;  /* mhpmevent7h */
    uint32_t reg_mhpmevent8;  /* mhpmevent8 */
    uint32_t reg_mhpmevent8h;  /* mhpmevent8h */
    uint32_t reg_mhpmevent9;  /* mhpmevent9 */
    uint32_t reg_mhpmevent9h;  /* mhpmevent9h */
    uint32_t reg_mideleg;  /* mideleg */
    uint32_t reg_midelegh;  /* midelegh */
    uint32_t reg_mie;  /* mie */
    uint32_t reg_mieh;  /* mieh */
    uint32_t reg_mimpid;  /* mimpid */
    uint32_t reg_minstret;  /* minstret */
    uint32_t reg_minstretcfg;  /* minstretcfg */
    uint32_t reg_minstretcfgh;  /* minstretcfgh */
    uint32_t reg_minstreth;  /* minstreth */
    uint32_t reg_mip;  /* mip */
    uint32_t reg_miph;  /* miph */
    uint32_t reg_mireg;  /* mireg */
    uint32_t reg_mireg2;  /* mireg2 */
    uint32_t reg_mireg3;  /* mireg3 */
    uint32_t reg_mireg4;  /* mireg4 */
    uint32_t reg_mireg5;  /* mireg5 */
    uint32_t reg_mireg6;  /* mireg6 */
    uint32_t reg_misa;  /* misa */
    uint32_t reg_miselect;  /* miselect */
    uint32_t reg_mncause;  /* mncause */
    uint32_t reg_mnepc;  /* mnepc */
    uint32_t reg_mnscratch;  /* mnscratch */
    uint32_t reg_mnstatus;  /* mnstatus */
    uint32_t reg_mscontext;  /* mscontext */
    uint32_t reg_mscratch;  /* mscratch */
    uint32_t reg_mseccfg;  /* mseccfg */
    uint32_t reg_mseccfgh;  /* mseccfgh */
    uint32_t reg_mstateen0;  /* mstateen0 */
    uint32_t reg_mstateen0h;  /* mstateen0h */
    uint32_t reg_mstateen1;  /* mstateen1 */
    uint32_t reg_mstateen1h;  /* mstateen1h */
    uint32_t reg_mstateen2;  /* mstateen2 */
    uint32_t reg_mstateen2h;  /* mstateen2h */
    uint32_t reg_mstateen3;  /* mstateen3 */
    uint32_t reg_mstateen3h;  /* mstateen3h */
    uint32_t reg_mstatus;  /* mstatus */
    uint32_t reg_mstatush;  /* mstatush */
    uint32_t reg_mtinst;  /* mtinst */
    uint32_t reg_mtopei;  /* mtopei */
    uint32_t reg_mtopi;  /* mtopi */
    uint32_t reg_mtval;  /* mtval */
    uint32_t reg_mtval2;  /* mtval2 */
    uint32_t reg_mtvec;  /* mtvec */
    uint32_t reg_mvendorid;  /* mvendorid */
    uint32_t reg_mvien;  /* mvien */
    uint32_t reg_mvienh;  /* mvienh */
    uint32_t reg_mvip;  /* mvip */
    uint32_t reg_mviph;  /* mviph */
    uint32_t reg_pmpaddr0;  /* pmpaddr0 */
    uint32_t reg_pmpaddr1;  /* pmpaddr1 */
    uint32_t reg_pmpaddr10;  /* pmpaddr10 */
    uint32_t reg_pmpaddr11;  /* pmpaddr11 */
    uint32_t reg_pmpaddr12;  /* pmpaddr12 */
    uint32_t reg_pmpaddr13;  /* pmpaddr13 */
    uint32_t reg_pmpaddr14;  /* pmpaddr14 */
    uint32_t reg_pmpaddr15;  /* pmpaddr15 */
    uint32_t reg_pmpaddr16;  /* pmpaddr16 */
    uint32_t reg_pmpaddr17;  /* pmpaddr17 */
    uint32_t reg_pmpaddr18;  /* pmpaddr18 */
    uint32_t reg_pmpaddr19;  /* pmpaddr19 */
    uint32_t reg_pmpaddr2;  /* pmpaddr2 */
    uint32_t reg_pmpaddr20;  /* pmpaddr20 */
    uint32_t reg_pmpaddr21;  /* pmpaddr21 */
    uint32_t reg_pmpaddr22;  /* pmpaddr22 */
    uint32_t reg_pmpaddr23;  /* pmpaddr23 */
    uint32_t reg_pmpaddr24;  /* pmpaddr24 */
    uint32_t reg_pmpaddr25;  /* pmpaddr25 */
    uint32_t reg_pmpaddr26;  /* pmpaddr26 */
    uint32_t reg_pmpaddr27;  /* pmpaddr27 */
    uint32_t reg_pmpaddr28;  /* pmpaddr28 */
    uint32_t reg_pmpaddr29;  /* pmpaddr29 */
    uint32_t reg_pmpaddr3;  /* pmpaddr3 */
    uint32_t reg_pmpaddr30;  /* pmpaddr30 */
    uint32_t reg_pmpaddr31;  /* pmpaddr31 */
    uint32_t reg_pmpaddr32;  /* pmpaddr32 */
    uint32_t reg_pmpaddr33;  /* pmpaddr33 */
    uint32_t reg_pmpaddr34;  /* pmpaddr34 */
    uint32_t reg_pmpaddr35;  /* pmpaddr35 */
    uint32_t reg_pmpaddr36;  /* pmpaddr36 */
    uint32_t reg_pmpaddr37;  /* pmpaddr37 */
    uint32_t reg_pmpaddr38;  /* pmpaddr38 */
    uint32_t reg_pmpaddr39;  /* pmpaddr39 */
    uint32_t reg_pmpaddr4;  /* pmpaddr4 */
    uint32_t reg_pmpaddr40;  /* pmpaddr40 */
    uint32_t reg_pmpaddr41;  /* pmpaddr41 */
    uint32_t reg_pmpaddr42;  /* pmpaddr42 */
    uint32_t reg_pmpaddr43;  /* pmpaddr43 */
    uint32_t reg_pmpaddr44;  /* pmpaddr44 */
    uint32_t reg_pmpaddr45;  /* pmpaddr45 */
    uint32_t reg_pmpaddr46;  /* pmpaddr46 */
    uint32_t reg_pmpaddr47;  /* pmpaddr47 */
    uint32_t reg_pmpaddr48;  /* pmpaddr48 */
    uint32_t reg_pmpaddr49;  /* pmpaddr49 */
    uint32_t reg_pmpaddr5;  /* pmpaddr5 */
    uint32_t reg_pmpaddr50;  /* pmpaddr50 */
    uint32_t reg_pmpaddr51;  /* pmpaddr51 */
    uint32_t reg_pmpaddr52;  /* pmpaddr52 */
    uint32_t reg_pmpaddr53;  /* pmpaddr53 */
    uint32_t reg_pmpaddr54;  /* pmpaddr54 */
    uint32_t reg_pmpaddr55;  /* pmpaddr55 */
    uint32_t reg_pmpaddr56;  /* pmpaddr56 */
    uint32_t reg_pmpaddr57;  /* pmpaddr57 */
    uint32_t reg_pmpaddr58;  /* pmpaddr58 */
    uint32_t reg_pmpaddr59;  /* pmpaddr59 */
    uint32_t reg_pmpaddr6;  /* pmpaddr6 */
    uint32_t reg_pmpaddr60;  /* pmpaddr60 */
    uint32_t reg_pmpaddr61;  /* pmpaddr61 */
    uint32_t reg_pmpaddr62;  /* pmpaddr62 */
    uint32_t reg_pmpaddr63;  /* pmpaddr63 */
    uint32_t reg_pmpaddr7;  /* pmpaddr7 */
    uint32_t reg_pmpaddr8;  /* pmpaddr8 */
    uint32_t reg_pmpaddr9;  /* pmpaddr9 */
    uint32_t reg_pmpcfg0;  /* pmpcfg0 */
    uint32_t reg_pmpcfg1;  /* pmpcfg1 */
    uint32_t reg_pmpcfg10;  /* pmpcfg10 */
    uint32_t reg_pmpcfg11;  /* pmpcfg11 */
    uint32_t reg_pmpcfg12;  /* pmpcfg12 */
    uint32_t reg_pmpcfg13;  /* pmpcfg13 */
    uint32_t reg_pmpcfg14;  /* pmpcfg14 */
    uint32_t reg_pmpcfg15;  /* pmpcfg15 */
    uint32_t reg_pmpcfg2;  /* pmpcfg2 */
    uint32_t reg_pmpcfg3;  /* pmpcfg3 */
    uint32_t reg_pmpcfg4;  /* pmpcfg4 */
    uint32_t reg_pmpcfg5;  /* pmpcfg5 */
    uint32_t reg_pmpcfg6;  /* pmpcfg6 */
    uint32_t reg_pmpcfg7;  /* pmpcfg7 */
    uint32_t reg_pmpcfg8;  /* pmpcfg8 */
    uint32_t reg_pmpcfg9;  /* pmpcfg9 */
    uint32_t reg_priv;  /* priv */
    uint32_t reg_satp;  /* satp */
    uint32_t reg_scause;  /* scause */
    uint32_t reg_scontext;  /* scontext */
    uint32_t reg_scounteren;  /* scounteren */
    uint32_t reg_scountinhibit;  /* scountinhibit */
    uint32_t reg_scountovf;  /* scountovf */
    uint32_t reg_sctrctl;  /* sctrctl */
    uint32_t reg_sctrdepth;  /* sctrdepth */
    uint32_t reg_sctrstatus;  /* sctrstatus */
    uint32_t reg_seed;  /* seed */
    uint32_t reg_senvcfg;  /* senvcfg */
    uint32_t reg_sepc;  /* sepc */
    uint32_t reg_sie;  /* sie */
    uint32_t reg_sieh;  /* sieh */
    uint32_t reg_sip;  /* sip */
    uint32_t reg_siph;  /* siph */
    uint32_t reg_sireg;  /* sireg */
    uint32_t reg_sireg2;  /* sireg2 */
    uint32_t reg_sireg3;  /* sireg3 */
    uint32_t reg_sireg4;  /* sireg4 */
    uint32_t reg_sireg5;  /* sireg5 */
    uint32_t reg_sireg6;  /* sireg6 */
    uint32_t reg_siselect;  /* siselect */
    uint32_t reg_srmcfg;  /* srmcfg */
    uint32_t reg_sscratch;  /* sscratch */
    uint32_t reg_ssp;  /* ssp */
    uint32_t reg_sstateen0;  /* sstateen0 */
    uint32_t reg_sstateen1;  /* sstateen1 */
    uint32_t reg_sstateen2;  /* sstateen2 */
    uint32_t reg_sstateen3;  /* sstateen3 */
    uint32_t reg_sstatus;  /* sstatus */
    uint32_t reg_stimecmp;  /* stimecmp */
    uint32_t reg_stimecmph;  /* stimecmph */
    uint32_t reg_stopei;  /* stopei */
    uint32_t reg_stopi;  /* stopi */
    uint32_t reg_stval;  /* stval */
    uint32_t reg_stvec;  /* stvec */
    uint32_t reg_tcontrol;  /* tcontrol */
    uint32_t reg_tdata1;  /* tdata1 */
    uint32_t reg_tdata2;  /* tdata2 */
    uint32_t reg_tdata3;  /* tdata3 */
    uint32_t reg_time;  /* time */
    uint32_t reg_timeh;  /* timeh */
    uint32_t reg_tinfo;  /* tinfo */
    uint32_t reg_tselect;  /* tselect */
    uint32_t reg_vcsr;  /* vcsr */
    uint32_t reg_vl;  /* vl */
    uint32_t reg_vlenb;  /* vlenb */
    uint32_t reg_vsatp;  /* vsatp */
    uint32_t reg_vscause;  /* vscause */
    uint32_t reg_vsctrctl;  /* vsctrctl */
    uint32_t reg_vsepc;  /* vsepc */
    uint32_t reg_vsie;  /* vsie */
    uint32_t reg_vsieh;  /* vsieh */
    uint32_t reg_vsip;  /* vsip */
    uint32_t reg_vsiph;  /* vsiph */
    uint32_t reg_vsireg;  /* vsireg */
    uint32_t reg_vsireg2;  /* vsireg2 */
    uint32_t reg_vsireg3;  /* vsireg3 */
    uint32_t reg_vsireg4;  /* vsireg4 */
    uint32_t reg_vsireg5;  /* vsireg5 */
    uint32_t reg_vsireg6;  /* vsireg6 */
    uint32_t reg_vsiselect;  /* vsiselect */
    uint32_t reg_vsscratch;  /* vsscratch */
    uint32_t reg_vsstatus;  /* vsstatus */
    uint32_t reg_vstart;  /* vstart */
    uint32_t reg_vstimecmp;  /* vstimecmp */
    uint32_t reg_vstimecmph;  /* vstimecmph */
    uint32_t reg_vstopei;  /* vstopei */
    uint32_t reg_vstopi;  /* vstopi */
    uint32_t reg_vstval;  /* vstval */
    uint32_t reg_vstvec;  /* vstvec */
    uint32_t reg_vtype;  /* vtype */
    uint32_t reg_vxrm;  /* vxrm */
    uint32_t reg_vxsat;  /* vxsat */
    uint32_t fault;     /* a data exception's address */
    uint32_t irq_taken;   /* the exception being taken is an interrupt */
    uint32_t irq_number;  /* and the number it saves */

    /* ***** Fields up to here are cleared by a reset. ***** */

    CPU_COMMON
    uint32_t reset_pc;     /* the PC after reset: the board's */
};

void riscva_update_irq(CPUArchState *env);

static inline void riscva_put_cycle(CPUArchState *env, uint32_t value)
{
    env->reg_cycle = value;
}

static inline void riscva_put_cycleh(CPUArchState *env, uint32_t value)
{
    env->reg_cycleh = value;
}

static inline void riscva_put_dcsr(CPUArchState *env, uint32_t value)
{
    env->reg_dcsr = value;
}

static inline void riscva_put_dpc(CPUArchState *env, uint32_t value)
{
    env->reg_dpc = value;
}

static inline void riscva_put_dscratch(CPUArchState *env, uint32_t value)
{
    env->reg_dscratch = value;
}

static inline void riscva_put_dscratch0(CPUArchState *env, uint32_t value)
{
    env->reg_dscratch0 = value;
}

static inline void riscva_put_dscratch1(CPUArchState *env, uint32_t value)
{
    env->reg_dscratch1 = value;
}

static inline void riscva_put_fcsr(CPUArchState *env, uint32_t value)
{
    env->reg_fcsr = value;
}

static inline void riscva_put_fflags(CPUArchState *env, uint32_t value)
{
    env->reg_fflags = value;
}

static inline void riscva_put_frm(CPUArchState *env, uint32_t value)
{
    env->reg_frm = value;
}

static inline void riscva_put_hcontext(CPUArchState *env, uint32_t value)
{
    env->reg_hcontext = value;
}

static inline void riscva_put_hcounteren(CPUArchState *env, uint32_t value)
{
    env->reg_hcounteren = value;
}

static inline void riscva_put_hedeleg(CPUArchState *env, uint32_t value)
{
    env->reg_hedeleg = value;
}

static inline void riscva_put_hedelegh(CPUArchState *env, uint32_t value)
{
    env->reg_hedelegh = value;
}

static inline void riscva_put_henvcfg(CPUArchState *env, uint32_t value)
{
    env->reg_henvcfg = value;
}

static inline void riscva_put_henvcfgh(CPUArchState *env, uint32_t value)
{
    env->reg_henvcfgh = value;
}

static inline void riscva_put_hgatp(CPUArchState *env, uint32_t value)
{
    env->reg_hgatp = value;
}

static inline void riscva_put_hgeie(CPUArchState *env, uint32_t value)
{
    env->reg_hgeie = value;
}

static inline void riscva_put_hgeip(CPUArchState *env, uint32_t value)
{
    env->reg_hgeip = value;
}

static inline void riscva_put_hideleg(CPUArchState *env, uint32_t value)
{
    env->reg_hideleg = value;
}

static inline void riscva_put_hidelegh(CPUArchState *env, uint32_t value)
{
    env->reg_hidelegh = value;
}

static inline void riscva_put_hie(CPUArchState *env, uint32_t value)
{
    env->reg_hie = value;
}

static inline void riscva_put_hip(CPUArchState *env, uint32_t value)
{
    env->reg_hip = value;
}

static inline void riscva_put_hpmcounter10(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter10 = value;
}

static inline void riscva_put_hpmcounter10h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter10h = value;
}

static inline void riscva_put_hpmcounter11(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter11 = value;
}

static inline void riscva_put_hpmcounter11h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter11h = value;
}

static inline void riscva_put_hpmcounter12(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter12 = value;
}

static inline void riscva_put_hpmcounter12h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter12h = value;
}

static inline void riscva_put_hpmcounter13(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter13 = value;
}

static inline void riscva_put_hpmcounter13h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter13h = value;
}

static inline void riscva_put_hpmcounter14(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter14 = value;
}

static inline void riscva_put_hpmcounter14h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter14h = value;
}

static inline void riscva_put_hpmcounter15(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter15 = value;
}

static inline void riscva_put_hpmcounter15h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter15h = value;
}

static inline void riscva_put_hpmcounter16(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter16 = value;
}

static inline void riscva_put_hpmcounter16h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter16h = value;
}

static inline void riscva_put_hpmcounter17(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter17 = value;
}

static inline void riscva_put_hpmcounter17h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter17h = value;
}

static inline void riscva_put_hpmcounter18(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter18 = value;
}

static inline void riscva_put_hpmcounter18h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter18h = value;
}

static inline void riscva_put_hpmcounter19(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter19 = value;
}

static inline void riscva_put_hpmcounter19h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter19h = value;
}

static inline void riscva_put_hpmcounter20(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter20 = value;
}

static inline void riscva_put_hpmcounter20h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter20h = value;
}

static inline void riscva_put_hpmcounter21(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter21 = value;
}

static inline void riscva_put_hpmcounter21h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter21h = value;
}

static inline void riscva_put_hpmcounter22(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter22 = value;
}

static inline void riscva_put_hpmcounter22h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter22h = value;
}

static inline void riscva_put_hpmcounter23(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter23 = value;
}

static inline void riscva_put_hpmcounter23h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter23h = value;
}

static inline void riscva_put_hpmcounter24(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter24 = value;
}

static inline void riscva_put_hpmcounter24h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter24h = value;
}

static inline void riscva_put_hpmcounter25(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter25 = value;
}

static inline void riscva_put_hpmcounter25h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter25h = value;
}

static inline void riscva_put_hpmcounter26(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter26 = value;
}

static inline void riscva_put_hpmcounter26h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter26h = value;
}

static inline void riscva_put_hpmcounter27(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter27 = value;
}

static inline void riscva_put_hpmcounter27h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter27h = value;
}

static inline void riscva_put_hpmcounter28(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter28 = value;
}

static inline void riscva_put_hpmcounter28h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter28h = value;
}

static inline void riscva_put_hpmcounter29(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter29 = value;
}

static inline void riscva_put_hpmcounter29h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter29h = value;
}

static inline void riscva_put_hpmcounter3(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter3 = value;
}

static inline void riscva_put_hpmcounter30(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter30 = value;
}

static inline void riscva_put_hpmcounter30h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter30h = value;
}

static inline void riscva_put_hpmcounter31(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter31 = value;
}

static inline void riscva_put_hpmcounter31h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter31h = value;
}

static inline void riscva_put_hpmcounter3h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter3h = value;
}

static inline void riscva_put_hpmcounter4(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter4 = value;
}

static inline void riscva_put_hpmcounter4h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter4h = value;
}

static inline void riscva_put_hpmcounter5(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter5 = value;
}

static inline void riscva_put_hpmcounter5h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter5h = value;
}

static inline void riscva_put_hpmcounter6(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter6 = value;
}

static inline void riscva_put_hpmcounter6h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter6h = value;
}

static inline void riscva_put_hpmcounter7(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter7 = value;
}

static inline void riscva_put_hpmcounter7h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter7h = value;
}

static inline void riscva_put_hpmcounter8(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter8 = value;
}

static inline void riscva_put_hpmcounter8h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter8h = value;
}

static inline void riscva_put_hpmcounter9(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter9 = value;
}

static inline void riscva_put_hpmcounter9h(CPUArchState *env, uint32_t value)
{
    env->reg_hpmcounter9h = value;
}

static inline void riscva_put_hstateen0(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen0 = value;
}

static inline void riscva_put_hstateen0h(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen0h = value;
}

static inline void riscva_put_hstateen1(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen1 = value;
}

static inline void riscva_put_hstateen1h(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen1h = value;
}

static inline void riscva_put_hstateen2(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen2 = value;
}

static inline void riscva_put_hstateen2h(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen2h = value;
}

static inline void riscva_put_hstateen3(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen3 = value;
}

static inline void riscva_put_hstateen3h(CPUArchState *env, uint32_t value)
{
    env->reg_hstateen3h = value;
}

static inline void riscva_put_hstatus(CPUArchState *env, uint32_t value)
{
    env->reg_hstatus = value;
}

static inline void riscva_put_htimedelta(CPUArchState *env, uint32_t value)
{
    env->reg_htimedelta = value;
}

static inline void riscva_put_htimedeltah(CPUArchState *env, uint32_t value)
{
    env->reg_htimedeltah = value;
}

static inline void riscva_put_htinst(CPUArchState *env, uint32_t value)
{
    env->reg_htinst = value;
}

static inline void riscva_put_htval(CPUArchState *env, uint32_t value)
{
    env->reg_htval = value;
}

static inline void riscva_put_hvictl(CPUArchState *env, uint32_t value)
{
    env->reg_hvictl = value;
}

static inline void riscva_put_hvien(CPUArchState *env, uint32_t value)
{
    env->reg_hvien = value;
}

static inline void riscva_put_hvienh(CPUArchState *env, uint32_t value)
{
    env->reg_hvienh = value;
}

static inline void riscva_put_hvip(CPUArchState *env, uint32_t value)
{
    env->reg_hvip = value;
}

static inline void riscva_put_hviph(CPUArchState *env, uint32_t value)
{
    env->reg_hviph = value;
}

static inline void riscva_put_hviprio1(CPUArchState *env, uint32_t value)
{
    env->reg_hviprio1 = value;
}

static inline void riscva_put_hviprio1h(CPUArchState *env, uint32_t value)
{
    env->reg_hviprio1h = value;
}

static inline void riscva_put_hviprio2(CPUArchState *env, uint32_t value)
{
    env->reg_hviprio2 = value;
}

static inline void riscva_put_hviprio2h(CPUArchState *env, uint32_t value)
{
    env->reg_hviprio2h = value;
}

static inline void riscva_put_instret(CPUArchState *env, uint32_t value)
{
    env->reg_instret = value;
}

static inline void riscva_put_instreth(CPUArchState *env, uint32_t value)
{
    env->reg_instreth = value;
}

static inline void riscva_put_jvt(CPUArchState *env, uint32_t value)
{
    env->reg_jvt = value;
}

static inline void riscva_put_marchid(CPUArchState *env, uint32_t value)
{
    env->reg_marchid = value;
}

static inline void riscva_put_mcause(CPUArchState *env, uint32_t value)
{
    env->reg_mcause = value;
}

static inline void riscva_put_mconfigptr(CPUArchState *env, uint32_t value)
{
    env->reg_mconfigptr = value;
}

static inline void riscva_put_mcontext(CPUArchState *env, uint32_t value)
{
    env->reg_mcontext = value;
}

static inline void riscva_put_mcounteren(CPUArchState *env, uint32_t value)
{
    env->reg_mcounteren = value;
}

static inline void riscva_put_mcountinhibit(CPUArchState *env, uint32_t value)
{
    env->reg_mcountinhibit = value;
}

static inline void riscva_put_mctrctl(CPUArchState *env, uint32_t value)
{
    env->reg_mctrctl = value;
}

static inline void riscva_put_mcycle(CPUArchState *env, uint32_t value)
{
    env->reg_mcycle = value;
}

static inline void riscva_put_mcyclecfg(CPUArchState *env, uint32_t value)
{
    env->reg_mcyclecfg = value;
}

static inline void riscva_put_mcyclecfgh(CPUArchState *env, uint32_t value)
{
    env->reg_mcyclecfgh = value;
}

static inline void riscva_put_mcycleh(CPUArchState *env, uint32_t value)
{
    env->reg_mcycleh = value;
}

static inline void riscva_put_medeleg(CPUArchState *env, uint32_t value)
{
    env->reg_medeleg = value;
}

static inline void riscva_put_medelegh(CPUArchState *env, uint32_t value)
{
    env->reg_medelegh = value;
}

static inline void riscva_put_menvcfg(CPUArchState *env, uint32_t value)
{
    env->reg_menvcfg = value;
}

static inline void riscva_put_menvcfgh(CPUArchState *env, uint32_t value)
{
    env->reg_menvcfgh = value;
}

static inline void riscva_put_mepc(CPUArchState *env, uint32_t value)
{
    env->reg_mepc = value;
}

static inline void riscva_put_mhartid(CPUArchState *env, uint32_t value)
{
    env->reg_mhartid = value;
}

static inline void riscva_put_mhpmcounter10(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter10 = value;
}

static inline void riscva_put_mhpmcounter10h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter10h = value;
}

static inline void riscva_put_mhpmcounter11(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter11 = value;
}

static inline void riscva_put_mhpmcounter11h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter11h = value;
}

static inline void riscva_put_mhpmcounter12(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter12 = value;
}

static inline void riscva_put_mhpmcounter12h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter12h = value;
}

static inline void riscva_put_mhpmcounter13(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter13 = value;
}

static inline void riscva_put_mhpmcounter13h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter13h = value;
}

static inline void riscva_put_mhpmcounter14(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter14 = value;
}

static inline void riscva_put_mhpmcounter14h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter14h = value;
}

static inline void riscva_put_mhpmcounter15(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter15 = value;
}

static inline void riscva_put_mhpmcounter15h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter15h = value;
}

static inline void riscva_put_mhpmcounter16(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter16 = value;
}

static inline void riscva_put_mhpmcounter16h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter16h = value;
}

static inline void riscva_put_mhpmcounter17(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter17 = value;
}

static inline void riscva_put_mhpmcounter17h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter17h = value;
}

static inline void riscva_put_mhpmcounter18(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter18 = value;
}

static inline void riscva_put_mhpmcounter18h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter18h = value;
}

static inline void riscva_put_mhpmcounter19(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter19 = value;
}

static inline void riscva_put_mhpmcounter19h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter19h = value;
}

static inline void riscva_put_mhpmcounter20(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter20 = value;
}

static inline void riscva_put_mhpmcounter20h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter20h = value;
}

static inline void riscva_put_mhpmcounter21(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter21 = value;
}

static inline void riscva_put_mhpmcounter21h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter21h = value;
}

static inline void riscva_put_mhpmcounter22(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter22 = value;
}

static inline void riscva_put_mhpmcounter22h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter22h = value;
}

static inline void riscva_put_mhpmcounter23(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter23 = value;
}

static inline void riscva_put_mhpmcounter23h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter23h = value;
}

static inline void riscva_put_mhpmcounter24(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter24 = value;
}

static inline void riscva_put_mhpmcounter24h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter24h = value;
}

static inline void riscva_put_mhpmcounter25(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter25 = value;
}

static inline void riscva_put_mhpmcounter25h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter25h = value;
}

static inline void riscva_put_mhpmcounter26(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter26 = value;
}

static inline void riscva_put_mhpmcounter26h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter26h = value;
}

static inline void riscva_put_mhpmcounter27(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter27 = value;
}

static inline void riscva_put_mhpmcounter27h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter27h = value;
}

static inline void riscva_put_mhpmcounter28(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter28 = value;
}

static inline void riscva_put_mhpmcounter28h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter28h = value;
}

static inline void riscva_put_mhpmcounter29(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter29 = value;
}

static inline void riscva_put_mhpmcounter29h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter29h = value;
}

static inline void riscva_put_mhpmcounter3(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter3 = value;
}

static inline void riscva_put_mhpmcounter30(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter30 = value;
}

static inline void riscva_put_mhpmcounter30h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter30h = value;
}

static inline void riscva_put_mhpmcounter31(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter31 = value;
}

static inline void riscva_put_mhpmcounter31h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter31h = value;
}

static inline void riscva_put_mhpmcounter3h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter3h = value;
}

static inline void riscva_put_mhpmcounter4(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter4 = value;
}

static inline void riscva_put_mhpmcounter4h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter4h = value;
}

static inline void riscva_put_mhpmcounter5(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter5 = value;
}

static inline void riscva_put_mhpmcounter5h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter5h = value;
}

static inline void riscva_put_mhpmcounter6(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter6 = value;
}

static inline void riscva_put_mhpmcounter6h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter6h = value;
}

static inline void riscva_put_mhpmcounter7(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter7 = value;
}

static inline void riscva_put_mhpmcounter7h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter7h = value;
}

static inline void riscva_put_mhpmcounter8(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter8 = value;
}

static inline void riscva_put_mhpmcounter8h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter8h = value;
}

static inline void riscva_put_mhpmcounter9(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter9 = value;
}

static inline void riscva_put_mhpmcounter9h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmcounter9h = value;
}

static inline void riscva_put_mhpmevent10(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent10 = value;
}

static inline void riscva_put_mhpmevent10h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent10h = value;
}

static inline void riscva_put_mhpmevent11(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent11 = value;
}

static inline void riscva_put_mhpmevent11h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent11h = value;
}

static inline void riscva_put_mhpmevent12(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent12 = value;
}

static inline void riscva_put_mhpmevent12h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent12h = value;
}

static inline void riscva_put_mhpmevent13(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent13 = value;
}

static inline void riscva_put_mhpmevent13h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent13h = value;
}

static inline void riscva_put_mhpmevent14(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent14 = value;
}

static inline void riscva_put_mhpmevent14h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent14h = value;
}

static inline void riscva_put_mhpmevent15(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent15 = value;
}

static inline void riscva_put_mhpmevent15h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent15h = value;
}

static inline void riscva_put_mhpmevent16(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent16 = value;
}

static inline void riscva_put_mhpmevent16h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent16h = value;
}

static inline void riscva_put_mhpmevent17(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent17 = value;
}

static inline void riscva_put_mhpmevent17h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent17h = value;
}

static inline void riscva_put_mhpmevent18(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent18 = value;
}

static inline void riscva_put_mhpmevent18h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent18h = value;
}

static inline void riscva_put_mhpmevent19(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent19 = value;
}

static inline void riscva_put_mhpmevent19h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent19h = value;
}

static inline void riscva_put_mhpmevent20(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent20 = value;
}

static inline void riscva_put_mhpmevent20h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent20h = value;
}

static inline void riscva_put_mhpmevent21(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent21 = value;
}

static inline void riscva_put_mhpmevent21h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent21h = value;
}

static inline void riscva_put_mhpmevent22(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent22 = value;
}

static inline void riscva_put_mhpmevent22h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent22h = value;
}

static inline void riscva_put_mhpmevent23(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent23 = value;
}

static inline void riscva_put_mhpmevent23h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent23h = value;
}

static inline void riscva_put_mhpmevent24(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent24 = value;
}

static inline void riscva_put_mhpmevent24h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent24h = value;
}

static inline void riscva_put_mhpmevent25(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent25 = value;
}

static inline void riscva_put_mhpmevent25h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent25h = value;
}

static inline void riscva_put_mhpmevent26(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent26 = value;
}

static inline void riscva_put_mhpmevent26h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent26h = value;
}

static inline void riscva_put_mhpmevent27(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent27 = value;
}

static inline void riscva_put_mhpmevent27h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent27h = value;
}

static inline void riscva_put_mhpmevent28(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent28 = value;
}

static inline void riscva_put_mhpmevent28h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent28h = value;
}

static inline void riscva_put_mhpmevent29(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent29 = value;
}

static inline void riscva_put_mhpmevent29h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent29h = value;
}

static inline void riscva_put_mhpmevent3(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent3 = value;
}

static inline void riscva_put_mhpmevent30(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent30 = value;
}

static inline void riscva_put_mhpmevent30h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent30h = value;
}

static inline void riscva_put_mhpmevent31(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent31 = value;
}

static inline void riscva_put_mhpmevent31h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent31h = value;
}

static inline void riscva_put_mhpmevent3h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent3h = value;
}

static inline void riscva_put_mhpmevent4(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent4 = value;
}

static inline void riscva_put_mhpmevent4h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent4h = value;
}

static inline void riscva_put_mhpmevent5(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent5 = value;
}

static inline void riscva_put_mhpmevent5h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent5h = value;
}

static inline void riscva_put_mhpmevent6(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent6 = value;
}

static inline void riscva_put_mhpmevent6h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent6h = value;
}

static inline void riscva_put_mhpmevent7(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent7 = value;
}

static inline void riscva_put_mhpmevent7h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent7h = value;
}

static inline void riscva_put_mhpmevent8(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent8 = value;
}

static inline void riscva_put_mhpmevent8h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent8h = value;
}

static inline void riscva_put_mhpmevent9(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent9 = value;
}

static inline void riscva_put_mhpmevent9h(CPUArchState *env, uint32_t value)
{
    env->reg_mhpmevent9h = value;
}

static inline void riscva_put_mideleg(CPUArchState *env, uint32_t value)
{
    env->reg_mideleg = value;
}

static inline void riscva_put_midelegh(CPUArchState *env, uint32_t value)
{
    env->reg_midelegh = value;
}

static inline void riscva_put_mie(CPUArchState *env, uint32_t value)
{
    env->reg_mie = value;
}

static inline void riscva_put_mieh(CPUArchState *env, uint32_t value)
{
    env->reg_mieh = value;
}

static inline void riscva_put_mimpid(CPUArchState *env, uint32_t value)
{
    env->reg_mimpid = value;
}

static inline void riscva_put_minstret(CPUArchState *env, uint32_t value)
{
    env->reg_minstret = value;
}

static inline void riscva_put_minstretcfg(CPUArchState *env, uint32_t value)
{
    env->reg_minstretcfg = value;
}

static inline void riscva_put_minstretcfgh(CPUArchState *env, uint32_t value)
{
    env->reg_minstretcfgh = value;
}

static inline void riscva_put_minstreth(CPUArchState *env, uint32_t value)
{
    env->reg_minstreth = value;
}

static inline void riscva_put_mip(CPUArchState *env, uint32_t value)
{
    value = (value & ~0x888u) | (env->reg_mip & 0x888u);
    env->reg_mip = value;
    riscva_update_irq(env);
}

static inline void riscva_put_miph(CPUArchState *env, uint32_t value)
{
    env->reg_miph = value;
}

static inline void riscva_put_mireg(CPUArchState *env, uint32_t value)
{
    env->reg_mireg = value;
}

static inline void riscva_put_mireg2(CPUArchState *env, uint32_t value)
{
    env->reg_mireg2 = value;
}

static inline void riscva_put_mireg3(CPUArchState *env, uint32_t value)
{
    env->reg_mireg3 = value;
}

static inline void riscva_put_mireg4(CPUArchState *env, uint32_t value)
{
    env->reg_mireg4 = value;
}

static inline void riscva_put_mireg5(CPUArchState *env, uint32_t value)
{
    env->reg_mireg5 = value;
}

static inline void riscva_put_mireg6(CPUArchState *env, uint32_t value)
{
    env->reg_mireg6 = value;
}

static inline void riscva_put_misa(CPUArchState *env, uint32_t value)
{
    /* read-only: a write leaves it unchanged */
}

static inline void riscva_put_miselect(CPUArchState *env, uint32_t value)
{
    env->reg_miselect = value;
}

static inline void riscva_put_mncause(CPUArchState *env, uint32_t value)
{
    env->reg_mncause = value;
}

static inline void riscva_put_mnepc(CPUArchState *env, uint32_t value)
{
    env->reg_mnepc = value;
}

static inline void riscva_put_mnscratch(CPUArchState *env, uint32_t value)
{
    env->reg_mnscratch = value;
}

static inline void riscva_put_mnstatus(CPUArchState *env, uint32_t value)
{
    env->reg_mnstatus = value;
}

static inline void riscva_put_mscontext(CPUArchState *env, uint32_t value)
{
    env->reg_mscontext = value;
}

static inline void riscva_put_mscratch(CPUArchState *env, uint32_t value)
{
    env->reg_mscratch = value;
}

static inline void riscva_put_mseccfg(CPUArchState *env, uint32_t value)
{
    env->reg_mseccfg = value;
}

static inline void riscva_put_mseccfgh(CPUArchState *env, uint32_t value)
{
    env->reg_mseccfgh = value;
}

static inline void riscva_put_mstateen0(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen0 = value;
}

static inline void riscva_put_mstateen0h(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen0h = value;
}

static inline void riscva_put_mstateen1(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen1 = value;
}

static inline void riscva_put_mstateen1h(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen1h = value;
}

static inline void riscva_put_mstateen2(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen2 = value;
}

static inline void riscva_put_mstateen2h(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen2h = value;
}

static inline void riscva_put_mstateen3(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen3 = value;
}

static inline void riscva_put_mstateen3h(CPUArchState *env, uint32_t value)
{
    env->reg_mstateen3h = value;
}

static inline void riscva_put_mstatus(CPUArchState *env, uint32_t value)
{
    switch ((value >> 11) & 0x3) { /* MPP */
    case 3: /* machine */
    case 1: /* supervisor */
    case 0: /* user */
        break;
    default:
        value = (value & ~0x1800u) | (env->reg_mstatus & 0x1800u);
        break;
    }
    env->reg_mstatus = value;
}

static inline void riscva_put_mstatush(CPUArchState *env, uint32_t value)
{
    env->reg_mstatush = value;
}

static inline void riscva_put_mtinst(CPUArchState *env, uint32_t value)
{
    env->reg_mtinst = value;
}

static inline void riscva_put_mtopei(CPUArchState *env, uint32_t value)
{
    env->reg_mtopei = value;
}

static inline void riscva_put_mtopi(CPUArchState *env, uint32_t value)
{
    env->reg_mtopi = value;
}

static inline void riscva_put_mtval(CPUArchState *env, uint32_t value)
{
    env->reg_mtval = value;
}

static inline void riscva_put_mtval2(CPUArchState *env, uint32_t value)
{
    env->reg_mtval2 = value;
}

static inline void riscva_put_mtvec(CPUArchState *env, uint32_t value)
{
    switch ((value >> 0) & 0x3) { /* MODE */
    case 0: /* direct */
    case 1: /* vectored */
        break;
    default:
        value = (value & ~0x3u) | (env->reg_mtvec & 0x3u);
        break;
    }
    env->reg_mtvec = value;
}

static inline void riscva_put_mvendorid(CPUArchState *env, uint32_t value)
{
    env->reg_mvendorid = value;
}

static inline void riscva_put_mvien(CPUArchState *env, uint32_t value)
{
    env->reg_mvien = value;
}

static inline void riscva_put_mvienh(CPUArchState *env, uint32_t value)
{
    env->reg_mvienh = value;
}

static inline void riscva_put_mvip(CPUArchState *env, uint32_t value)
{
    env->reg_mvip = value;
}

static inline void riscva_put_mviph(CPUArchState *env, uint32_t value)
{
    env->reg_mviph = value;
}

static inline void riscva_put_pmpaddr0(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr0 = value;
}

static inline void riscva_put_pmpaddr1(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr1 = value;
}

static inline void riscva_put_pmpaddr10(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr10 = value;
}

static inline void riscva_put_pmpaddr11(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr11 = value;
}

static inline void riscva_put_pmpaddr12(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr12 = value;
}

static inline void riscva_put_pmpaddr13(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr13 = value;
}

static inline void riscva_put_pmpaddr14(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr14 = value;
}

static inline void riscva_put_pmpaddr15(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr15 = value;
}

static inline void riscva_put_pmpaddr16(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr16 = value;
}

static inline void riscva_put_pmpaddr17(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr17 = value;
}

static inline void riscva_put_pmpaddr18(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr18 = value;
}

static inline void riscva_put_pmpaddr19(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr19 = value;
}

static inline void riscva_put_pmpaddr2(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr2 = value;
}

static inline void riscva_put_pmpaddr20(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr20 = value;
}

static inline void riscva_put_pmpaddr21(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr21 = value;
}

static inline void riscva_put_pmpaddr22(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr22 = value;
}

static inline void riscva_put_pmpaddr23(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr23 = value;
}

static inline void riscva_put_pmpaddr24(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr24 = value;
}

static inline void riscva_put_pmpaddr25(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr25 = value;
}

static inline void riscva_put_pmpaddr26(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr26 = value;
}

static inline void riscva_put_pmpaddr27(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr27 = value;
}

static inline void riscva_put_pmpaddr28(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr28 = value;
}

static inline void riscva_put_pmpaddr29(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr29 = value;
}

static inline void riscva_put_pmpaddr3(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr3 = value;
}

static inline void riscva_put_pmpaddr30(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr30 = value;
}

static inline void riscva_put_pmpaddr31(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr31 = value;
}

static inline void riscva_put_pmpaddr32(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr32 = value;
}

static inline void riscva_put_pmpaddr33(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr33 = value;
}

static inline void riscva_put_pmpaddr34(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr34 = value;
}

static inline void riscva_put_pmpaddr35(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr35 = value;
}

static inline void riscva_put_pmpaddr36(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr36 = value;
}

static inline void riscva_put_pmpaddr37(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr37 = value;
}

static inline void riscva_put_pmpaddr38(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr38 = value;
}

static inline void riscva_put_pmpaddr39(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr39 = value;
}

static inline void riscva_put_pmpaddr4(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr4 = value;
}

static inline void riscva_put_pmpaddr40(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr40 = value;
}

static inline void riscva_put_pmpaddr41(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr41 = value;
}

static inline void riscva_put_pmpaddr42(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr42 = value;
}

static inline void riscva_put_pmpaddr43(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr43 = value;
}

static inline void riscva_put_pmpaddr44(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr44 = value;
}

static inline void riscva_put_pmpaddr45(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr45 = value;
}

static inline void riscva_put_pmpaddr46(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr46 = value;
}

static inline void riscva_put_pmpaddr47(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr47 = value;
}

static inline void riscva_put_pmpaddr48(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr48 = value;
}

static inline void riscva_put_pmpaddr49(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr49 = value;
}

static inline void riscva_put_pmpaddr5(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr5 = value;
}

static inline void riscva_put_pmpaddr50(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr50 = value;
}

static inline void riscva_put_pmpaddr51(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr51 = value;
}

static inline void riscva_put_pmpaddr52(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr52 = value;
}

static inline void riscva_put_pmpaddr53(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr53 = value;
}

static inline void riscva_put_pmpaddr54(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr54 = value;
}

static inline void riscva_put_pmpaddr55(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr55 = value;
}

static inline void riscva_put_pmpaddr56(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr56 = value;
}

static inline void riscva_put_pmpaddr57(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr57 = value;
}

static inline void riscva_put_pmpaddr58(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr58 = value;
}

static inline void riscva_put_pmpaddr59(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr59 = value;
}

static inline void riscva_put_pmpaddr6(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr6 = value;
}

static inline void riscva_put_pmpaddr60(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr60 = value;
}

static inline void riscva_put_pmpaddr61(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr61 = value;
}

static inline void riscva_put_pmpaddr62(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr62 = value;
}

static inline void riscva_put_pmpaddr63(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr63 = value;
}

static inline void riscva_put_pmpaddr7(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr7 = value;
}

static inline void riscva_put_pmpaddr8(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr8 = value;
}

static inline void riscva_put_pmpaddr9(CPUArchState *env, uint32_t value)
{
    env->reg_pmpaddr9 = value;
}

static inline void riscva_put_pmpcfg0(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg0 = value;
}

static inline void riscva_put_pmpcfg1(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg1 = value;
}

static inline void riscva_put_pmpcfg10(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg10 = value;
}

static inline void riscva_put_pmpcfg11(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg11 = value;
}

static inline void riscva_put_pmpcfg12(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg12 = value;
}

static inline void riscva_put_pmpcfg13(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg13 = value;
}

static inline void riscva_put_pmpcfg14(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg14 = value;
}

static inline void riscva_put_pmpcfg15(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg15 = value;
}

static inline void riscva_put_pmpcfg2(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg2 = value;
}

static inline void riscva_put_pmpcfg3(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg3 = value;
}

static inline void riscva_put_pmpcfg4(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg4 = value;
}

static inline void riscva_put_pmpcfg5(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg5 = value;
}

static inline void riscva_put_pmpcfg6(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg6 = value;
}

static inline void riscva_put_pmpcfg7(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg7 = value;
}

static inline void riscva_put_pmpcfg8(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg8 = value;
}

static inline void riscva_put_pmpcfg9(CPUArchState *env, uint32_t value)
{
    env->reg_pmpcfg9 = value;
}

static inline void riscva_put_priv(CPUArchState *env, uint32_t value)
{
    env->reg_priv = value & 0x3;
}

static inline void riscva_put_satp(CPUArchState *env, uint32_t value)
{
    env->reg_satp = value;
}

static inline void riscva_put_scause(CPUArchState *env, uint32_t value)
{
    env->reg_scause = value;
}

static inline void riscva_put_scontext(CPUArchState *env, uint32_t value)
{
    env->reg_scontext = value;
}

static inline void riscva_put_scounteren(CPUArchState *env, uint32_t value)
{
    env->reg_scounteren = value;
}

static inline void riscva_put_scountinhibit(CPUArchState *env, uint32_t value)
{
    env->reg_scountinhibit = value;
}

static inline void riscva_put_scountovf(CPUArchState *env, uint32_t value)
{
    env->reg_scountovf = value;
}

static inline void riscva_put_sctrctl(CPUArchState *env, uint32_t value)
{
    env->reg_sctrctl = value;
}

static inline void riscva_put_sctrdepth(CPUArchState *env, uint32_t value)
{
    env->reg_sctrdepth = value;
}

static inline void riscva_put_sctrstatus(CPUArchState *env, uint32_t value)
{
    env->reg_sctrstatus = value;
}

static inline void riscva_put_seed(CPUArchState *env, uint32_t value)
{
    env->reg_seed = value;
}

static inline void riscva_put_senvcfg(CPUArchState *env, uint32_t value)
{
    env->reg_senvcfg = value;
}

static inline void riscva_put_sepc(CPUArchState *env, uint32_t value)
{
    env->reg_sepc = value;
}

static inline void riscva_put_sie(CPUArchState *env, uint32_t value)
{
    env->reg_sie = value;
}

static inline void riscva_put_sieh(CPUArchState *env, uint32_t value)
{
    env->reg_sieh = value;
}

static inline void riscva_put_sip(CPUArchState *env, uint32_t value)
{
    env->reg_sip = value;
}

static inline void riscva_put_siph(CPUArchState *env, uint32_t value)
{
    env->reg_siph = value;
}

static inline void riscva_put_sireg(CPUArchState *env, uint32_t value)
{
    env->reg_sireg = value;
}

static inline void riscva_put_sireg2(CPUArchState *env, uint32_t value)
{
    env->reg_sireg2 = value;
}

static inline void riscva_put_sireg3(CPUArchState *env, uint32_t value)
{
    env->reg_sireg3 = value;
}

static inline void riscva_put_sireg4(CPUArchState *env, uint32_t value)
{
    env->reg_sireg4 = value;
}

static inline void riscva_put_sireg5(CPUArchState *env, uint32_t value)
{
    env->reg_sireg5 = value;
}

static inline void riscva_put_sireg6(CPUArchState *env, uint32_t value)
{
    env->reg_sireg6 = value;
}

static inline void riscva_put_siselect(CPUArchState *env, uint32_t value)
{
    env->reg_siselect = value;
}

static inline void riscva_put_srmcfg(CPUArchState *env, uint32_t value)
{
    env->reg_srmcfg = value;
}

static inline void riscva_put_sscratch(CPUArchState *env, uint32_t value)
{
    env->reg_sscratch = value;
}

static inline void riscva_put_ssp(CPUArchState *env, uint32_t value)
{
    env->reg_ssp = value;
}

static inline void riscva_put_sstateen0(CPUArchState *env, uint32_t value)
{
    env->reg_sstateen0 = value;
}

static inline void riscva_put_sstateen1(CPUArchState *env, uint32_t value)
{
    env->reg_sstateen1 = value;
}

static inline void riscva_put_sstateen2(CPUArchState *env, uint32_t value)
{
    env->reg_sstateen2 = value;
}

static inline void riscva_put_sstateen3(CPUArchState *env, uint32_t value)
{
    env->reg_sstateen3 = value;
}

static inline void riscva_put_sstatus(CPUArchState *env, uint32_t value)
{
    env->reg_sstatus = value;
}

static inline void riscva_put_stimecmp(CPUArchState *env, uint32_t value)
{
    env->reg_stimecmp = value;
}

static inline void riscva_put_stimecmph(CPUArchState *env, uint32_t value)
{
    env->reg_stimecmph = value;
}

static inline void riscva_put_stopei(CPUArchState *env, uint32_t value)
{
    env->reg_stopei = value;
}

static inline void riscva_put_stopi(CPUArchState *env, uint32_t value)
{
    env->reg_stopi = value;
}

static inline void riscva_put_stval(CPUArchState *env, uint32_t value)
{
    env->reg_stval = value;
}

static inline void riscva_put_stvec(CPUArchState *env, uint32_t value)
{
    env->reg_stvec = value;
}

static inline void riscva_put_tcontrol(CPUArchState *env, uint32_t value)
{
    env->reg_tcontrol = value;
}

static inline void riscva_put_tdata1(CPUArchState *env, uint32_t value)
{
    env->reg_tdata1 = value;
}

static inline void riscva_put_tdata2(CPUArchState *env, uint32_t value)
{
    env->reg_tdata2 = value;
}

static inline void riscva_put_tdata3(CPUArchState *env, uint32_t value)
{
    env->reg_tdata3 = value;
}

static inline void riscva_put_time(CPUArchState *env, uint32_t value)
{
    env->reg_time = value;
}

static inline void riscva_put_timeh(CPUArchState *env, uint32_t value)
{
    env->reg_timeh = value;
}

static inline void riscva_put_tinfo(CPUArchState *env, uint32_t value)
{
    env->reg_tinfo = value;
}

static inline void riscva_put_tselect(CPUArchState *env, uint32_t value)
{
    env->reg_tselect = value;
}

static inline void riscva_put_vcsr(CPUArchState *env, uint32_t value)
{
    env->reg_vcsr = value;
}

static inline void riscva_put_vl(CPUArchState *env, uint32_t value)
{
    env->reg_vl = value;
}

static inline void riscva_put_vlenb(CPUArchState *env, uint32_t value)
{
    env->reg_vlenb = value;
}

static inline void riscva_put_vsatp(CPUArchState *env, uint32_t value)
{
    env->reg_vsatp = value;
}

static inline void riscva_put_vscause(CPUArchState *env, uint32_t value)
{
    env->reg_vscause = value;
}

static inline void riscva_put_vsctrctl(CPUArchState *env, uint32_t value)
{
    env->reg_vsctrctl = value;
}

static inline void riscva_put_vsepc(CPUArchState *env, uint32_t value)
{
    env->reg_vsepc = value;
}

static inline void riscva_put_vsie(CPUArchState *env, uint32_t value)
{
    env->reg_vsie = value;
}

static inline void riscva_put_vsieh(CPUArchState *env, uint32_t value)
{
    env->reg_vsieh = value;
}

static inline void riscva_put_vsip(CPUArchState *env, uint32_t value)
{
    env->reg_vsip = value;
}

static inline void riscva_put_vsiph(CPUArchState *env, uint32_t value)
{
    env->reg_vsiph = value;
}

static inline void riscva_put_vsireg(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg = value;
}

static inline void riscva_put_vsireg2(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg2 = value;
}

static inline void riscva_put_vsireg3(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg3 = value;
}

static inline void riscva_put_vsireg4(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg4 = value;
}

static inline void riscva_put_vsireg5(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg5 = value;
}

static inline void riscva_put_vsireg6(CPUArchState *env, uint32_t value)
{
    env->reg_vsireg6 = value;
}

static inline void riscva_put_vsiselect(CPUArchState *env, uint32_t value)
{
    env->reg_vsiselect = value;
}

static inline void riscva_put_vsscratch(CPUArchState *env, uint32_t value)
{
    env->reg_vsscratch = value;
}

static inline void riscva_put_vsstatus(CPUArchState *env, uint32_t value)
{
    env->reg_vsstatus = value;
}

static inline void riscva_put_vstart(CPUArchState *env, uint32_t value)
{
    env->reg_vstart = value;
}

static inline void riscva_put_vstimecmp(CPUArchState *env, uint32_t value)
{
    env->reg_vstimecmp = value;
}

static inline void riscva_put_vstimecmph(CPUArchState *env, uint32_t value)
{
    env->reg_vstimecmph = value;
}

static inline void riscva_put_vstopei(CPUArchState *env, uint32_t value)
{
    env->reg_vstopei = value;
}

static inline void riscva_put_vstopi(CPUArchState *env, uint32_t value)
{
    env->reg_vstopi = value;
}

static inline void riscva_put_vstval(CPUArchState *env, uint32_t value)
{
    env->reg_vstval = value;
}

static inline void riscva_put_vstvec(CPUArchState *env, uint32_t value)
{
    env->reg_vstvec = value;
}

static inline void riscva_put_vtype(CPUArchState *env, uint32_t value)
{
    env->reg_vtype = value;
}

static inline void riscva_put_vxrm(CPUArchState *env, uint32_t value)
{
    env->reg_vxrm = value;
}

static inline void riscva_put_vxsat(CPUArchState *env, uint32_t value)
{
    env->reg_vxsat = value;
}

/* The privilege mode: priv. */
static inline uint32_t riscva_mode(const CPUArchState *env)
{
    return env->reg_priv;
}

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

/*
 * The CPU's reset, interrupts and memory for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include <string.h>

#include "cpu.h"
#include "def-helper.h"
#include "cpu-common.h"
#include "exec-all.h"

void riscva_update_irq(CPUArchState *env)
{
    bool pending = false;

    pending = pending || ((env->reg_mip >> 11) & 0x1);
    pending = pending || ((env->reg_mip >> 3) & 0x1);
    pending = pending || ((env->reg_mip >> 7) & 0x1);
    pending = pending || ((env->reg_mip >> 9) & 0x1);
    pending = pending || ((env->reg_mip >> 1) & 0x1);
    pending = pending || ((env->reg_mip >> 5) & 0x1);
    if (pending) {
        set_interrupt_pending(env, CPU_INTERRUPT_HARD);
    } else {
        clear_interrupt_pending(env, CPU_INTERRUPT_HARD);
    }
}

static void riscva_cpu_do_interrupt(CPUState *cs);

static bool riscva_cpu_exec_interrupt(CPUState *cs, int request)
{
    CPUArchState *env = cs;

    if (!(request & CPU_INTERRUPT_HARD)) {
        return false;
    }
    if (((env->reg_mip >> 11) & 0x1) && ((env->reg_mie >> 11) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* machine_external */
        env->irq_taken = 1;
        env->irq_number = 11;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    if (((env->reg_mip >> 3) & 0x1) && ((env->reg_mie >> 3) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* machine_software */
        env->irq_taken = 1;
        env->irq_number = 3;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    if (((env->reg_mip >> 7) & 0x1) && ((env->reg_mie >> 7) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* machine_timer */
        env->irq_taken = 1;
        env->irq_number = 7;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    if (((env->reg_mip >> 9) & 0x1) && ((env->reg_mie >> 9) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* supervisor_external */
        env->irq_taken = 1;
        env->irq_number = 9;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    if (((env->reg_mip >> 1) & 0x1) && ((env->reg_mie >> 1) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* supervisor_software */
        env->irq_taken = 1;
        env->irq_number = 1;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    if (((env->reg_mip >> 5) & 0x1) && ((env->reg_mie >> 5) & 0x1) && (riscva_mode(env) < 3 || ((env->reg_mstatus >> 3) & 0x1))) { /* supervisor_timer */
        env->irq_taken = 1;
        env->irq_number = 5;
        cs->exception_index = RISCVA_EXCP_INTERRUPT;
        riscva_cpu_do_interrupt(cs);
        return true;
    }
    return false;
}

static void riscva_cpu_do_interrupt(CPUState *cs)
{
    CPUArchState *env = cs;
    bool has_address = false;
    uint32_t pc = env->pc;
    uint32_t address = 0;
    uint32_t number;
    uint32_t vector;

    switch (cs->exception_index) {
    case RISCVA_EXCP_INSTRUCTION_MISALIGNED:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 0;
        address = env->pc;
        has_address = true;
        break;
    case RISCVA_EXCP_INTERRUPT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = env->irq_number;
        has_address = true;
        break;
    case RISCVA_EXCP_SYSCALL:
        vector = env->reg_mtvec & 0xfffffffcu;
        switch (riscva_mode(env)) {
        case 3:
            number = 11;
            break;
        case 1:
            number = 9;
            break;
        case 0:
            number = 8;
            break;
        default:
            number = 0;
            break;
        }
        has_address = true;
        break;
    case RISCVA_EXCP_INSTRUCTION_ACCESS_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 1;
        address = env->pc;
        has_address = true;
        break;
    case RISCVA_EXCP_ILLEGAL_INSTRUCTION:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 2;
        address = ldl_code(env->pc);
        has_address = true;
        break;
    case RISCVA_EXCP_BREAKPOINT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 3;
        address = env->pc;
        has_address = true;
        break;
    case RISCVA_EXCP_LOAD_MISALIGNED:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 4;
        address = env->fault;
        has_address = true;
        break;
    case RISCVA_EXCP_LOAD_ACCESS_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 5;
        address = env->fault;
        has_address = true;
        break;
    case RISCVA_EXCP_STORE_MISALIGNED:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 6;
        address = env->fault;
        has_address = true;
        break;
    case RISCVA_EXCP_STORE_ACCESS_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 7;
        address = env->fault;
        has_address = true;
        break;
    case RISCVA_EXCP_INSTRUCTION_PAGE_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 12;
        address = env->pc;
        has_address = true;
        break;
    case RISCVA_EXCP_LOAD_PAGE_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 13;
        address = env->fault;
        has_address = true;
        break;
    case RISCVA_EXCP_STORE_PAGE_FAULT:
        vector = env->reg_mtvec & 0xfffffffcu;
        number = 15;
        address = env->fault;
        has_address = true;
        break;
    default:
        cs->exception_index = -1;
        return;
    }
    (void)number;
    uint32_t save_0 = number;
    uint32_t save_1 = env->irq_taken;
    uint32_t save_2 = pc;
    uint32_t save_3 = ((env->reg_mstatus >> 3) & 0x1);
    uint32_t save_4 = env->reg_priv;
    uint32_t save_5 = address;

    riscva_put_mcause(env, (env->reg_mcause & ~0x7fffffff) | ((save_0 & 0x7fffffff) << 0));
    riscva_put_mcause(env, (env->reg_mcause & ~0x80000000) | ((save_1 & 0x1) << 31));
    riscva_put_mepc(env, save_2);
    riscva_put_mstatus(env, (env->reg_mstatus & ~0x80) | ((save_3 & 0x1) << 7));
    riscva_put_mstatus(env, (env->reg_mstatus & ~0x1800) | ((save_4 & 0x3) << 11));
    if (has_address) {
        riscva_put_mtval(env, save_5);
    }
    riscva_put_mstatus(env, (env->reg_mstatus & ~0x8) | ((0x0u & 0x1) << 3));
    riscva_put_priv(env, 0x3u);
    env->pc = vector;
    env->delay = 0;
    env->irq_taken = 0;
    cs->exception_index = -1;
}

void do_interrupt(CPUState *env)
{
    riscva_cpu_do_interrupt(env);
}

int process_interrupt(int interrupt_request, CPUState *env)
{
    return riscva_cpu_exec_interrupt(env, interrupt_request);
}

void cpu_reset(CPUState *env)
{
    memset(env, 0, RESET_OFFSET);
    env->pc = env->reset_pc;
    env->reg_misa = 0x40000100u;
    env->reg_priv = 0x3u & 0x3;
    env->exception_index = -1;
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

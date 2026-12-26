/*
 * The CPU's registers, by number for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include <stdint.h>

#include "cpu.h"
#include "cpu_registers.h"

uint32_t *get_reg_pointer_32(int reg)
{
    switch (reg) {
    case R_0_32 ... R_31_32:
        return &(cpu->gpr[reg - R_0_32]);
    case PC_32:
        return &(cpu->pc);
    default:
        return NULL;
    }
}

CPU_REGISTER_ACCESSOR(32)

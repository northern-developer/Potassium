/*
 * What Renode calls of the CPU for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include <stdint.h>

#include "cpu.h"
#include "unwind.h"

void tlib_set_entry_point(uint32_t entry_point)
{
    cpu->pc = entry_point;
    cpu->delay = 0;
}

EXC_VOID_1(tlib_set_entry_point, uint32_t, entry_point)

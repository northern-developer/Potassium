/*
 * What the CPU calls of Renode for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "arch_callbacks.h"
#include "callbacks.h"

DEFAULT_VOID_HANDLER1(void tlib_on_cpu_halted, void)

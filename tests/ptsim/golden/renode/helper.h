/*
 * The translator's helpers for RV32I.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "def-helper.h"

DEF_HELPER_2(raise, void, env, i32)
DEF_HELPER_2(check_mode, void, env, i32)
DEF_HELPER_2(csr_read, i32, env, i32)
DEF_HELPER_3(csr_write, void, env, i32, i32)

#include "def-helper.h"

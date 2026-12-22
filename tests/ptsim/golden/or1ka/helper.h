/*
 * The translator's helpers for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

DEF_HELPER_FLAGS_2(raise, TCG_CALL_NO_WG, noreturn, env, i32)
DEF_HELPER_2(spr_read, i32, env, i32)
DEF_HELPER_3(spr_write, void, env, i32, i32)

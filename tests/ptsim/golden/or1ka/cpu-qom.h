/*
 * The CPU's QOM type for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#ifndef OR1KA_CPU_QOM_H
#define OR1KA_CPU_QOM_H

#include "hw/core/cpu.h"

#define TYPE_OR1KA_CPU "or1ka-cpu"

OBJECT_DECLARE_CPU_TYPE(OR1KACPU, OR1KACPUClass, OR1KA_CPU)

#define OR1KA_CPU_TYPE_SUFFIX "-" TYPE_OR1KA_CPU
#define OR1KA_CPU_TYPE_NAME(model) model OR1KA_CPU_TYPE_SUFFIX

#endif

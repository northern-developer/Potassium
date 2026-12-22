/*
 * The or1k-virt board for OR1K.json, written by ptsim; don't edit it.
 * SPDX-License-Identifier: MIT
 * The machine file it was written from keeps its own licence.
 */

#include "qemu/osdep.h"
#include "hw/char/serial-mm.h"
#include "hw/core/boards.h"
#include "hw/core/qdev-properties.h"
#include "hw/misc/sifive_test.h"
#include "qapi/error.h"
#include "system/address-spaces.h"
#include "system/system.h"
#include "target/or1ka/cpu.h"

static void or1k_virt_init(MachineState *machine)
{
    MemoryRegion *sysmem = get_system_memory();
    CPUState *cpu = CPU(object_new(machine->cpu_type));

    qdev_prop_set_uint32(DEVICE(cpu), "clock-hz", 20000000); /* the timer's clock */
    qdev_realize(DEVICE(cpu), NULL, &error_fatal);

    /* ram: ram */
    MemoryRegion *ram = g_new(MemoryRegion, 1);
    memory_region_init_ram(ram, NULL, "or1k-virt.ram", 0x8000000, &error_fatal);
    memory_region_add_subregion(sysmem, 0x0, ram);

    /* test: sifive_test */
    sifive_test_create(0x96000000);

    /* uart0: ns16550a */
    serial_mm_init(sysmem, 0x90000000, 0, qdev_get_gpio_in_named(DEVICE(cpu), "external", 2), 1250000, serial_hd(0), DEVICE_BIG_ENDIAN);
}

static void or1k_virt_machine_init(MachineClass *mc)
{
    mc->desc = "or1k-virt, from or1k-virt.board.json";
    mc->init = or1k_virt_init;
    mc->default_cpu_type = OR1KA_CPU_TYPE_NAME("any");
    mc->is_default = true;
}

DEFINE_MACHINE("or1k-virt", or1k_virt_machine_init)

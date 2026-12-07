/* The linker script for or1k-virt.board.json, written by ptbsp; don't edit it. */

ENTRY(_start)

MEMORY
{
    ram (rwx) : ORIGIN = 0x0, LENGTH = 0x8000000
}

PROVIDE(__stack_size = 0x1000);
PROVIDE(__stack = ORIGIN(ram) + LENGTH(ram));

PHDRS
{
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}

SECTIONS
{
    .vectors 0x100 :
    {
        KEEP(*(.vectors.reset))
        . = 0x100;
        KEEP(*(.vectors.bus_error))
        . = 0x200;
        KEEP(*(.vectors.data_page_fault))
        . = 0x300;
        KEEP(*(.vectors.insn_page_fault))
        . = 0x400;
        KEEP(*(.vectors.tick))
        . = 0x500;
        KEEP(*(.vectors.alignment))
        . = 0x600;
        KEEP(*(.vectors.illegal))
        . = 0x700;
        KEEP(*(.vectors.interrupt))
        . = 0x800;
        KEEP(*(.vectors.dtlb_miss))
        . = 0x900;
        KEEP(*(.vectors.itlb_miss))
        . = 0xA00;
        KEEP(*(.vectors.range))
        . = 0xB00;
        KEEP(*(.vectors.syscall))
        . = 0xC00;
        KEEP(*(.vectors.fpe))
        . = 0xD00;
        KEEP(*(.vectors.breakpoint))
        KEEP(*(.vectors))
    } > ram :text

    .text 0xF00 :
    {
        *(.text .text.*)
    } > ram :text

    .rodata :
    {
        *(.rodata .rodata.*)
    } > ram :text

    .data : ALIGN(8)
    {
        PROVIDE(__data_start = .);
        *(.data .data.*)
        . = ALIGN(8);
        PROVIDE(__data_end = .);
    } > ram :data
    PROVIDE(__data_source = LOADADDR(.data));

    .bss (NOLOAD) : ALIGN(8)
    {
        PROVIDE(__bss_start = .);
        *(.bss .bss.* COMMON)
        . = ALIGN(8);
        PROVIDE(__bss_end = .);
    } > ram :data

    PROVIDE(__data_size = __data_end - __data_start);
    PROVIDE(__bss_size = __bss_end - __bss_start);
    PROVIDE(_end = __bss_end);
    PROVIDE(__heap_start = __bss_end);
    PROVIDE(__heap_end = __stack - __stack_size);
}

ASSERT(__heap_end >= __heap_start, "the program and its stack don't fit the load region")

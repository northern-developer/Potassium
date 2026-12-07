/* The linker script for riscv-virt.board.json, written by ptbsp; don't edit it. */

ENTRY(_start)

MEMORY
{
    ram (rwx) : ORIGIN = 0x80000000, LENGTH = 0x8000000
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
    .text.start :
    {
        KEEP(*(.text.start))
    } > ram :text

    .vectors : ALIGN(4)
    {
        KEEP(*(.vectors))
    } > ram :text

    .text :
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
        PROVIDE(__global_pointer$ = . + 0x800);
        *(.sdata .sdata.* .srodata .srodata.*)
        *(.data .data.*)
        . = ALIGN(8);
        PROVIDE(__data_end = .);
    } > ram :data
    PROVIDE(__data_source = LOADADDR(.data));

    .bss (NOLOAD) : ALIGN(8)
    {
        PROVIDE(__bss_start = .);
        *(.sbss .sbss.*)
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

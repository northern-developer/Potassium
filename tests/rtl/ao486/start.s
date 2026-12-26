# The start-up stub, assembled by llvm-mc (I386.json has none of these
# instructions): real mode to flat 32-bit protected mode, every register and
# flag given a value (the two models reset EDX differently), then the program.
    .section .stub, "ax"
    .code16
    .globl _start
_start:
    cli
    xorw %ax, %ax
    movw %ax, %ds
    lgdtl gdtr
    movl %cr0, %eax
    orb $1, %al
    movl %eax, %cr0
    ljmpl $8, $protected
    .code32
protected:
    movw $16, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movl $0x8000, %esp
    movl $0, %ebx
    movl $0, %ecx
    movl $0, %edx
    movl $0, %ebp
    movl $0, %esi
    movl $0, %edi
    subl %eax, %eax        # sub, not xor: it leaves no flag undefined
    call prog
    outl %eax, $0xf4
    hlt
    .balign 8
gdt:
    .quad 0, 0x00cf9a000000ffff, 0x00cf92000000ffff
gdtr:
    .word 23
    .long gdt

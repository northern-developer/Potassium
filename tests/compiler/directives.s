# GAS's directives as compilers write them (plan 0.2:E2.T1), data only:
# assembled by ptasm and by llvm-mc, and the objects compared
# (compare_elf.py). The instructions come with E1.T2.
	.file	"directives.c"
	.text
	.globl	start
	.type	start,@function
start:
	.byte	0xc3
.Lfunc_end0:
	.size	start, .Lfunc_end0-start

	.type	counter,@object
	.data
	.globl	counter
	.p2align	2, 0x0
counter:
	.long	5
	.size	counter, 4

	.type	table,@object
	.globl	table
	.p2align	4, 0x0
table:
	.quad	1
	.quad	-2
	.short	0x1234
	.byte	97, 0, 255
	.size	table, 19

	.type	pointers,@object
	.p2align	3, 0x0
pointers:
	.quad	.L.str
	.quad	.L.str.1
	.quad	.L.str.1+3
	.quad	counter
	.quad	greeting
	.quad	external_value
	.quad	shared
	.size	pointers, 56

	.type	greeting,@object
	.section	.rodata,"a",@progbits
greeting:
	.asciz	"hello, world"
	.size	greeting, 13

	.type	.L.str,@object
	.section	.rodata.str1.1,"aMS",@progbits,1
.L.str:
	.asciz	"Tab\there, quote \" and octal \101\102, hex \x43"
	.size	.L.str, 34
	.type	.L.str.1,@object
.L.str.1:
	.asciz	"From"
	.size	.L.str.1, 5

	.type	hidden,@object
	.local	hidden
	.comm	hidden,4,4
	.comm	shared,64,16

	.ident	"ptasm test"
	.section	".note.GNU-stack","",@progbits
	.addrsig
	.addrsig_sym counter

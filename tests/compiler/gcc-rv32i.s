# GNU as's syntax for RISC-V, as GCC writes it (plan 0.2:E2.T2):
# base-and-displacement operands, ABI register names, the swapped
# branches, `.` as the current address, GCC's anchors, .word and .align
# as RISC-V's port reads them, .half, .zero, .string, .attribute and
# .option. test_source.cpp checks it against GNU as's bytes (-mno-relax:
# ptasm asks for no linker relaxation).
	.option	nopic
	.attribute arch, "rv32i2p1"
	.attribute unaligned_access, 0
	.attribute stack_align, 16
	.section	.text
f:	sw	ra,12(sp)
	lw	a0,%lo(x)(a1)
	lw	a0,(a1)
	bgtu	a0,a5,f
	ble	a1,zero,f
	jalr	a5
	.size	f, .-f
	.section	.rodata
	.align	2
y:	.word	7
	.half	1, 2
	.zero	2
	.string	"hi"
	.section	.note.GNU-stack,"",@progbits

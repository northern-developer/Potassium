# Unwind information (plan 0.2:E4.T3), assembled by ptasm and by llvm-mc
# and the objects compared: every .cfi_* directive the compilers write,
# into both .eh_frame and .debug_frame, an advance of each size, and a
# register named by DWARF number.
	.cfi_sections .eh_frame, .debug_frame
	.text
	.globl	f
	.type	f,@function
f:
	.cfi_startproc
	pushq	%rbp
	.cfi_def_cfa_offset 16
	.cfi_offset %rbp, -16
	movq	%rsp, %rbp
	.cfi_def_cfa_register %rbp
	pushq	%rbx
	.cfi_offset 3, -24
	.cfi_remember_state
	.space	70
	popq	%rbx
	.cfi_restore %rbx
	.space	300
	popq	%rbp
	.cfi_def_cfa %rsp, 8
	retq
	.cfi_restore_state
	.space	70000
	.cfi_offset %r15, -32
	retq
	.cfi_endproc
.Lend:
	.size	f, .Lend-f

g:
	.cfi_startproc
	retq
	.cfi_endproc

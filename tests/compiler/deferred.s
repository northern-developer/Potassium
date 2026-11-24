# Values known only later (plan 0.2:E2.A2), assembled by ptasm and by
# llvm-mc and the objects compared: constants defined after their use
# start in the smallest form and grow (as llvm-mc's do), .equ naming
# later names and label differences, and a .space sized by a later .equ.
	.text
	addq	$N, %rax
	addq	$M, %rcx
	addq	$SIZE, %rbx
	movq	$SIZE, %rdx
start:
	.space	10
end:
	.equ	N, 5
	.equ	M, 1000
	.equ	SIZE, end-start

	.data
	.equ	TWICE, ONCE+ONCE
	.equ	ONCE, 3
v:	.long	TWICE
	.space	GAP
	.equ	GAP, 4
	.byte	9
	.equ	LENGTH, tail-head
w:	.long	LENGTH
head:	.byte	1, 2, 3
tail:

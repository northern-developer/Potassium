# Formulas (plan 0.2:E2.A1), assembled by ptasm and by llvm-mc and the
# objects compared: GNU as's operators and precedence, on which GNU as
# and llvm-mc agree, in data, immediates and displacements; formulas
# naming constants defined later, and label differences that relaxation
# moves; a label added to a formula.
	.text
f:
	addq	$2*3, %rax
	addq	$(N*40), %rcx
	movl	(1+2)*4(%rbp), %eax
	movl	-8*2(%rbp), %eax
	movq	$(end-start)*2, %rdx
	jmp	end
start:
	.space	(K<<4)+100
end:
	.equ	N, 4
	.equ	K, 2

	.data
	.equ	M, 3
v:	.quad	1==1, 1==2, 2<3, 1+2==3, 1<2==1, 2>=2, 1<>2
	.quad	-16>>2, -1<<63>>63, 5!2, 3&&0, 3||0, 2&&3, ~5, !0, !5
	.quad	-7/2, -7%2, 7%-2, 2+3*4-1, 1+2<<3, 8|1&2, 2*-3, - -16
	.quad	(msg+4)-msg, (b-a)*2, ((b-a)), -(b-a), (M+1)*(M-1)
	.quad	(msg+4), -(msg-b)+b, M*2+msg, LATER*LATER
	.long	(b-a)<<4, ~(b-a)
msg:	.byte	0
a:	.byte	1, 2
b:
	.equ	LATER, 7

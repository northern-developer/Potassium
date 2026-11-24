# Formulas in Intel syntax (plan 0.2:E2.A1), compared with llvm-mc: in
# an address, a term may be a formula above + and -, or any formula in
# parentheses. (llvm-mc drops the scale of a constant defined later,
# [rbp + N*4] with N after it, where GNU as and ptasm take N*4; not here.)
	.intel_syntax noprefix
	.text
	.equ	N, 3
f:
	add	rax, 2*3
	mov	eax, dword ptr [rbp - 2*4]
	mov	eax, dword ptr [rbp + (1+2)*4]
	mov	eax, dword ptr [rbp + 4*rcx + 8*2]
	mov	eax, dword ptr [rbp + N*4]
	mov	eax, dword ptr [rbp - N*4]
	lea	rax, [rip + msg + 2*3]
	mov	eax, dword ptr [rbp + 4*rcx - 8]
	.data
msg:	.byte	0

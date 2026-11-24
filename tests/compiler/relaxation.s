# Branch relaxation (plan 0.2:E3.T2), assembled by ptasm and by llvm-mc and
# the objects compared: a jump 127 bytes ahead stays short, 128 grows; 128
# back stays short, 129 grows; a jump that only grows because another did;
# and a jump to a name found external only after pass 1.
.text
	je	far1
	.space 127
far1:
	je	far2
	.space 128
far2:
back1:
	.space 126
	jne	back1
back2:
	.space 127
	jne	back2
	jmp	chain_end
	je	chain_mid
	.space 120
chain_mid:
	.space 5
	je	far3
	.space 126
chain_end:
	.space 1
far3:
	retq
	je	nowhere_yet
	jmp	nowhere_yet
	retq

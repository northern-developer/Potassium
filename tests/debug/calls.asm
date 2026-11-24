# A bare-metal RV32I call chain for 0.2:E2.T2 (moved from E4.T3): a
# debugger stopped in inner backtraces through outer to _start, by the
# .cfi_* frames ptasm writes as .eh_frame. Written as GCC writes RISC-V,
# .attribute arch included (LLDB unwinds only with it), linked at the
# board's RAM address.

	.attribute arch, "rv32i2p1"
	.text
	.globl	_start
_start:
	.cfi_startproc
	li	sp, 0x80010000
	call	outer
done:
	j	done
	.cfi_endproc

outer:
	.cfi_startproc
	addi	sp, sp, -16
	.cfi_def_cfa_offset 16
	sw	ra, 12(sp)
	.cfi_offset ra, -4
	call	inner
	lw	ra, 12(sp)
	.cfi_restore ra
	addi	sp, sp, 16
	.cfi_def_cfa_offset 0
	ret
	.cfi_endproc

inner:
	.cfi_startproc
	addi	a0, a0, 1
	ret
	.cfi_endproc

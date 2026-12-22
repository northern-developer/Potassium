; RV32I: mtvec.MODE is WARL (plan 0.3:E18.T63). Written 2, a mode RV32I
; hasn't, it keeps its own, and the BASE written is taken. QEMU's riscv32
; drops the whole write.
        LI     R5, 0x1000
        CSRRW  R0, mtvec, R5
        LI     R6, 0x2002           ; BASE 0x2000, MODE 2
        CSRRW  R0, mtvec, R6
        CSRRS  R7, mtvec, R0        ; expect: R7 = 0x2000
        EBREAK

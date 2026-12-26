; RV32I's ibex model (plan 0.3:E20.T30): where QEMU's lowrisc-ibex departs
; from Ibex's documentation, which the model follows. QEMU reads time, which
; Ibex hasn't, traps cpuctrlsts and mnval, which it has, and resets misa,
; marchid, mstatus and mtvec to other values.
; model: ibex
        CSRRS  R5, misa, R0
        ADDI   R7, R5, 0           ; expect: R7 = 0x40101104
        LI     R8, -1
        CSRRS  R8, marchid, R0      ; expect: R8 = 0x16
        LI     R9, -1
        CSRRS  R9, mstatus, R0      ; expect: R9 = 0x80
        LI     R10, -1
        CSRRS  R10, mtvec, R0       ; expect: R10 = 1
        LLA    R5, handler
        ORI    R5, R5, 1
        CSRRW  R0, mtvec, R5
        LI     R20, 0               ; traps taken
        LI     R15, -1
        CSRRS  R15, cpuctrlsts, R0  ; expect: R15 = 0
        LI     R16, -1
        CSRRS  R16, mnval, R0       ; expect: R16 = 0
        CSRRS  R6, 0xC01, R0        ; time
        ADDI   R21, R20, 0          ; expect: R21 = 1
        .option norvc
        EBREAK
        .option rvc
        .balign 256
handler:
        ADDI   R20, R20, 1
        CSRRS  R26, mepc, R0
        ADDI   R26, R26, 4
        CSRRW  R0, mepc, R26
        MRET

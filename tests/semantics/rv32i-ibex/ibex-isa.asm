; RV32I's ibex model (plan 0.3:E20.T30): M, C and a machine CSR together. Written here from Ibex's documentation and RTL.
; model: ibex
        LI     R6, 100
        LI     R7, -7
        MUL    R8, R6, R7           ; expect: R8 = -700
        DIV    R9, R6, R7           ; expect: R9 = -14
        REM    R10, R6, R7          ; expect: R10 = 2
        C.LI   R11, 5
        C.ADDI R11, 3               ; expect: R11 = 8
        C.MV   R12, R11
        C.SLLI R12, 4               ; expect: R12 = 128
        LUI    R13, 0x12345
        CSRRW  R0, mscratch, R13
        CSRRS  R14, mscratch, R0    ; expect: R14 = 0x12345000
        .option norvc
        EBREAK

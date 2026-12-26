; RV32I's M extension (plan 0.3:E20.T28): ordinary values, then RISC-V's
; defined results for division by zero and for signed overflow.
; model: virt
        ADDI   R1, R0, 100
        ADDI   R2, R0, -7
        MUL    R3, R1, R2           ; expect: R3 = -700
        MULH   R4, R1, R2           ; expect: R4 = -1
        MULHU  R5, R1, R2           ; expect: R5 = 99
        MULHSU R6, R2, R1           ; expect: R6 = -1
        MULHSU R7, R1, R2           ; expect: R7 = 99
        DIV    R8, R1, R2           ; expect: R8 = -14
        REM    R9, R1, R2           ; expect: R9 = 2
        DIV    R10, R2, R1          ; expect: R10 = 0
        REM    R11, R2, R1          ; expect: R11 = -7
        DIVU   R12, R2, R1          ; expect: R12 = 42949672
        REMU   R13, R2, R1          ; expect: R13 = 89
; The most negative value, and products that fill both halves.
        LUI    R14, 0x80000
        ADDI   R15, R0, -1
        MUL    R16, R14, R14        ; expect: R16 = 0
        MULH   R17, R14, R14        ; expect: R17 = 0x40000000
        MULHU  R18, R15, R15        ; expect: R18 = 0xFFFFFFFE
        MULHSU R19, R15, R15        ; expect: R19 = 0xFFFFFFFF
; Division by zero: all ones, and the dividend.
        DIV    R20, R1, R0          ; expect: R20 = 0xFFFFFFFF
        DIVU   R21, R1, R0          ; expect: R21 = 0xFFFFFFFF
        REM    R22, R2, R0          ; expect: R22 = -7
        REMU   R23, R2, R0          ; expect: R23 = -7
        DIV    R24, R14, R0         ; expect: R24 = 0xFFFFFFFF
        REM    R25, R14, R0         ; expect: R25 = 0x80000000
; Signed overflow: the dividend, and 0. Unsigned, the same bits don't.
        DIV    R26, R14, R15        ; expect: R26 = 0x80000000
        REM    R27, R14, R15        ; expect: R27 = 0
        DIVU   R28, R14, R15        ; expect: R28 = 0
        REMU   R29, R14, R15        ; expect: R29 = 0x80000000
        .option norvc               ; the tester stops at a 32-bit EBREAK
        EBREAK

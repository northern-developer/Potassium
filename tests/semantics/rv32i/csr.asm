; RV32I: the Zicsr instructions through reg(csr, ...) and number(field)
; (plan 0.3:E1.T1), on mscratch, which reset leaves 0.
        ADDI   R5, R0, 0x123
        CSRRW  R6, mscratch, R5     ; expect: R6 = 0
        CSRRS  R7, mscratch, R0     ; expect: R7 = 0x123
        ADDI   R8, R0, 0x0F0
        CSRRS  R0, mscratch, R8
        CSRRC  R9, mscratch, R8     ; expect: R9 = 0x1F3
        CSRRWI R10, mscratch, 5     ; expect: R10 = 0x103
        CSRRSI R11, mscratch, 2     ; expect: R11 = 5
        CSRRCI R12, mscratch, 1     ; expect: R12 = 7
        CSRRS  R13, 0x340, R0       ; expect: R13 = 6
        EBREAK

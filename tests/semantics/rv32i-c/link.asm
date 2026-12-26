; RV32I's c: C.JAL and C.JALR link to pc + 2, not pc + 4 (plan 0.3:E20.T96).
; model: virt
; cpu: c=true
        .option norvc               ; the offsets below count 32-bit instructions
        AUIPC   R5, 0
        C.JAL   f                   ; at 4
f:      SUB     R10, R1, R5         ; expect: R10 = 6
        ADDI    R11, R0, 1          ; so a jump past the check below shows
        AUIPC   R6, 0
        ADDI    R6, R6, 10
        C.JALR  R6                  ; 8 bytes past the AUIPC
        SUB     R11, R1, R6         ; expect: R11 = 0
        EBREAK

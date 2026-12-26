; RV32I's virt model, the riscv-virt board's (plan 0.3:E19.T124): misa says
; what the CPU has: I, M, C, and supervisor and user modes. It is read-only.
; model: virt
        LI     R5, -1
        CSRRS  R5, misa, R0         ; expect: R5 = 0x40141104
        CSRRW  R0, misa, R0
        CSRRS  R6, misa, R0         ; expect: R6 = 0x40141104
        .option norvc
        EBREAK

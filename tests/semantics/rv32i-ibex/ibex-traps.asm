; RV32I's ibex model (plan 0.3:E20.T30): CSRs Ibex lacks are illegal
; instructions, by number too; then user mode and its ECALL. The handler
; logs each mcause and steps past the 4-byte instruction.
; model: ibex
        LLA    R5, handler
        ORI    R5, R5, 1            ; Ibex's mtvec is always vectored
        CSRRW  R0, mtvec, R5
        LI     R20, 0               ; traps taken
        LI     R21, 0               ; their mcauses, a hex digit each
        CSRRS  R6, 0x001, R0        ; fflags: no F
        CSRRS  R6, 0x100, R0        ; sstatus: no supervisor mode
        CSRRS  R6, 0x014, R0        ; 0x014: no register
        LI     R22, -1
        CSRRS  R22, mcountinhibit, R0
        ADDI   R23, R20, 0          ; expect: R23 = 3
        ADDI   R24, R21, 0          ; expect: R24 = 0x222
        LI     R5, -1               ; PMP: user mode may reach all memory
        CSRRW  R0, pmpaddr0, R5
        LI     R5, 0x1F             ; NAPOT, R, W, X
        CSRRW  R0, pmpcfg0, R5
        LLA    R5, user
        CSRRW  R0, mepc, R5
        LUI    R5, 2
        ADDI   R5, R5, -2048        ; MPP's two bits
        CSRRC  R0, mstatus, R5      ; MPP = user
        MRET
        .balign 4
user:   ECALL                       ; from user mode: mcause 8
done:
        .option norvc
        EBREAK
        .option rvc
        .balign 256                 ; Ibex's mtvec base is 256-byte aligned
handler:
        CSRRS  R25, mcause, R0
        SLLI   R21, R21, 4
        OR     R21, R21, R25
        ADDI   R20, R20, 1
        CSRRS  R26, mepc, R0
        ADDI   R26, R26, 4
        CSRRW  R0, mepc, R26
        LI     R27, 8
        BNE    R25, R27, back
        LLA    R26, done            ; user's ECALL: end in machine mode
        CSRRW  R0, mepc, R26
        LUI    R27, 2
        ADDI   R27, R27, -2048
        CSRRS  R0, mstatus, R27     ; MPP = machine
back:   MRET
; expect: R20 = 4
; expect: R21 = 0x2228

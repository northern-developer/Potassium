; RV32I's c: a 16-bit illegal instruction traps with its own 16 bits in
; mtval, not the 32 at its address (plan 0.3:E20.T96). The all-zero halfword
; and c.addi4spn's reserved immediate 0 are each followed by a c.nop, whose
; bits must not show. The handler returns 2 bytes on.
; model: virt
; cpu: c=true
        LLA     R5, handler
        CSRRW   R0, mtvec, R5
        .HALF   0                   ; expect: R10 = 0
        C.NOP
        .HALF   0x0004              ; c.addi4spn x9, sp, 0: expect: R11 = 4
        C.NOP
        .option norvc               ; the tester stops at a 32-bit EBREAK
        EBREAK                      ; expect: R20 = 2
        ; expect: R12 = 2
        .ALIGN  4
handler:
        ADDI    R20, R20, 1
        CSRRS   R12, mcause, R0
        ADDI    R10, R11, 0
        CSRRS   R11, mtval, R0
        CSRRS   R14, mepc, R0
        ADDI    R14, R14, 2
        CSRRW   R0, mepc, R14
        MRET

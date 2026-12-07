; RV32I: exceptions taken as its system file says, and returns from them
; (plan 0.3:E1.T1, T2). An ECALL in machine mode; MRET to supervisor mode,
; clearing MPRV; there an SRET that TSR makes illegal, an ECALL, then SRET
; to user mode; there an ECALL, then a machine-only CSR, MRET and SRET,
; each illegal. The handler logs mcause, mepc, mtval, mstatus's SPP,
; SPIE, MPP, MPIE and MIE, and MPRV; it clears TSR.
        LLA    R5, handler
        CSRRW  R0, mtvec, R5
        ADDI   R5, R0, -1           ; PMP: lower modes may reach all memory
        CSRRW  R0, pmpaddr0, R5
        ADDI   R5, R0, 0x1F         ; NAPOT, R, W, X
        CSRRW  R0, pmpcfg0, R5
        LLA    R21, log
m_call: ECALL                       ; from machine mode: mcause 11
        LLA    R5, super
        CSRRW  R0, mepc, R5
        LUI    R6, 0x420            ; TSR (bit 22) and MPRV (bit 17)
        ADDI   R6, R6, 0x7FF
        ADDI   R6, R6, 0x001        ; and MPP = supervisor (bit 11)
        CSRRS  R0, mstatus, R6
        CSRRS  R23, mstatus, R0
        SRLI   R23, R23, 17
        ANDI   R23, R23, 1          ; MPRV before MRET
        MRET
super:  LLA    R5, user
        CSRRW  R0, sepc, R5
s_tsr:  SRET                        ; TSR: illegal; the handler clears it
s_call: ECALL                       ; from supervisor mode: mcause 9
        SRET                        ; to user mode
user:   ECALL                       ; from user mode: mcause 8
u_csr:  CSRRS  R25, mstatus, R0     ; mstatus is machine-only: illegal
u_mret: MRET                        ; machine only: illegal
u_sret: SRET                        ; supervisor and up: illegal
        EBREAK                      ; expect: R20 = 7
        ; expect: R23 = 1
        ; expect: R25 = 0
        ; expect: priv = 0
        ; expect: PC = 0x7C
        ; expect: mem32[0xD0] = 0xB
        ; expect: mem32[0xD4] = 0x24
        ; expect: mem32[0xD8] = 0
        ; expect: mem32[0xDC] = 0x300
        ; expect: mem32[0xE0] = 0
        ; expect: mem32[0xE4] = 2
        ; expect: mem32[0xE8] = 0x60
        ; expect: mem32[0xEC] = 0x10200073
        ; expect: mem32[0xF0] = 0x110
        ; expect: mem32[0xF4] = 0
        ; expect: mem32[0xF8] = 9
        ; expect: mem32[0xFC] = 0x64
        ; expect: mem32[0x100] = 0
        ; expect: mem32[0x104] = 0x110
        ; expect: mem32[0x108] = 0
        ; expect: mem32[0x10C] = 8
        ; expect: mem32[0x110] = 0x6C
        ; expect: mem32[0x114] = 0
        ; expect: mem32[0x118] = 0x14
        ; expect: mem32[0x11C] = 0
        ; expect: mem32[0x120] = 2
        ; expect: mem32[0x124] = 0x70
        ; expect: mem32[0x128] = 0x30002CF3
        ; expect: mem32[0x12C] = 0x14
        ; expect: mem32[0x130] = 0
        ; expect: mem32[0x134] = 2
        ; expect: mem32[0x138] = 0x74
        ; expect: mem32[0x13C] = 0x30200073
        ; expect: mem32[0x140] = 0x14
        ; expect: mem32[0x144] = 0
        ; expect: mem32[0x148] = 2
        ; expect: mem32[0x14C] = 0x78
        ; expect: mem32[0x150] = 0x10200073
        ; expect: mem32[0x154] = 0x14
        ; expect: mem32[0x158] = 0

handler:
        ADDI   R20, R20, 1
        CSRRS  R10, mcause, R0
        SW     R10, [R21 + 0]
        CSRRS  R11, mepc, R0
        SW     R11, [R21 + 4]
        CSRRS  R12, mtval, R0
        SW     R12, [R21 + 8]
        CSRRS  R13, mstatus, R0
        SRLI   R14, R13, 17
        ANDI   R14, R14, 1
        SW     R14, [R21 + 16]
        SRLI   R13, R13, 3
        ANDI   R13, R13, 0x335      ; MPP 9:8, SPP 5, MPIE 4, SPIE 2, MIE 0
        SW     R13, [R21 + 12]
        LUI    R15, 0x400
        CSRRC  R0, mstatus, R15     ; clear TSR
        ADDI   R21, R21, 20
        ADDI   R11, R11, 4
        CSRRW  R0, mepc, R11        ; return past it
        MRET

        .ALIGN 4
log:    .SPACE 160

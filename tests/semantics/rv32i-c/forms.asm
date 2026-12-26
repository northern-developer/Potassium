; RV32I's c model: each C form at least once, on the tester and QEMU
; (plan 0.3:E20.T29), and on ptsim's targets (0.3:E20.T96).
; model: virt
; cpu: c=true
        C.JAL   f               ; at 0: links to pc + 2
        C.J     start
f:      C.MV    R5, R1
        C.JR    R1
start:  C.LI    R8, 0           ; c.beqz and c.bnez, taken and not
        C.LI    R9, 1
        C.BEQZ  R8, b1          ; taken
        C.LI    R20, 1
b1:     C.ADDI  R18, 1
        C.BEQZ  R9, b2          ; not taken
        C.ADDI  R18, 1
b2:     C.BNEZ  R9, b3          ; taken
        C.LI    R20, 1
b3:     C.ADDI  R18, 1
        C.BNEZ  R8, b4          ; not taken
        C.ADDI  R18, 1
b4:     C.LI    R8, 5           ; expect: R18 = 4
        C.ADDI  R8, -2          ; expect: R8 = 3
        C.LUI   R9, 0xfffe0
        C.MV    R10, R9
        C.SRLI  R10, 17         ; expect: R10 = 0x7FFF
        C.MV    R11, R9
        C.SRAI  R11, 17
        C.ANDI  R11, -16        ; expect: R11 = 0xFFFFFFF0
        C.LI    R13, 10
        C.LI    R12, 12
        C.SUB   R12, R13        ; expect: R12 = 2
        C.LI    R14, 12
        C.XOR   R14, R13        ; expect: R14 = 6
        C.LI    R15, 12
        C.OR    R15, R13        ; expect: R15 = 14
        C.AND   R13, R14        ; expect: R13 = 2
        C.ADD   R5, R8          ; 2 + 3
        C.SLLI  R5, 4           ; expect: R5 = 0x50
        C.NOP
        C.NOP   31              ; a HINT: changes nothing
        LLA     R2, data
        C.ADDI16SP R2, 32
        C.ADDI4SPN R9, R2, 8
        LLA     R6, data
        SUB     R16, R9, R6     ; expect: R16 = 40
        C.ADDI16SP R2, -32
        C.SWSP  R5, [R2 + 4]
        C.LWSP  R25, [R2 + 4]   ; expect: R25 = 0x50
        C.ADDI4SPN R9, R2, 8
        C.SW    R8, [R9 + 4]
        C.LW    R15, [R9 + 4]
        C.MV    R17, R15        ; expect: R17 = 3
        C.LI    R15, 14
        LLA     R6, g
        C.JALR  R6              ; links to pc + 2: the label after it
back:   LLA     R7, back
        SUB     R21, R19, R7    ; expect: R21 = 0
        LLA     R6, handler
        CSRRW   R0, mtvec, R6
        C.EBREAK                ; to the handler; expect: R22 = 3
        C.ADDI  R24, 1          ; expect: R24 = 1
        .option norvc           ; the tester stops at a 32-bit EBREAK
        EBREAK                  ; expect: R20 = 0
g:      C.MV    R19, R1
        C.JR    R1
        .ALIGN  4
handler: CSRRS  R22, mcause, R0
        CSRRS   R23, mepc, R0
        ADDI    R23, R23, 2
        CSRRW   R0, mepc, R23
        MRET
        .ALIGN  4
data:   .LONG 0
        .LONG 0
        .LONG 0
        .LONG 0
        .LONG 0

; Prints a line through the board's UART (plan 0.3:E19.T86): each byte of
; `message` is written to the 16550's transmit register once its line status
; says the transmitter is empty. The line is the same under QEMU (its serial
; on stdio) and Renode (the UART's file backend). main returns 0.
.GLOBAL main

.include "board.inc"
.EQU THRE, 0x20                     ; LSR: the transmitter holding register is empty

.TEXT
main:
    LA      R5, message
    LI      R6, PTBSP_UART0_BASE    ; THR is at offset 0
    LI      R7, PTBSP_UART0_LSR
.Lnext:
    LBU     R8, [R5 + 0]
    BEQ     R8, R0, .Ldone
.Lbusy:
    LBU     R9, [R7 + 0]
    ANDI    R9, R9, THRE
    BEQ     R9, R0, .Lbusy
    SB      R8, [R6 + 0]
    ADDI    R5, R5, 1
    J       .Lnext
.Ldone:
    LI      R10, 0
    RET

.SECTION .rodata
message: .ASCIZ "hello from ptbsp\n"

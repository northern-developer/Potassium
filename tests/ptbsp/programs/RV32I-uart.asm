; The UART's interrupt reaches its handler on RV32I through the PLIC (plan
; 0.3:E18.T63): main gives the PLIC's line 10, the UART's on riscv-virt,
; priority 1 and enables it for the machine context, turns on mie.MEIE,
; mstatus.MIE and the 16550's transmitter-empty interrupt, then waits until
; machine_external_handler has counted the interrupt. The handler claims
; the line, turns the UART's interrupt off and completes the claim. main
; returns 0 when the line claimed was 10, else 1. With no
; machine_external_handler the default handler exits 128 + 16 + 11; with
; the line unconnected the run never stops.
.GLOBAL main
.GLOBAL machine_external_handler

.include "board.inc"
.EQU MEIE, 0x800
.EQU MIE, 0x8
.EQU UART_LINE, 10
.EQU UART_BIT, 0x400                ; line 10 in the first enable word
.EQU IER_THRE, 2                    ; the transmitter-empty interrupt

.TEXT
main:
    LI      R5, PTBSP_PLIC_PRIORITY
    LI      R6, 1
    SW      R6, [R5 + 40]           ; line 10's priority
    LI      R5, PTBSP_PLIC_ENABLE_MACHINE
    LI      R6, UART_BIT
    SW      R6, [R5 + 0]
    LI      R5, PTBSP_PLIC_THRESHOLD_MACHINE
    SW      R0, [R5 + 0]
    LI      R7, MEIE
    CSRS    mie, R7
    LI      R7, MIE
    CSRS    mstatus, R7
    LI      R5, PTBSP_UART0_IER
    LI      R6, IER_THRE
    SB      R6, [R5 + 0]

    LA      R5, ticks
.Lwait:
    LW      R6, [R5 + 0]
    BEQ     R6, R0, .Lwait
    LA      R5, claimed
    LW      R6, [R5 + 0]
    ADDI    R6, R6, -UART_LINE
    SLTU    R10, R0, R6             ; 1 unless it was line 10
    RET

; Claims the line, turns the UART's interrupt off, completes the claim and
; counts the interrupt.
machine_external_handler:
    LI      R5, PTBSP_PLIC_CLAIM_MACHINE
    LW      R6, [R5 + 0]
    LI      R7, PTBSP_UART0_IER
    SB      R0, [R7 + 0]
    SW      R6, [R5 + 0]
    LA      R5, claimed
    SW      R6, [R5 + 0]
    LA      R5, ticks
    LW      R6, [R5 + 0]
    ADDI    R6, R6, 1
    SW      R6, [R5 + 0]
    RET

.BSS
ticks:  .SPACE 4
claimed: .SPACE 4

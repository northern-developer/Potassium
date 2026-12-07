; A machine timer interrupt reaches its handler on RV32I (plan 0.3:E6.T3):
; main sets the CLINT's mtimecmp a little past mtime, turns on mie.MTIE and
; mstatus.MIE, and waits until machine_timer_handler has counted the
; interrupt; then returns 0. With no machine_timer_handler the default
; handler exits 128 + 16 + 7; with mstatus.MIE clear the run never stops.
; mtimecmp is 64 bits on a 32-bit CPU: its high word is set to all ones
; first, so the half-written value never matches.
.GLOBAL main
.GLOBAL machine_timer_handler

.include "board.inc"
.EQU MTIE, 0x80
.EQU MIE, 0x8
.EQU DELTA, 1000

.TEXT
main:
    LI      R5, PTBSP_CLINT_MTIMECMP
    LI      R6, PTBSP_CLINT_MTIME
    LI      R7, -1
    SW      R7, [R5 + 4]
    LW      R8, [R6 + 0]
    LW      R9, [R6 + 4]
    ADDI    R8, R8, DELTA
    SW      R8, [R5 + 0]
    SW      R9, [R5 + 4]

    LI      R7, MTIE
    CSRS    mie, R7
    LI      R7, MIE
    CSRS    mstatus, R7

    LA      R5, ticks
.Lwait:
    LW      R6, [R5 + 0]
    BEQ     R6, R0, .Lwait
    LI      R10, 0
    RET

; Counts the interrupt and stops the timer, else it is taken again.
machine_timer_handler:
    LI      R5, PTBSP_CLINT_MTIMECMP
    LI      R6, -1
    SW      R6, [R5 + 4]
    LA      R5, ticks
    LW      R6, [R5 + 0]
    ADDI    R6, R6, 1
    SW      R6, [R5 + 0]
    RET

.BSS
ticks:  .SPACE 4

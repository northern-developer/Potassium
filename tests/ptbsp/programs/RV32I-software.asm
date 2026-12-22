; A machine software interrupt reaches its handler on RV32I (plan
; 0.3:E18.T63): main turns on mie.MSIE and mstatus.MIE, then sets the
; CLINT's msip, and waits until machine_software_handler has counted the
; interrupt; then returns 0. The handler clears msip, else it is taken
; again. With no machine_software_handler the default handler exits
; 128 + 16 + 3; with msip unconnected the run never stops.
.GLOBAL main
.GLOBAL machine_software_handler

.include "board.inc"
.EQU MSIE, 0x8
.EQU MIE, 0x8

.TEXT
main:
    LI      R7, MSIE
    CSRS    mie, R7
    LI      R7, MIE
    CSRS    mstatus, R7
    LI      R5, PTBSP_CLINT_MSIP
    LI      R6, 1
    SW      R6, [R5 + 0]

    LA      R5, ticks
.Lwait:
    LW      R6, [R5 + 0]
    BEQ     R6, R0, .Lwait
    LI      R10, 0
    RET

; Counts the interrupt and clears msip.
machine_software_handler:
    LI      R5, PTBSP_CLINT_MSIP
    SW      R0, [R5 + 0]
    LA      R5, ticks
    LW      R6, [R5 + 0]
    ADDI    R6, R6, 1
    SW      R6, [R5 + 0]
    RET

.BSS
ticks:  .SPACE 4

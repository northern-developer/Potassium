; RV32I's start-up code (plan 0.3:E6.T2), written out by ptbsp after a
; header of .EQU PTBSP_* constants from the board: _start, first in the
; load region where reset begins, and _exit. mtvec is set first, so a trap
; in the rest of start-up reaches the trap entry. gp is set with relaxation
; off, so a linker can't turn its own setting into a gp-relative one.

.GLOBAL _start
.weak _exit

.SECTION .text.start
_start:
    LA      R5, ptbsp_trap          ; mtvec, direct mode, before anything can trap
    CSRW    mtvec, R5
    LA      R2, __stack
.option push
.option norelax
    LA      R3, __global_pointer$
.option pop

    ; .data from its load address, a word at a time, unless already there
    LA      R10, __data_start
    LA      R11, __data_end
    LA      R12, __data_source
    BEQ     R10, R12, .Lcopied
.Lcopy:
    BGEU    R10, R11, .Lcopied
    LW      R13, [R12 + 0]
    SW      R13, [R10 + 0]
    ADDI    R10, R10, 4
    ADDI    R12, R12, 4
    J       .Lcopy
.Lcopied:

    ; .bss cleared, a word at a time
    LA      R10, __bss_start
    LA      R11, __bss_end
.Lclear:
    BGEU    R10, R11, .Lcleared
    SW      R0, [R10 + 0]
    ADDI    R10, R10, 4
    J       .Lclear
.Lcleared:

    LI      R10, 0                  ; argc
    LI      R11, 0                  ; argv
    JAL     R1, main
    J       _exit                   ; main's result is already _exit's status

; _exit(status): the stop device's pass value for 0, else its fail value
; with the status at the device's shift (all ones of the code's width when
; it doesn't fit, so it never reads as 0); then wait, should it not stop.
.TEXT
_exit:
    LI      R5, PTBSP_STOP
    BNE     R10, R0, .Lfail
    LI      R6, PTBSP_STOP_PASS
    SW      R6, [R5 + 0]
.Lwait:
    J       .Lwait
.Lfail:
    ; a status with bits above the code's is written as all ones of it
    LI      R7, PTBSP_STOP_MASK
    MV      R6, R10
    BLEU    R6, R7, .Lfits
    MV      R6, R7
.Lfits:
    SLLI    R6, R6, PTBSP_STOP_SHIFT
    LI      R7, PTBSP_STOP_FAIL
    OR      R6, R6, R7
    SW      R6, [R5 + 0]
    J       .Lwait

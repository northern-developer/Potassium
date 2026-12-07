; OR1K's start-up code (plan 0.3:E6.T2), written out by ptbsp after a
; header of .EQU PTBSP_* constants from the board: the reset entry,
; _start and _exit. r0 is zero only by convention, so it is cleared
; first; each jump and branch runs the instruction after it (its delay slot).

.GLOBAL _start
.weak _exit

.SECTION .vectors.reset
    l.j     _start
    l.nop

.TEXT
_start:
    l.movhi r0, 0
    l.movhi r1, hi(__stack)
    l.ori   r1, r1, lo(__stack)

    ; .data from its load address, a word at a time, unless already there
    l.movhi r3, hi(__data_start)
    l.ori   r3, r3, lo(__data_start)
    l.movhi r4, hi(__data_end)
    l.ori   r4, r4, lo(__data_end)
    l.movhi r5, hi(__data_source)
    l.ori   r5, r5, lo(__data_source)
    l.sfeq  r3, r5
    l.bf    .Lcopied
    l.nop
.Lcopy:
    l.sfgeu r3, r4
    l.bf    .Lcopied
    l.nop
    l.lwz   r6, [r5 + 0]
    l.sw    [r3 + 0], r6
    l.addi  r3, r3, 4
    l.j     .Lcopy
    l.addi  r5, r5, 4
.Lcopied:

    ; .bss cleared, a word at a time
    l.movhi r3, hi(__bss_start)
    l.ori   r3, r3, lo(__bss_start)
    l.movhi r4, hi(__bss_end)
    l.ori   r4, r4, lo(__bss_end)
.Lclear:
    l.sfgeu r3, r4
    l.bf    .Lcleared
    l.nop
    l.sw    [r3 + 0], r0
    l.j     .Lclear
    l.addi  r3, r3, 4
.Lcleared:

    l.ori   r3, r0, 0               ; argc
    l.jal   main
    l.ori   r4, r0, 0               ; argv
    l.j     _exit
    l.ori   r3, r11, 0              ; main's result, _exit's status

; _exit(status): the stop device's pass value for 0, else its fail value
; with the status at the device's shift (all ones of the code's width when
; it doesn't fit, so it never reads as 0); then wait, should it not stop.
_exit:
    l.movhi r5, hi(PTBSP_STOP)
    l.ori   r5, r5, lo(PTBSP_STOP)
    l.sfne  r3, r0
    l.bf    .Lfail
    l.ori   r6, r0, PTBSP_STOP_PASS
    l.sw    [r5 + 0], r6
.Lwait:
    l.j     .Lwait
    l.nop
.Lfail:
    ; a status with bits above the code's is written as all ones of it
    l.ori   r6, r0, PTBSP_STOP_MASK
    l.sfleu r3, r6
    l.bf    .Lfits
    l.nop
    l.ori   r3, r6, 0
.Lfits:
    l.slli  r3, r3, PTBSP_STOP_SHIFT
    l.ori   r6, r3, PTBSP_STOP_FAIL
    l.sw    [r5 + 0], r6
    l.j     .Lwait
    l.nop

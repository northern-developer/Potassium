; A syscall returns on OR1K (plan 0.3:E6.T3): main clears r11 and runs
; l.sys; syscall_handler writes 0x1234 into the frame's saved r11, and the
; trap entry restores it. l.sys saves the next instruction's address, so the
; handler leaves the PC alone. main returns r11 xor 0x1234: 0 when the value
; came back. With no syscall_handler the run exits 128 + 12.
.GLOBAL main
.GLOBAL syscall_handler

.include "board.inc"

.TEXT
main:
    l.ori   r11, r0, 0
    l.sys   0
    l.xori  r11, r11, 0x1234
    l.jr    r9
    l.nop

syscall_handler:
    l.ori   r4, r0, 0x1234
    l.jr    r9
    l.sw    [r3 + PTBSP_FRAME_R11], r4

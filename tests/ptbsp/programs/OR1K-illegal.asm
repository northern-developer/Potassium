; An unhandled trap exits with 128 + the exception's number (plan 0.3:E6.T3):
; main runs the word 0xFFFFFFFF, whose opcode (0x3F) no OR1K instruction
; uses, which QEMU raises as `illegal`, and the program defines no
; illegal_handler, so default_handler exits 128 + 7.
.GLOBAL main

.TEXT
main:
    .LONG   0xFFFFFFFF
    l.jr    r9
    l.ori   r11, r0, 0

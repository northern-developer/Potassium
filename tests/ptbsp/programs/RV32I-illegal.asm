; An unhandled trap exits with 128 + the exception's number (plan 0.3:E6.T3):
; main runs the all-zero word, which the RISC-V specification defines as an
; illegal instruction, and the program defines no illegal_instruction_handler,
; so default_handler exits 128 + 2.
.GLOBAL main

.TEXT
main:
    .LONG   0
    LI      R10, 0
    RET

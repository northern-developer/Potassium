; main for ptbsp's start-up test on RV32I: returns 3, the exit status QEMU
; must end with (plan 0.3:E6.T2).
.GLOBAL main
.TEXT
main:
    LI      R10, 3
    JALR    R0, [R1 + 0]

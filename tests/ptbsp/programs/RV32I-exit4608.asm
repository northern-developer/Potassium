; main returns 0x1200, a status with bits above an exit code's 8 (plan
; 0.3:E6.T4): _exit writes it as all ones, 255, "a non-zero value out of
; range", never a code whose low bits read as a pass.
.GLOBAL main

.TEXT
main:
    LI      R10, 0x1200
    JALR    R0, [R1 + 0]

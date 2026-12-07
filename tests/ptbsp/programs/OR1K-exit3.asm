; main for ptbsp's start-up test on OR1K: returns 3, the exit status QEMU
; must end with (plan 0.3:E6.T2).
.GLOBAL main
.TEXT
main:
    l.jr    r9
    l.ori   r11, r0, 3

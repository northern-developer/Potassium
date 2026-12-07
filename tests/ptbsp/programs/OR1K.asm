; A program for ptbsp's link test: code, initialized data and zeroed data.
.GLOBAL _start
.GLOBAL reset
.GLOBAL value
.GLOBAL zeroed
.SECTION .vectors.reset
reset:
    l.j _start
    l.nop
.TEXT
_start:
    l.movhi R3, hi(value)
    l.movhi R4, hi(zeroed)
.DATA
value: .LONG 0x12345678
.BSS
zeroed: .SPACE 16

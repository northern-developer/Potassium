; A program for ptbsp's link test: code, initialized data and zeroed data.
.GLOBAL _start
.GLOBAL value
.GLOBAL zeroed
.SECTION .text.start
_start:
    LUI R10, %hi(value)
    LUI R11, %hi(zeroed)
.DATA
value: .LONG 0x12345678
.BSS
zeroed: .SPACE 16

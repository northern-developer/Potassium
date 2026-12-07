; main for ptbsp's start-up test on RV32I (plan 0.3:E6.T2), linked with
; --defsym __data_source=source so _start must copy .data from `source`.
; It checks the copy (else returns 1) and that .bss is zero (else 2), then
; fills .bss and runs _start again, once; the second run returns 0.
; `runs` is in .rodata, which nothing protects on a board without an MMU,
; so _start's copying and clearing leave it alone.
.GLOBAL main
.GLOBAL source

.TEXT
main:
    LA      R5, value
    LW      R6, [R5 + 0]
    LI      R7, 0x12345678
    LI      R10, 1
    BNE     R6, R7, .Lreturn

    LA      R5, zeroed
    ADDI    R6, R5, 16
    LI      R10, 2
.Lzero:
    BGEU    R5, R6, .Lzeroed
    LW      R7, [R5 + 0]
    BNE     R7, R0, .Lreturn
    ADDI    R5, R5, 4
    J       .Lzero
.Lzeroed:

    LA      R5, runs
    LW      R6, [R5 + 0]
    LI      R10, 0
    BNE     R6, R0, .Lreturn
    LI      R6, 1
    SW      R6, [R5 + 0]
    LA      R5, zeroed
    LI      R6, -1
    SW      R6, [R5 + 0]
    SW      R6, [R5 + 4]
    SW      R6, [R5 + 8]
    SW      R6, [R5 + 12]
    J       _start
.Lreturn:
    JALR    R0, [R1 + 0]

.SECTION .rodata
source: .LONG 0x12345678, 0
runs:   .LONG 0

.DATA
value:  .LONG 0x11111111

.BSS
zeroed: .SPACE 16

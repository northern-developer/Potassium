; main for ptbsp's start-up test on OR1K (plan 0.3:E6.T2), linked with
; --defsym __data_source=source so _start must copy .data from `source`.
; It checks the copy (else returns 1) and that .bss is zero (else 2), then
; fills .bss and runs _start again, once; the second run returns 0.
; `runs` is in .rodata, which nothing protects on a board without an MMU,
; so _start's copying and clearing leave it alone.
.GLOBAL main
.GLOBAL source

.TEXT
main:
    l.movhi r3, hi(value)
    l.ori   r3, r3, lo(value)
    l.lwz   r4, [r3 + 0]
    l.movhi r5, hi(0x12345678)
    l.ori   r5, r5, lo(0x12345678)
    l.sfne  r4, r5
    l.bf    .Lreturn
    l.ori   r11, r0, 1

    l.movhi r3, hi(zeroed)
    l.ori   r3, r3, lo(zeroed)
    l.addi  r4, r3, 16
.Lzero:
    l.sfgeu r3, r4
    l.bf    .Lzeroed
    l.nop
    l.lwz   r5, [r3 + 0]
    l.sfne  r5, r0
    l.bf    .Lreturn
    l.ori   r11, r0, 2
    l.j     .Lzero
    l.addi  r3, r3, 4
.Lzeroed:

    l.movhi r3, hi(runs)
    l.ori   r3, r3, lo(runs)
    l.lwz   r4, [r3 + 0]
    l.sfne  r4, r0
    l.bf    .Lreturn
    l.ori   r11, r0, 0
    l.ori   r4, r0, 1
    l.sw    [r3 + 0], r4
    l.movhi r3, hi(zeroed)
    l.ori   r3, r3, lo(zeroed)
    l.addi  r4, r0, -1
    l.sw    [r3 + 0], r4
    l.sw    [r3 + 4], r4
    l.sw    [r3 + 8], r4
    l.j     _start
    l.sw    [r3 + 12], r4
.Lreturn:
    l.jr    r9
    l.nop

.SECTION .rodata
source: .LONG 0x12345678, 0
runs:   .LONG 0

.DATA
value:  .LONG 0x11111111

.BSS
zeroed: .SPACE 16

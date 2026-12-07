; A tick interrupt reaches its handler on OR1K (plan 0.3:E6.T3): main
; starts the tick timer, one-shot with its interrupt on, sets SR.TEE, and
; waits until tick_handler has counted the interrupt; then returns 0. With
; no tick_handler the default handler exits 128 + 5; with SR.TEE clear the
; run never stops.
.GLOBAL main
.GLOBAL tick_handler

.EQU SR, 17
.EQU SR_TEE, 2
.EQU TTMR, 0x5000
.EQU TTCR, 0x5001

.TEXT
main:
    l.mtspr r0, r0, TTCR
    l.movhi r3, 0xA000              ; TTMR.M 2 (one-shot), TTMR.IE
    l.ori   r3, r3, 0x100           ; TTMR.TP, the period
    l.mtspr r0, r3, TTMR
    l.mfspr r4, r0, SR
    l.ori   r4, r4, SR_TEE
    l.mtspr r0, r4, SR

    l.movhi r5, hi(ticks)
    l.ori   r5, r5, lo(ticks)
.Lwait:
    l.lwz   r6, [r5 + 0]
    l.sfeq  r6, r0
    l.bf    .Lwait
    l.nop
    l.jr    r9
    l.ori   r11, r0, 0

; Counts the interrupt; TTMR = 0 clears TTMR.IP, else it is taken again.
tick_handler:
    l.mtspr r0, r0, TTMR
    l.movhi r4, hi(ticks)
    l.ori   r4, r4, lo(ticks)
    l.lwz   r5, [r4 + 0]
    l.addi  r5, r5, 1
    l.jr    r9
    l.sw    [r4 + 0], r5

.BSS
ticks:  .SPACE 4

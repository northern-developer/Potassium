; The UART's interrupt reaches its handler on OR1K (plan 0.3:E18.T63):
; main unmasks the PIC's line 2, the UART's on or1k-virt, sets SR.IEE and
; turns on the 16550's transmitter-empty interrupt, then waits until
; interrupt_handler has counted the interrupt, and returns 0. The handler
; turns the UART's interrupt off, which lowers the line, so it isn't taken
; again. With no interrupt_handler the default handler exits 128 + 8;
; with the line unconnected the run never stops.
.GLOBAL main
.GLOBAL interrupt_handler

.include "board.inc"
.EQU SR, 17
.EQU SR_IEE, 4
.EQU PICMR, 0x4800
.EQU UART_LINE, 4                   ; PICMR's bit for line 2
.EQU IER_THRE, 2                    ; the transmitter-empty interrupt

.TEXT
main:
    l.ori   r3, r0, UART_LINE
    l.mtspr r0, r3, PICMR
    l.mfspr r4, r0, SR
    l.ori   r4, r4, SR_IEE
    l.mtspr r0, r4, SR
    l.movhi r5, hi(PTBSP_UART0_IER)
    l.ori   r5, r5, lo(PTBSP_UART0_IER)
    l.ori   r6, r0, IER_THRE
    l.sb    [r5 + 0], r6

    l.movhi r5, hi(ticks)
    l.ori   r5, r5, lo(ticks)
.Lwait:
    l.lwz   r6, [r5 + 0]
    l.sfeq  r6, r0
    l.bf    .Lwait
    l.nop
    l.jr    r9
    l.ori   r11, r0, 0

; Counts the interrupt and turns the UART's off.
interrupt_handler:
    l.movhi r4, hi(PTBSP_UART0_IER)
    l.ori   r4, r4, lo(PTBSP_UART0_IER)
    l.sb    [r4 + 0], r0
    l.movhi r4, hi(ticks)
    l.ori   r4, r4, lo(ticks)
    l.lwz   r5, [r4 + 0]
    l.addi  r5, r5, 1
    l.jr    r9
    l.sw    [r4 + 0], r5

.BSS
ticks:  .SPACE 4

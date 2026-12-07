; A syscall returns on RV32I (plan 0.3:E6.T3): main clears a0 and runs
; ECALL; syscall_handler writes 0x123 into the frame's saved a0 and adds 4
; to its saved PC (ECALL saves its own address, so returning as it is would
; run it again), and the trap entry restores both. main returns a0 xor
; 0x123: 0 when the value came back. With no syscall_handler the run exits
; 128 + 11; with the PC left alone it never stops.
.GLOBAL main
.GLOBAL syscall_handler

.include "board.inc"

.TEXT
main:
    LI      R10, 0
    ECALL
    XORI    R10, R10, 0x123
    RET

syscall_handler:
    LI      R5, 0x123
    SW      R5, [R10 + PTBSP_FRAME_R10]
    LW      R5, [R10 + PTBSP_FRAME_PC]
    ADDI    R5, R5, 4
    SW      R5, [R10 + PTBSP_FRAME_PC]
    RET

; OR1K's trap entry (plan 0.3:E6.T3), written out by ptbsp after the
; start-up code and the generated part: the PTBSP_FRAME_* layout from the
; machine file's abi block, a weak <name>_handler for each exception and
; ptbsp_exceptions, their table by number. Each vector's slot steps past
; the red zone, makes the frame, saves r3 and jumps to ptbsp_trap with the
; exception's number in r3; ptbsp_trap saves the rest, calls the handler
; with the frame (default_handler when the program has none), restores
; EPCR and ESR from the frame, so a handler may change them, and returns.
; Each jump and branch runs the instruction after it (its delay slot).

.GLOBAL ptbsp_trap
.weak default_handler

.EQU PTBSP_SPR_EPCR, 32
.EQU PTBSP_SPR_ESR, 64

; ptbsp: each vector
    l.addi  r1, r1, -(PTBSP_RED_ZONE + PTBSP_FRAME_SIZE)
    l.sw    [r1 + PTBSP_FRAME_R3], r3
    l.j     ptbsp_trap
    l.ori   r3, r0, PTBSP_EXCEPTION
; ptbsp: end

.TEXT
ptbsp_trap:
    l.sw    [r1 + PTBSP_FRAME_NUMBER], r3
    l.sw    [r1 + PTBSP_FRAME_R4], r4
    l.sw    [r1 + PTBSP_FRAME_R5], r5
    l.sw    [r1 + PTBSP_FRAME_R6], r6
    l.sw    [r1 + PTBSP_FRAME_R7], r7
    l.sw    [r1 + PTBSP_FRAME_R8], r8
    l.sw    [r1 + PTBSP_FRAME_R9], r9
    l.sw    [r1 + PTBSP_FRAME_R11], r11
    l.sw    [r1 + PTBSP_FRAME_R12], r12
    l.sw    [r1 + PTBSP_FRAME_R13], r13
    l.sw    [r1 + PTBSP_FRAME_R15], r15
    l.sw    [r1 + PTBSP_FRAME_R17], r17
    l.sw    [r1 + PTBSP_FRAME_R19], r19
    l.sw    [r1 + PTBSP_FRAME_R21], r21
    l.sw    [r1 + PTBSP_FRAME_R23], r23
    l.sw    [r1 + PTBSP_FRAME_R25], r25
    l.sw    [r1 + PTBSP_FRAME_R27], r27
    l.sw    [r1 + PTBSP_FRAME_R29], r29
    l.sw    [r1 + PTBSP_FRAME_R31], r31
    l.sw    [r1 + PTBSP_FRAME_INTERRUPT], r0
    l.mfspr r4, r0, PTBSP_SPR_EPCR
    l.sw    [r1 + PTBSP_FRAME_PC], r4
    l.mfspr r4, r0, PTBSP_SPR_ESR
    l.sw    [r1 + PTBSP_FRAME_STATUS], r4

    ; the handler from the table, or default_handler where it holds 0
    l.slli  r4, r3, 2
    l.movhi r5, hi(ptbsp_exceptions)
    l.ori   r5, r5, lo(ptbsp_exceptions)
    l.add   r5, r5, r4
    l.lwz   r5, [r5 + 0]
    l.sfne  r5, r0
    l.bf    .Lcall
    l.nop
    l.movhi r5, hi(default_handler)
    l.ori   r5, r5, lo(default_handler)
.Lcall:
    l.jalr  r5
    l.ori   r3, r1, 0               ; the frame

    l.lwz   r4, [r1 + PTBSP_FRAME_PC]
    l.mtspr r0, r4, PTBSP_SPR_EPCR
    l.lwz   r4, [r1 + PTBSP_FRAME_STATUS]
    l.mtspr r0, r4, PTBSP_SPR_ESR
    l.lwz   r3, [r1 + PTBSP_FRAME_R3]
    l.lwz   r4, [r1 + PTBSP_FRAME_R4]
    l.lwz   r5, [r1 + PTBSP_FRAME_R5]
    l.lwz   r6, [r1 + PTBSP_FRAME_R6]
    l.lwz   r7, [r1 + PTBSP_FRAME_R7]
    l.lwz   r8, [r1 + PTBSP_FRAME_R8]
    l.lwz   r9, [r1 + PTBSP_FRAME_R9]
    l.lwz   r11, [r1 + PTBSP_FRAME_R11]
    l.lwz   r12, [r1 + PTBSP_FRAME_R12]
    l.lwz   r13, [r1 + PTBSP_FRAME_R13]
    l.lwz   r15, [r1 + PTBSP_FRAME_R15]
    l.lwz   r17, [r1 + PTBSP_FRAME_R17]
    l.lwz   r19, [r1 + PTBSP_FRAME_R19]
    l.lwz   r21, [r1 + PTBSP_FRAME_R21]
    l.lwz   r23, [r1 + PTBSP_FRAME_R23]
    l.lwz   r25, [r1 + PTBSP_FRAME_R25]
    l.lwz   r27, [r1 + PTBSP_FRAME_R27]
    l.lwz   r29, [r1 + PTBSP_FRAME_R29]
    l.lwz   r31, [r1 + PTBSP_FRAME_R31]
    l.addi  r1, r1, PTBSP_RED_ZONE + PTBSP_FRAME_SIZE
    l.rfe

; default_handler(frame): exits with 128 + the number, 16 more for an
; interrupt's own number, so a run shows which trap had no handler.
default_handler:
    l.lwz   r4, [r3 + PTBSP_FRAME_INTERRUPT]
    l.lwz   r3, [r3 + PTBSP_FRAME_NUMBER]
    l.slli  r4, r4, 4
    l.add   r3, r3, r4
    l.j     _exit
    l.addi  r3, r3, 128

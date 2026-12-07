; RV32I's trap entry (plan 0.3:E6.T3), written out by ptbsp after the
; start-up code and the generated part: the PTBSP_FRAME_* layout from the
; machine file's abi block, a weak <name>_handler for each exception and
; interrupt, and ptbsp_exceptions and ptbsp_interrupts, their tables by
; number. mtvec (direct mode) points every trap at ptbsp_trap, which saves
; the frame, calls the handler with the frame in a0 (default_handler when
; the program has none), restores mepc and mstatus from the frame, so a
; handler may change them, and returns with MRET.

.GLOBAL ptbsp_trap
.weak default_handler

.TEXT
.ALIGN 4
ptbsp_trap:
    ADDI    R2, R2, -(PTBSP_RED_ZONE + PTBSP_FRAME_SIZE)
    SW      R1, [R2 + PTBSP_FRAME_R1]
    SW      R5, [R2 + PTBSP_FRAME_R5]
    SW      R6, [R2 + PTBSP_FRAME_R6]
    SW      R7, [R2 + PTBSP_FRAME_R7]
    SW      R10, [R2 + PTBSP_FRAME_R10]
    SW      R11, [R2 + PTBSP_FRAME_R11]
    SW      R12, [R2 + PTBSP_FRAME_R12]
    SW      R13, [R2 + PTBSP_FRAME_R13]
    SW      R14, [R2 + PTBSP_FRAME_R14]
    SW      R15, [R2 + PTBSP_FRAME_R15]
    SW      R16, [R2 + PTBSP_FRAME_R16]
    SW      R17, [R2 + PTBSP_FRAME_R17]
    SW      R28, [R2 + PTBSP_FRAME_R28]
    SW      R29, [R2 + PTBSP_FRAME_R29]
    SW      R30, [R2 + PTBSP_FRAME_R30]
    SW      R31, [R2 + PTBSP_FRAME_R31]

    ; mcause: bit 31 says an interrupt, the rest is its number
    CSRR    R5, mcause
    SRLI    R6, R5, 31
    SW      R6, [R2 + PTBSP_FRAME_INTERRUPT]
    SLLI    R5, R5, 1
    SRLI    R5, R5, 1
    SW      R5, [R2 + PTBSP_FRAME_NUMBER]
    CSRR    R7, mepc
    SW      R7, [R2 + PTBSP_FRAME_PC]
    CSRR    R7, mstatus
    SW      R7, [R2 + PTBSP_FRAME_STATUS]

    ; the handler from its table, or default_handler for a number past the
    ; table's end or an entry of 0
    LA      R11, default_handler
    BNE     R6, R0, .Lirq
    LI      R7, PTBSP_EXCEPTION_COUNT
    LA      R6, ptbsp_exceptions
    J       .Lindex
.Lirq:
    LI      R7, PTBSP_INTERRUPT_COUNT
    LA      R6, ptbsp_interrupts
.Lindex:
    BGEU    R5, R7, .Lcall
    SLLI    R5, R5, 2
    ADD     R6, R6, R5
    LW      R6, [R6 + 0]
    BEQ     R6, R0, .Lcall
    MV      R11, R6
.Lcall:
    MV      R10, R2                 ; the frame
    JALR    R1, R11, 0

    LW      R5, [R2 + PTBSP_FRAME_PC]
    CSRW    mepc, R5
    LW      R5, [R2 + PTBSP_FRAME_STATUS]
    CSRW    mstatus, R5
    LW      R1, [R2 + PTBSP_FRAME_R1]
    LW      R5, [R2 + PTBSP_FRAME_R5]
    LW      R6, [R2 + PTBSP_FRAME_R6]
    LW      R7, [R2 + PTBSP_FRAME_R7]
    LW      R10, [R2 + PTBSP_FRAME_R10]
    LW      R11, [R2 + PTBSP_FRAME_R11]
    LW      R12, [R2 + PTBSP_FRAME_R12]
    LW      R13, [R2 + PTBSP_FRAME_R13]
    LW      R14, [R2 + PTBSP_FRAME_R14]
    LW      R15, [R2 + PTBSP_FRAME_R15]
    LW      R16, [R2 + PTBSP_FRAME_R16]
    LW      R17, [R2 + PTBSP_FRAME_R17]
    LW      R28, [R2 + PTBSP_FRAME_R28]
    LW      R29, [R2 + PTBSP_FRAME_R29]
    LW      R30, [R2 + PTBSP_FRAME_R30]
    LW      R31, [R2 + PTBSP_FRAME_R31]
    ADDI    R2, R2, PTBSP_RED_ZONE + PTBSP_FRAME_SIZE
    MRET

; default_handler(frame): exits with 128 + the number, 16 more for an
; interrupt's own number, so a run shows which trap had no handler.
default_handler:
    LW      R5, [R10 + PTBSP_FRAME_INTERRUPT]
    LW      R10, [R10 + PTBSP_FRAME_NUMBER]
    SLLI    R5, R5, 4
    ADD     R10, R10, R5
    ADDI    R10, R10, 128
    J       _exit

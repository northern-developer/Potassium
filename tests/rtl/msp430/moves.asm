; MOV's forms, PUSH and POP (SP itself too), CALL, RET, and JNE taken and
; not taken, by label (by number: absolute.asm, as -f elf can't relocate
; that).
        .GLOBAL _start
_start:
        MOV  SP, 0x0600

        MOV  R4, 0x1234
        MOV  R5, R4
        MOV  R6, 0xFFFF
        MOV  R7, data           ; an address as the source
        MOV  SR, 0x0107
        MOV  R8, R6             ; MOV leaves the flags
        AND  R7, data
        CMP  R7, data
        MOV  R9, SP
        MOV  R10, SR

        PUSH R4
        PUSH R6
        POP  R11
        POP  R12
        PUSH SP                 ; SLAU144K, figure 3-5
        POP  R13
        PUSH SP
        POP  SP
        PUSH R4
        POP  SP
        MOV  SP, 0x0600

        CALL far
        CALL near
        MOV  R14, 3
        MOV  SP, 0x0202
        PUSH R14
        MOV  SR, 0
loop:   INC  [0x0200]
        POP  R15
        PUSH R15
        CMP  R15, 8
        JNE  loop
        MOV  SR, 0
end:    JNE  end

near:   INC  [data]
        RET

far:    MOV  R14, 0x0F00
        RET

        .SECTION .bss
data:
        .ZERO 2

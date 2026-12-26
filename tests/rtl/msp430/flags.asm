; CMP, AND and INC: their flags, at the signed and unsigned edges. SR is
; loaded between cases, all of C, Z, N and V first clear, then set.
        .GLOBAL _start
_start:
        MOV  SP, 0x0600

; CMP dst, src with SR = 0x0000
        MOV  R4, 0x0000
        MOV  SR, 0x0000
        CMP  R4, 0x0000
        MOV  R4, 0x0001
        MOV  SR, 0x0000
        CMP  R4, 0x0000
        MOV  R4, 0x0000
        MOV  SR, 0x0000
        CMP  R4, 0x0001
        MOV  R4, 0x7FFF
        MOV  SR, 0x0000
        CMP  R4, 0x7FFF
        MOV  R4, 0x8000
        MOV  SR, 0x0000
        CMP  R4, 0x8000
        MOV  R4, 0x7FFF
        MOV  SR, 0x0000
        CMP  R4, 0x8000
        MOV  R4, 0x8000
        MOV  SR, 0x0000
        CMP  R4, 0x7FFF
        MOV  R4, 0x8000
        MOV  SR, 0x0000
        CMP  R4, 0x0001
        MOV  R4, 0x7FFF
        MOV  SR, 0x0000
        CMP  R4, 0xFFFF
        MOV  R4, 0xFFFF
        MOV  SR, 0x0000
        CMP  R4, 0x7FFF
        MOV  R4, 0xFFFF
        MOV  SR, 0x0000
        CMP  R4, 0x0001
        MOV  R4, 0x0001
        MOV  SR, 0x0000
        CMP  R4, 0xFFFF
        MOV  R4, 0x1234
        MOV  SR, 0x0000
        CMP  R4, 0x1235

; AND: C is NOT Z, V is cleared
        MOV  R5, 0x0000
        MOV  SR, 0x0000
        AND  R5, 0x0000
        MOV  R5, 0xFFFF
        MOV  SR, 0x0000
        AND  R5, 0x8000
        MOV  R5, 0x00F0
        MOV  SR, 0x0000
        AND  R5, 0x000F
        MOV  R5, 0x1234
        MOV  SR, 0x0000
        AND  R5, 0xFFFF
        MOV  R5, 0x8000
        MOV  SR, 0x0000
        AND  R5, 0x8001

; INC: PUSH puts the value at 0x0200, INC changes it, POP reads it back
        MOV  R6, 0x0000
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0000
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x7FFF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0000
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x8000
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0000
        INC  [0x0200]
        POP  R7
        MOV  R6, 0xFFFF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0000
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x00FF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0000
        INC  [0x0200]
        POP  R7
        MOV  SR, 0x0000
        INC  [counter]

; CMP dst, src with SR = 0x0107
        MOV  R4, 0x0000
        MOV  SR, 0x0107
        CMP  R4, 0x0000
        MOV  R4, 0x0001
        MOV  SR, 0x0107
        CMP  R4, 0x0000
        MOV  R4, 0x0000
        MOV  SR, 0x0107
        CMP  R4, 0x0001
        MOV  R4, 0x7FFF
        MOV  SR, 0x0107
        CMP  R4, 0x7FFF
        MOV  R4, 0x8000
        MOV  SR, 0x0107
        CMP  R4, 0x8000
        MOV  R4, 0x7FFF
        MOV  SR, 0x0107
        CMP  R4, 0x8000
        MOV  R4, 0x8000
        MOV  SR, 0x0107
        CMP  R4, 0x7FFF
        MOV  R4, 0x8000
        MOV  SR, 0x0107
        CMP  R4, 0x0001
        MOV  R4, 0x7FFF
        MOV  SR, 0x0107
        CMP  R4, 0xFFFF
        MOV  R4, 0xFFFF
        MOV  SR, 0x0107
        CMP  R4, 0x7FFF
        MOV  R4, 0xFFFF
        MOV  SR, 0x0107
        CMP  R4, 0x0001
        MOV  R4, 0x0001
        MOV  SR, 0x0107
        CMP  R4, 0xFFFF
        MOV  R4, 0x1234
        MOV  SR, 0x0107
        CMP  R4, 0x1235

; AND: C is NOT Z, V is cleared
        MOV  R5, 0x0000
        MOV  SR, 0x0107
        AND  R5, 0x0000
        MOV  R5, 0xFFFF
        MOV  SR, 0x0107
        AND  R5, 0x8000
        MOV  R5, 0x00F0
        MOV  SR, 0x0107
        AND  R5, 0x000F
        MOV  R5, 0x1234
        MOV  SR, 0x0107
        AND  R5, 0xFFFF
        MOV  R5, 0x8000
        MOV  SR, 0x0107
        AND  R5, 0x8001

; INC: PUSH puts the value at 0x0200, INC changes it, POP reads it back
        MOV  R6, 0x0000
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0107
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x7FFF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0107
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x8000
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0107
        INC  [0x0200]
        POP  R7
        MOV  R6, 0xFFFF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0107
        INC  [0x0200]
        POP  R7
        MOV  R6, 0x00FF
        MOV  SP, 0x0202
        PUSH R6
        MOV  SR, 0x0107
        INC  [0x0200]
        POP  R7
        MOV  SR, 0x0107
        INC  [counter]

        MOV  SR, 0
end:    JNE  end

        .SECTION .bss
counter:
        .ZERO 2

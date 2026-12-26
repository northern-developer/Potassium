; MOV, ADD, SUB, AND, CMP, PUSH, POP and INC in every form, over the eight
; registers. RET returns to the start-up stub.
.TEXT
.GLOBAL prog
prog:
    MOV R0, 0x80000000
    MOV R1, 0x7FFFFFFF
    MOV R2, 0xFFFFFFFF
    MOV R3, R1
    MOV R5, value               ; MOV reg, label
    MOV R6, R0
    MOV R7, R5
    ADD R3, 0x7FFFFFFF          ; signed overflow
    ADD R2, 0x101               ; carry
    ADD R1, value               ; ADD reg, label
    SUB R2, 0x1000              ; borrow
    SUB R6, value
    SUB R7, 0x12345678
    AND R1, 0x0F0F0F0F          ; A undefined until the next ADD/SUB/CMP/INC
    PUSH R1
    AND R3, value
    MOV R1, R3
    CMP R3, 0x12345678
    CMP R5, value
    AND R2, 0x100
    ADD R5, 0x80000000
    PUSH R0
    PUSH R2
    PUSH R3
    PUSH R4
    PUSH R5
    PUSH R6
    PUSH R7
    POP R0
    POP R1
    POP R2
    POP R3
    POP R5
    POP R6
    POP R7
    POP R1
    INC [value]                 ; INC [label]
    INC [0x4000]                ; INC [number]
    MOV R6, R4                  ; read both back through POP
    MOV R4, value
    POP R3
    MOV R4, 0x4000
    POP R7
    MOV R4, R6
    RET
.DATA
value:
    .WORD 0xFFFF
    .WORD 0x7FFF

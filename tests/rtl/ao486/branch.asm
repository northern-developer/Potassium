; JNE (near, and rel32 to another file's label), CALL and RET.
; Every instruction here and in branch_far.asm runs.
.TEXT
.GLOBAL prog
.GLOBAL back
.EXTERN away
.EXTERN leaf
prog:
    MOV R1, 0x3000
    MOV R3, 0x0
near_loop:
    ADD R3, 0x11111111
    CALL bump                   ; CALL local
    SUB R1, 0x1000
    JNE near_loop               ; taken twice, then not
    CALL leaf                   ; CALL another file
    CMP R3, 0x1000
    JNE away                    ; JNE another file, taken
back:
    RET
bump:
    ADD R3, 0x100
    RET

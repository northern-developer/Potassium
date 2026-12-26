; branch.asm's other file.
.TEXT
.GLOBAL away
.GLOBAL leaf
.EXTERN back
leaf:
    ADD R3, 0x1000
    RET
away:
    MOV R5, 0x5555
    CMP R5, 0x1000
    JNE back

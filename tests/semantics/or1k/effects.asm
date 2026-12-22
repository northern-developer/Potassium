; OR1K: the SPRs' write effects (plan 0.3:E18.T63). A write to NPC jumps
; there (`jump`): the instruction after the write doesn't run. PICSR's
; bits are its lines' levels (`levelStatus`): a write leaves it as it is.
        l.ori    R5, R0, lo(there)
        l.mtspr  R0, R5, 16         ; NPC: on at there
        l.ori    R6, R0, 1          ; not run
there:  l.movhi  R7, 0xFFFF
        l.ori    R7, R7, 0xFFFF
        l.mtspr  R0, R7, 0x4802     ; PICSR
        l.mfspr  R8, R0, 0x4802
        l.trap 0                    ; expect: R6 = 0
        ; expect: R8 = 0

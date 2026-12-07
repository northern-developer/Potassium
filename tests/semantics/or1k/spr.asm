; OR1K: special registers through reg(spr, ...) (plan 0.3:E1.T1): by
; name, by number, and at an address computed from rA | K.
        l.ori    R3, R0, 0x1234
        l.mtspr  R0, R3, EPCR       ; SPR 32
        l.mfspr  R10, R0, 32
        l.ori    R5, R0, 0x20
        l.mfspr  R11, R5, 0         ; 0x20 | 0 is EPCR
        l.ori    R4, R0, 0x5678
        l.mtspr  R5, R4, 0          ; EPCR again, computed
        l.mfspr  R12, R0, EPCR
        l.trap 0                    ; expect: R10 = 0x1234
        ; expect: R11 = 0x1234
        ; expect: R12 = 0x5678

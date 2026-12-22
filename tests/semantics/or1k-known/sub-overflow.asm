; OR1K: l.sub's overflow (plan 0.3:E18.T19). The architecture manual sets
; SR.OV when the signed difference overflows; QEMU's or1k never does. Each
; l.sub's SR is read into a register, so the difference shows in R6, R8
; and R10.
        l.movhi  R3, 0x8000         ; the most negative number
        l.ori    R4, R0, 1
        l.sub    R5, R3, R4         ; min - 1: overflows
        l.mfspr  R6, R0, 17
        l.sub    R7, R4, R3         ; 1 - min: overflows, and borrows
        l.mfspr  R8, R0, 17
        l.sub    R9, R0, R3         ; 0 - min: overflows, and borrows
        l.mfspr  R10, R0, 17
        l.sub    R11, R4, R4        ; neither
        l.mfspr  R12, R0, 17
        l.sub    R13, R0, R4        ; borrows only
        l.trap   0                  ; expect: R6 = 0x8801
        ; expect: R8 = 0x8c01
        ; expect: R10 = 0x8c01
        ; expect: R12 = 0x8001
        ; expect: CY = 1
        ; expect: OV = 0

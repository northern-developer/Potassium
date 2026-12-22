; RV32I: a WARL field (plan 0.3:E18.T63). mstatus.MPP written 2, a mode
; RV32I hasn't, keeps the mode it had; the rest of the write is taken.
        LI     R5, 0x1800           ; MPP: machine
        CSRRS  R0, mstatus, R5
        LI     R6, 0x1080           ; MPP 2, MPIE
        CSRRW  R0, mstatus, R6
        CSRRS  R7, mstatus, R0      ; expect: R7 = 0x1880
        EBREAK

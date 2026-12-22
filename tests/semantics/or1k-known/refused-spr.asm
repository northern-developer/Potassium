; OR1K: an SPR access refused in user mode (plan 0.3:E18.T19). The system
; file follows the architecture manual: illegal, EPCR and EEAR the refused
; instruction's address. QEMU's or1k saves the next instruction's in both.
; org: 0x100
        .ORG 0x100
        l.j      main
        l.nop

        .ORG 0x700                  ; illegal
        l.mfspr  R20, R0, 32        ; EPCR
        l.mfspr  R21, R0, 48        ; EEAR
        l.addi   R23, R23, 1
        l.mtspr  R0, R26, 32        ; return where R26 says
        l.rfe

        .ORG 0x1000
main:
        l.ori    R5, R0, 0x8000
        l.mtspr  R0, R5, 64         ; ESR: user mode
        l.ori    R6, R0, lo(user)
        l.mtspr  R0, R6, 32         ; EPCR: user
        l.rfe

        .ORG 0x1100
user:
        l.ori    R26, R0, lo(back)
        l.ori    R7, R0, 0x8001
        l.mtspr  R0, R7, 17         ; SR from user mode: illegal
back:   l.addi   R19, R0, 1
        l.trap   0                  ; expect: R20 = 0x1108
        ; expect: R21 = 0x1108
        ; expect: R23 = 1
        ; expect: R19 = 1

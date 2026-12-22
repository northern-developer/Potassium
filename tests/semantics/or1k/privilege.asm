; OR1K: privilege and the SPRs' own rules, from its system file (plan
; 0.3:E18.T59). In supervisor mode, SR's FO bit stays set whatever is
; written, and a write to VR, read-only, leaves it; in user mode, an
; l.mtspr to SR is illegal and leaves SR. The architecture manual and QEMU
; save different EPCRs and EEARs for the refused l.mtspr (plan
; 0.3:E18.T19), so the handler returns where R26 says and reads neither;
; VR's value is QEMU's own, so only its being unchanged is kept.
; org: 0x100
        .ORG 0x100
        l.j      main
        l.nop

        .ORG 0x700                  ; illegal
        l.mfspr  R22, R0, 64        ; ESR: user mode's SR
        l.mfspr  R24, R0, 17        ; SR in the handler
        l.addi   R23, R23, 1
        l.mtspr  R0, R26, 32        ; return where R26 says
        l.rfe

        .ORG 0x1000
main:
        l.ori    R3, R0, 0x0001
        l.mtspr  R0, R3, 17         ; SR = SM alone: FO stays set
        l.mfspr  R10, R0, 17
        l.mfspr  R11, R0, 0         ; VR
        l.ori    R4, R0, 0x5555
        l.mtspr  R0, R4, 0          ; VR is read-only: the write is lost
        l.mfspr  R12, R0, 0
        l.sub    R13, R12, R11      ; 0: VR unchanged
        l.or     R11, R0, R0
        l.or     R12, R0, R0
        l.ori    R5, R0, 0x8000
        l.mtspr  R0, R5, 64         ; ESR: user mode
        l.ori    R6, R0, lo(user)
        l.mtspr  R0, R6, 32         ; EPCR: user
        l.rfe

        .ORG 0x1100
user:
        l.ori    R26, R0, lo(back)
        l.ori    R7, R0, 0x8001
bad:    l.mtspr  R0, R7, 17         ; SR from user mode: illegal, SR kept
back:   l.addi   R19, R0, 1
        l.trap   0                  ; expect: R10 = 0x8001
        ; expect: R13 = 0
        ; expect: R22 = 0x8000
        ; expect: R23 = 1
        ; expect: R24 = 0x8001
        ; expect: R19 = 1
        ; expect: SR = 0x8000

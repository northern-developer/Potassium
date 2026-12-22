; OR1K: misaligned loads and stores (plan 0.3:E18.T19). The architecture
; manual raises alignment, EEAR the address; QEMU's or1k never traps, so
; its load gives a value, its store writes, and the handler doesn't run.
; org: 0x100
        .ORG 0x100
        l.j      main
        l.nop

        .ORG 0x600                  ; alignment
        l.mfspr  R20, R0, 32        ; EPCR
        l.mfspr  R21, R0, 48        ; EEAR
        l.addi   R23, R23, 1
        l.mtspr  R0, R26, 32        ; return where R26 says
        l.rfe

        .ORG 0x1000
main:
        l.movhi  R3, 0x10
        l.ori    R4, R0, 0x77
        l.sw     0(R3), R4          ; aligned: 0x00000077 at 0x100000
        l.ori    R26, R0, lo(back1)
        l.lwz    R5, 2(R3)          ; misaligned load: R5 isn't written
back1:  l.ori    R26, R0, lo(back2)
        l.sh     1(R3), R4          ; misaligned store: nothing is written
back2:  l.trap   0                  ; expect: R20 = 0x1018
        ; expect: R21 = 0x100001
        ; expect: R23 = 2
        ; expect: R5 = 0
        ; expect: mem32[0x100000] = 0x77

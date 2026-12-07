; OR1K: exceptions taken as its system file says (plan 0.3:E1.T1). An
; l.sys, one in a jump's delay slot, then user mode, where reading an
; SPR is illegal, and a word that is no instruction. The handlers sit at
; their vectors, so it starts at the reset vector. QEMU saves the next
; instruction's address for the SPR read, the architecture manual this
; one's: the handler returns where R26 says, and only the second
; illegal's EPCR is checked.
; org: 0x100
        .ORG 0x100
        l.j      main
        l.nop

        .ORG 0x700                  ; illegal
        l.mfspr  R20, R0, 32        ; EPCR
        l.mfspr  R21, R0, 48        ; EEAR
        l.mfspr  R22, R0, 64        ; ESR: user mode's SR
        l.addi   R23, R23, 1
        l.mtspr  R0, R26, 32        ; return where R26 says
        l.rfe

        .ORG 0xC00                  ; syscall
        l.mfspr  R10, R0, 32        ; EPCR
        l.mfspr  R11, R0, 64        ; ESR
        l.mfspr  R12, R0, 17        ; SR in the handler
        l.addi   R13, R13, 1
        l.andi   R15, R12, 0x2000   ; DSX: taken in a delay slot?
        l.sfeq   R15, R0
        l.bf     done
        l.nop
        l.ori    R16, R0, 0x1100    ; in a delay slot: return to "after", past the jump
        l.mtspr  R0, R16, 32
done:   l.rfe

        .ORG 0x1000
main:
        l.addi   R13, R0, 0
        l.sys    1                  ; EPCR is the next instruction
        l.addi   R14, R0, 7
        l.or     R17, R10, R0
        l.or     R18, R12, R0
        l.j      after
        l.sys    2                  ; in the delay slot: EPCR is the l.j, SR.DSX set

        .ORG 0x1100
after:
        l.ori    R3, R0, 0x8000
        l.mtspr  R0, R3, 64         ; ESR: user mode
        l.ori    R4, R0, lo(user)
        l.mtspr  R0, R4, 32         ; EPCR: user
        l.rfe

        .ORG 0x1200
user:
        l.addi   R19, R0, 1
        l.ori    R26, R0, lo(back1)
        l.mfspr  R25, R0, 17        ; SR, from user mode: illegal, and R25 isn't written
back1:  l.ori    R26, R0, lo(back2)
bad:    .LONG    0xFC000000         ; no instruction: illegal, EPCR and EEAR its address
back2:  l.trap   0                  ; expect: R17 = 0x1008
        ; expect: R18 = 0x8001
        ; expect: R10 = 0x1014
        ; expect: R11 = 0x8001
        ; expect: R12 = 0xA001
        ; expect: R13 = 2
        ; expect: R14 = 7
        ; expect: R19 = 1
        ; expect: R20 = 0x1210
        ; expect: R21 = 0x1210
        ; expect: R22 = 0x8000
        ; expect: R23 = 2
        ; expect: R25 = 0
        ; expect: SR = 0x8000
        ; expect: PC = 0x1214

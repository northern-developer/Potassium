; The forms that name an address by number: JNE, taken and not, and CALL.
; Assembled with -f srec, so the numbers are addresses.
        .ORG 0xF000
_start:
        MOV  SP, 0x0600
        MOV  SR, 0
        JNE  0xF00E             ; taken, over the next MOV
        MOV  R4, 0xDEAD
        MOV  SR, 0x0002         ; at 0xF00E: Z is set
        JNE  0xF00E             ; not taken
        CALL 0xF020
        MOV  SR, 0
end:    JNE  end

        .ORG 0xF020
        MOV  R5, 0x0F00
        RET

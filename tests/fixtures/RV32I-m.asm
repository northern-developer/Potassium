# RV32I's M extension (plan 0.3:E20.T28): the eight multiply and divide
# instructions, each with low and high register numbers, in every field.
# Read by ptasm (--model virt) as written and by GNU as and llvm-mc for
# rv32im, registers "rN" rewritten as "xN"; the .text bytes must agree
# (tests/cmake/isa_reference.cmake). The arch string is GNU as's own for
# -march=rv32im.

.attribute arch, "rv32i2p1_m2p0_zmmul1p0"
.text

start:
    mul     r1, r2, r3
    mul     r31, r0, r31
    mulh    r1, r2, r3
    mulh    r31, r31, r0
    mulhsu  r1, r2, r3
    mulhsu  r0, r31, r31
    mulhu   r1, r2, r3
    mulhu   r16, r15, r17
    div     r1, r2, r3
    div     r31, r31, r31
    divu    r1, r2, r3
    divu    r30, r1, r29
    rem     r1, r2, r3
    rem     r5, r10, r20
    remu    r1, r2, r3
    remu    r31, r30, r29

# The three-way check's GCC program: a stack, main, then the breakpoint.
        l.movhi r1, hi(0x100000)
        l.ori   r1, r1, lo(0x100000)
        l.jal   main
        l.nop
        l.trap  0

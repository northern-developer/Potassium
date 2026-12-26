# 0.3:E19: Renode

**Status:** Assigned (2026-11-16)

**Track:** export-targets

**Was:** 0.3:E2

## Goal

A Renode CPU model from the same machine file, debuggable through
Renode's GDB server.

Moved from 0.2:E11 (2026-11-17), whose T1 (a ptasm program debugged
under QEMU and Renode) shipped in 0.1.3 and stays there. A1 and A2 were
0.2:E11.A2 and A3.

## Done when

- `ptsim renode` writes RV32I's Renode CPU, run in stock Renode beside the CPU Renode
  ships (T25), checked against the stock models (T87), on a platform `ptbsp` writes (T86), debugged
  with LLDB and GDB by ABI register names (T26). RTL co-simulation (T27) is the
  separate route for a CPU with RTL.

## Tickets

- E19.T25: A generated Renode CPU model -- Completed (2026-12-24) -- ptsim renode writes RV32I's Renode CPU; it runs beside the stock RiscV32, the same PC and registers
- E19.T26: Debugging through Renode's GDB server -- Completed (2026-12-24) -- LLDB and GDB debug the generated CPU in Renode by ABI names; a breakpoint inside a block now stops
- E19.T27: RTL co-simulation -- Assigned (2026-12-23) -- for 0.3.5, after T94's research session
- E19.T85: The Renode model's design -- Completed (2026-12-23) -- decided with the user; the spike and the translator comparison recorded
- E19.T86: ptbsp writes a Renode platform -- Completed (2026-12-24) -- ptbsp writes board.repl; the RV32I board programs end in Renode as under QEMU
- E19.T87: The Renode model checked against the stock models -- Completed (2026-12-24) -- 54cdeef and 9abfc31; the check passed at 9abfc31, ptsim-renode-stock 127 s
- E19.T97: ptbsp's Renode platform names privileged spec 1.12 -- Completed (2026-12-24) -- 068144b; the check passed at 9abfc31
- E19.T109: 0.3.4's review: six fixes in the emulator targets -- Completed (2026-12-25) -- 2026-12-25; the commit check passed
- E19.T124: 0.3.4's second review: five fixes -- Completed (2026-12-25) -- 2026-12-25


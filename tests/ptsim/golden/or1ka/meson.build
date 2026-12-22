# QEMU's build of the target for OR1K.json, written by ptsim; don't edit it.
# SPDX-License-Identifier: MIT
# The machine file it was written from keeps its own licence.

gen = decodetree.process('insns.decode')

or1ka_ss = ss.source_set()
or1ka_ss.add(gen)
or1ka_ss.add(files('cpu.c', 'helper.c', 'translate.c'))

target_arch += {'or1ka': or1ka_ss}
target_system_arch += {'or1ka': ss.source_set()}

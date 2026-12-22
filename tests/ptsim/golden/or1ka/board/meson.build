# QEMU's build of the target's boards for OR1K.json, written by ptsim; don't edit it.
# SPDX-License-Identifier: MIT
# The machine file it was written from keeps its own licence.

or1ka_hw_ss = ss.source_set()
or1ka_hw_ss.add(when: 'CONFIG_OR1KA_OR1K_VIRT', if_true: files('or1k-virt.c'))

hw_arch += {'or1ka': or1ka_hw_ss}

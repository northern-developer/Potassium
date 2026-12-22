# Golden files

Recorded output that `test_examples` compares ptasm's output with, byte for byte: each
example's listing, trace and writer output (`-f bin`, `hex`, `srec`, `elf`). They are
characterization tests: they catch a change in output; they don't prove it right.

**`AMD64.elf.expected` is a test fixture, not shipped code.** It is the ELF relocatable
object ptasm writes for `examples/AMD64.asm`. Nothing runs it: the test compares bytes,
and the link test (`docs/cpus/AMD64.md`) links a fresh object from the same source.
Scanners that flag binary files in a repository (OpenSSF Scorecard's Binary-Artifacts)
find this file. That finding is accepted, for this reason.

**Regenerating one** (only when the output is meant to change): run the real CLI, never
edit by hand, the way the test calls it; for the ELF object:

```sh
build/test/ptasm -m machines/AMD64.json -f elf --no-ident \
    -o tests/golden/AMD64.elf.expected examples/AMD64.asm
```

Then `scripts/verify.sh --allow-golden-changes` (`docs/GETTING_STARTED.md`, "Golden
files").

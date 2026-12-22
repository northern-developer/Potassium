# Cybersecurity

ptasm's attack surface, its supply chain and how a vulnerability is
handled: what an organisation applying ISO/SAE 21434 needs to know of a
tool in its development (its clauses on distributed activities and on
vulnerability management). It is a description for that analysis, not a
claim of compliance.

## 1. What ptasm does with its inputs

ptasm is a command-line program. It reads files, writes files and
exits; it opens no network connection, runs no other program and
executes nothing it reads.

| Input | Read from | Trust |
|---|---|---|
| The source | the file named on the command line | untrusted: may be crafted |
| Files the source includes (`.include`) | the path as written, then each `--include-dir`; an absolute path or `..` is followed | untrusted |
| The machine file and the files it includes (`include`) | `-m`'s path or name; included paths from the including file's folder, absolute paths and `..` followed | untrusted where the user didn't write it |
| The command line, `$PTASM_MACHINES` | the user's shell | trusted: the user's own |

| Output | Where |
|---|---|
| The object or image | `-o`'s path, or the source's with the format's extension |
| The listing | `-l`'s path, or stdout |
| The make rule | `-MF`'s path, or the output's with `.d` |
| Messages | stderr |

Nothing else is written. With any error, no output file is written at
all (`docs/SPEC.md` §9).

## 2. The attack surface

**A crafted source or machine file** is the threat that matters:

- **Memory safety.** Both are parsed by ANTLR-generated parsers and
  ptasm's own C++. Every change runs the whole test suite under
  AddressSanitizer and UndefinedBehaviorSanitizer, and every release
  runs each example under Valgrind and fuzzes both inputs with
  libFuzzer (`tests/fuzz/`: the source in both syntaxes against two
  CPUs and every output format; a machine file as the command line
  loads it, then a source against it). Each input that once found a
  defect is replayed by every run (`tests/fuzz/regressions/`).
  `docs/KNOWN_DEFECTS.md` lists the memory errors found in published
  releases ("Undefined behaviour").
- **Reading files.** A source's `.include` and a machine file's
  `include` can name any file the user running ptasm can read, and
  parts of it can appear in messages and in the listing. Assembling a
  source or machine file from someone else is like compiling it: run
  ptasm with no more access than the build needs.
- **Size and time.** Every value is checked against its field and every
  address against the CPU's address width and the output format's, so a
  source can't make an image larger than its addresses allow;
  relaxation only grows lines, so it ends; the assembler's cost is
  checked to grow linearly with its source (`perf-scaling-rv32i`). A
  source can still ask for a large flat image (`.ORG` near the top of
  the address space with `-p`), up to the CPU's address width.
- **Wrong output** is not a security fault ptasm can detect: an object
  that differs from what its source says is a defect, found by the
  checks in `docs/VERIFICATION.md` and the validation kit, and listed
  in `docs/KNOWN_DEFECTS.md` once released.

## 3. The supply chain

- **Dependencies**: each pinned by version (`docs/CONFIGURATION.md` §4),
  CPM's script and the ANTLR tool by SHA-256; listed with versions and
  licences in the software bill of materials,
  `docs/qualification/sbom.cdx.json` (CycloneDX), checked current by
  `ctest`. Upstream tags can move: a build that must not change keeps
  the fetched copies and their hashes (`docs/GETTING_STARTED.md`,
  "Building the same ptasm again").
- **ptasm's own releases**: signed tags from 0.2.5
  (`docs/qualification/allowed_signers`), each release's commit
  carrying its verification report; from 0.3.1, each file of the
  GitHub Release signed with the same key (`<file>.sig`).
- **What the build trusts**: the compiler, CMake and the fetched
  packages, as any C++ build does; their versions are in each
  verification report and `docs/qualification/TOOLS.md`.

## 4. Vulnerability handling

A vulnerability is reported privately through GitHub (`SECURITY.md`),
fixed in the next release, and, once released, listed in
`docs/KNOWN_DEFECTS.md` with the versions affected and a workaround
(`docs/PROCESS.md` §1). The latest release is the one maintained.

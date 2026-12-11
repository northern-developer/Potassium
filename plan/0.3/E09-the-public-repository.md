# 0.3:E9: The public repository

**Status:** Completed -- its open items continue in 0.3:E21

## Goal

The public repository shows at a glance that ptasm builds, passes its tests and is
maintained: a passing check on each release commit and tag, a Releases page with the
evidence attached, a citation file and badges.

## Tickets


## Addenda

### A1: The API docs in the commit tier when a public header changes

**Status:** Completed (2026-12-07) -- `verify.sh` builds the `docs` preset first when
`include/ptasm/` has uncommitted changes, or with `--docs`

Approved by the user (2026-12-07), as proposed: 0.3.1's release check failed at its last
stage, the API documentation, on seven doc comments written during 0.3.1, though every
commit tier had passed; the release needed a second full pass. Built after 0.3.1's push,
so the release commit stayed the tree its check passed.

- **Type:** change
- **Requirements:** none: the verification process (`docs/VERIFICATION.md` §2), not ptasm
- **Verified by:** seen failing on a doc comment with `<name>` in a changed header,
  before the presets build; `verify.sh` passing with `--docs`
- **Released in:** 0.3.2

The stage runs first, since it takes seconds and the presets take minutes. Without
Doxygen it is skipped and says so: a contributor may not have it; the release tier still
requires it.

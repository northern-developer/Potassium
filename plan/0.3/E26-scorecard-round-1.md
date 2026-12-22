# 0.3:E26: Scorecard, round 1

**Status:** Assigned (2026-12-11) -- approved by the user

**Track:** release

## Goal

OpenSSF Scorecard's first run on the public repository (5.1, 2026-12-07, unpublished)
raised on every check ptasm can raise itself; the user's own GitHub steps (branch
protection, the Best Practices form) listed for the user; the score published only once
it is good.

## Tickets

- E26.T51: SECURITY.md links private vulnerability reporting and the issues page -- Completed (2026-12-18) -- the links are in; the Scorecard part of Done when is read at the next run, after 0.3.3's push
- E26.T52: Dependabot for the workflows' pinned actions -- Completed (2026-12-13) -- `.github/dependabot.yml` updates the workflows' pinned actions weekly; PROCESS.md says how its pull requests are reviewed
- E26.T53: Signed release assets -- Completed (2026-12-11) -- every file of 0.3.1's and 0.3.2's Releases signed (namespace file); allowed_signers allows it; SECURITY.md says how to check a download
- E26.T54: CodeQL on each push -- Completed (2026-12-13) -- `.github/workflows/codeql.yml` runs CodeQL's security-extended queries on each push to main, each pull request and weekly; its first run follows 0.3.3's push
- E26.T55: The golden ELF recorded as a test fixture -- Completed (2026-12-13) -- `tests/golden/README.md` records the ELF golden file as a test fixture and how it is regenerated; Scorecard's Binary-Artifacts finding accepted
- E26.T56: The Best Practices answers, for the user -- Completed (2026-12-13) -- the answers to all 67 passing criteria are with the user, outside the repository; one MUST unmet (repo_interim), two smaller gaps proposed
- E26.T61: SECURITY.md says how soon a report is acknowledged -- Completed (2026-12-19) -- `SECURITY.md` says a report is acknowledged within 14 days
- E26.T65: Interim snapshots in the public repository -- Completed (2026-12-22) -- two interim snapshots per release in the release procedure; repo_interim answered
- E26.T66: Compiler warning flags on ptasm's own sources -- Completed (2026-12-22) -- -Wall -Wextra -Wpedantic on ptasm's own targets, errors in the test preset; GCC 15 and Clang 21 clean


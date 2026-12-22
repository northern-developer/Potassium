# Problems, changes and the plan

How a defect is reported and fixed, how a change is asked for and made,
and how the plan records the project: Automotive SPICE's SUP.9 (problem
resolution), SUP.10 (change request management) and MAN.3 (project
management). What every change must satisfy is in `CONTRIBUTING.md`;
how it is verified, `docs/VERIFICATION.md`.

## 1. A problem

1. **Reported.** A defect is reported as a GitHub issue; a vulnerability
   through GitHub's private vulnerability reporting (`SECURITY.md`,
   which says what a report needs). Problems found while building are
   logged as they are found, and so are CodeQL's findings in the
   repository's code scanning (`.github/workflows/codeql.yml`); one that
   isn't a problem is dismissed there with its reason.
2. **Logged.** Each problem goes into its release's issue log, with a
   running number: what was seen, the cause, the fix, and the release
   that ships it. The log is
   kept with the project and published later; a Ticket for a
   non-trivial problem cites its entry.
3. **Classified** by the kinds of `docs/KNOWN_DEFECTS.md`: wrong output
   (the most serious, since nothing reports it), listing, diagnostic,
   undefined behaviour, or build.
4. **Fixed and tested.** The fix comes with a test that fails without it
   (`CONTRIBUTING.md`), through the commit tier (`docs/VERIFICATION.md`).
   A fix lives with what it fixes, in the plan; a fix carried to another
   release is marked at both ends (`ROADMAP.md`, "Ports").
5. **Recorded.** A defect that reached a published release gets its
   entry in `docs/KNOWN_DEFECTS.md` in the same commit as the fix: the
   versions affected, how to tell, the workaround and the fix. A fix
   that changes output is listed under "Output changes" in the
   CHANGELOG.
6. **Answered.** The reporter is answered on GitHub; the fix ships in
   the next release.

## 2. A change

1. **Asked for.** A change is asked for as a GitHub issue, or comes from
   the plan (`ROADMAP.md`'s goals).
2. **Planned.** It becomes a plan item (`ROADMAP.md`, "Numbering"): an
   **Epic** for a goal, a **Ticket** for a bounded change (an XS one
   for housekeeping, once an Addendum), in the release it is for. Each has a
   status (Unassigned, Assigned, In progress, Completed with its
   release, or Dropped with the reason), and the release's table is
   generated from them (`scripts/update-tracker.py`, checked by
   `ctest`).
3. **Designed first, where it matters.** A change to a grammar, the core
   data model or anything else load-bearing is written up in its Ticket
   and agreed before any code; the Ticket keeps the design, the
   decisions and who made them.
4. **Specified and traced.** The change updates `docs/SPEC.md`, with
   requirement IDs; a new kind of behaviour starts in
   `docs/REQUIREMENTS.md`; a new source file is placed in an element of
   `docs/ARCHITECTURE.md` §10. `spec-trace` checks every link.
5. **Verified.** Its tests cite the requirements they check; it passes
   the commit tier, and its release the release tier.
6. **Released.** The CHANGELOG lists it in its release (an output change
   first, naming the plan item); the plan marks it Completed and lists
   its type, the requirements it added or changed, the tests that verify
   it and its release.

**The change record**, `docs/qualification/CHANGES.md`, is generated
from those (`scripts/records.py`): every change and logged problem,
release by release, with its requirements, its tests and whether it
changed output. `ctest` checks every closed item fills it, and that
each requirement and test it names exists. Items before 0.2.5 were
back-filled, and their requirements predate requirement IDs.

**An action update** comes from Dependabot (`.github/dependabot.yml`:
the workflows' pinned actions, weekly) as a pull request, and is
reviewed like any change: the action's release notes read, the new
commit hash checked against its release tag, and CI passing.

A request that isn't taken is closed on GitHub with the reason; a plan
item dropped keeps its reason in its status. Work not yet placed in a
release is kept in `plan/wishlist.md`.

## 3. The plan as the project's management

MAN.3 asks for a project's scope, life cycle, estimates, schedule,
dependencies and monitoring. ptasm's plan holds them:

| MAN.3 asks for | Where |
|---|---|
| Scope and goals | `ROADMAP.md`'s goals; each release's README (`plan/<V.R>/`) |
| A life cycle | releases V.R.m; each release's Epics and Tickets; the tiers a change and a release pass (`docs/VERIFICATION.md`) |
| Work items and their dependencies | Epics, Tickets and Addenda, each with its goal and status; each release's README orders them by what they need first |
| A schedule | each release's README: what each V.R.m holds, in order; `ROADMAP.md`'s table of releases |
| Monitoring | each item's status and its dates; the generated table of each release |
| Changes to the plan | an item moved between releases keeps a note at both ends; one dropped keeps its reason |

**Not yet**, for capability level 2:

- **Effort is estimated, not measured.** Items are sized in working days
  when proposed, but the time actually spent isn't recorded, so
  estimates can't be compared with actuals (PA 2.1).
- **Work products aren't independently reviewed.** Designs are agreed
  before code, and every change passes the tiers' automatic checks, but
  no review by a second person is recorded (PA 2.2,
  `docs/VERIFICATION.md` §4).

These are stated as gaps rather than claimed.

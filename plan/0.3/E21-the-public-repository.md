# 0.3:E21: The public repository

**Status:** In progress (2026-12-07) -- for 0.3.1, so its push shows a passing check; T1 built up to the push

**Track:** release

## Goal

The open items of 0.3:E9, under a number unique in the project; its goal and history stay there.

## Tickets

- E21.T45: Public CI and the release page -- In progress (2026-12-22)
- E21.T75: The Best Practices badge in the README -- Completed (2026-12-22) -- the badge after the License badge in the README
- E21.T76: No build path in the released binaries -- Completed (2026-12-23) -- no build path in a release build; checked at the release tier
- E21.T77: The Linux build says how to use it -- Completed (2026-12-23) -- the install carries the archive's README and two examples
- E21.T78: No developers' machine files in the install -- Completed (2026-12-23) -- my-cpu not installed; TESTCPU-0 named for tests and demos
- E21.T79: An exported build names its release -- Completed (2026-12-23) -- a tree without git names its release from RELEASE, which the export writes
- E21.T80: The Linux build's oldest system, chosen and stated -- Completed (2026-12-23) -- glibc 2.28 or later: built in manylinux_2_28 by packaging/build-linux.sh
- E21.T81: The Linux build tested unpacked on a clean system at release -- Completed (2026-12-24) -- scripts/test-archive.py tests the unpacked archive at release
- E21.T82: Scorecard's results published, with its badge -- In progress (2026-12-23) -- the workflow and badge done; public with 0.3.4's first public commit
- E21.T83: Someone new follows the written directions, as a user would -- Completed (2026-12-23) -- the first trial run on 0.3.3, every finding a Ticket (T76, T77, T84); the trial is a release step
- E21.T84: Checking a download needs only the Release -- Completed (2026-12-23) -- the documents changed; T83's next trial checks them
- E21.T95: The exported tree built with the CI's compiler before each snapshot and release -- Completed (2026-12-24) -- the export built with the CI's compiler before each snapshot and release


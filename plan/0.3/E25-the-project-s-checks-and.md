# 0.3:E25: The project's checks and process

**Status:** In progress (2026-12-11) -- T50 added: the check stages

**Track:** release

## Goal

The project's own checks cover all of its code, and its plan shows what waits on the user
and which tests verify which work: the lint reaches every test target, and plan items and
test names carry what the tools need to find both.

## Tickets

- E25.T48: Lint every test target; show a failed tidy build's log -- Completed (2026-12-11) -- every C++ target linted; a failed clang-tidy build shows its log, kept in `build/clang-tidy/`
- E25.T49: Decisions waiting on the user, and work IDs in test names -- Completed (2026-12-11) -- `**Waits on:**` and work IDs in test names, in GETTING_STARTED; E21.T45 and E18.T17 marked
- E25.T50: Check stages: static checks first, the slowest checks at release -- Assigned (2026-12-11) -- approved by the user


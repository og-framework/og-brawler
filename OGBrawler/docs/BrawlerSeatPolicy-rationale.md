<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerSeatPolicy.h` — rationale

Source: `OGBrawler/LocalPlayers/BrawlerSeatPolicy.h`. This file has no guards document: nothing in the header carries
a `⛔` tag. The rules a wrong edit could break are `static_assert`s and `OG_CHECK`s in the header (§7), and the Catch2
file `BrawlerSeatPolicyTest.cpp` in og-brawler-tests pins the rest (§8).

## §1 What it is for

The authority's seat policy for every host that is not Unreal: the sim id a new seat's brawler gets, where a joining
local player stands, and the `[Admission]` lines. og-brawler-bevy task 53b, 2026-11-30, from task 54's re-scope note
(the lead's OQ3: the policy is og-brawler code, so a Godot host reuses it as the Bevy host does).

`brawlerSeatPolicy::BrawlerSeatPolicy` takes plain values only. og-brawler may not name a type of og-sim-session's
seat desk or of og-sim-host, so the host's seat hook (task 51) and the C ABI (task 54) wire the desk to it:
- a granted seat takes its sim id from `allocateSimId`, and the host records it with `recordSeat`;
- a joiner's position comes from `joinerPosition`, given to the game with `BrawlerStdGame::placeAt` before its bodies
  are created; the primary pose is the host's latest authority pose of `simIdOf(connection, 0)`;
- a vacated seat calls `vacate`.

The spawn slot is not here: `BrawlerRoster` acquires it at bodies-created and releases it at unregistration (task 54's
re-scope note). The header includes og-simulation (`OG_CHECK`, the optimisation pair), og-brawler's log, session
constants and sim id headers, glm and the standard library.

**Unreal calls none of it.** Unreal's roster keeps its own allocator (`BrawlerRosterUImpl::allocateSimCharacterId`)
until Backlog task 68b, and its game mode writes its own admission line.

## §2 Construction and the admission line

`BrawlerSeatPolicy(maxPlayers, maxLocalPerConnection)` checks `1 <= maxPlayers <= hardPlayerCeiling` and
`1 <= maxLocalPerConnection <= maxLocalPlayersPerClient` with `OG_CHECK`. The C ABI validates its config first and
returns a status, so these checks only catch a programming error.

`admissionLine()` returns the text Unreal's game mode logs at `OGBrawlerUEGameMode.cpp:55`,
`[Admission] maxPlayers=%d maxLocalPerConnection=%d (%s)`. The source in brackets is `SessionConstants` when both
values equal `og::brawler::session::hardPlayerCeiling` (8) and `og::brawler::session::maxLocalPlayersPerClient` (4), and
`config` otherwise. Unreal always writes `SessionConstants`, because its values are always the constants.

The policy returns the line and does not log it: the host logs it once at start (task 54). Unreal's game mode logs it
from `InitGame`, at Warning verbosity, and only when the world is not standalone.

## §3 Sim ids

`allocateSimId()` draws from one owned `SimCharacterIdAllocator`, with the semantics of
`BrawlerRosterUImpl::allocateSimCharacterId` (`BrawlerRosterUImpl.cpp:23-45`): ids 1 up to
`SimCharacterIdAllocator::kLastAssignable` (255), in order, never reused.

- **Unlike Unreal, exhaustion does not abort.** Unreal logs an error and then fails an `OG_CHECK`. Here the call logs
  `[Error][Admission] simIdsExhausted` and returns `std::nullopt`, and the caller refuses the join with `SpawnFailed`.
  The user ruled on 2026-11-29: warn only, no reuse. Every call after the last id logs the line once.
- **The warning.** After an allocation that leaves 32 or fewer ids (`kSimIdsLeftWarning`), the call logs
  `[Warning][Admission] simIdsLeft=%u` with the count left. Each such allocation logs it once, so the allocation that
  leaves 32 logs it, and so does every later one, down to the last id's `simIdsLeft=0`.
- `simIdsLeft()` is `kLastAssignable` minus the allocator's assigned count.
- Unreal's per-id `assigned id=%u` line is not mirrored, and neither is its client-world check: the policy has no role.
  Only an authority's host is to construct one (tasks 51 and 54); no host does yet.

Why ids are never reused: every consumer keys state by the id (the simulation's object storage, the correction caches,
the host's pending registrations), so a reused id joins a new character to an old one's leftovers. That is the
allocator's guard G-01 (`docs/SimCharacterId-guards.md`, user ruling R2).
The policy itself is neither copyable nor movable (§7), as its allocator.

## §4 The seat map

`recordSeat(connection, localIndex, simId)`, `vacate(connection, localIndex)` and `simIdOf(connection, localIndex)`
keep which brawler sits in which seat. The connection is the host's connection id, a plain `uint32_t`.

- `recordSeat` checks with `OG_CHECK` that the index is below `maxLocalPerConnection`, that the seat is empty, and that
  the id is not `SimCharacterId::None`. The seat desk (og-sim-session, Backlog tasks 49 to 51, not written yet) answers an
  index out of range with `IndexOutOfRange` and an occupied seat with `AlreadySeated` (design §6.1) before it grants a
  seat, so these only catch a programming error.
- `vacate` returns nothing: the id is not handed back, because ids are never reused (§3). Vacating an empty seat does
  nothing, so a host may vacate a seat whose grant failed.
- `simIdOf` returns `std::nullopt` for an empty seat.

## §5 Where a joiner stands

`joinerPosition(localIndex, primaryPose, probe)`, for design §6.5's Q11, which the user's 2026-11-29 rulings left at
the recommendation: a joining local player appears beside its connection's primary brawler, so the shared camera frames
both, and in a large world a fixed spawn point can be kilometres from the group.

- Index 0, or no primary pose, gives `std::nullopt`. The caller then uses the roster's slot point (D-1 of
  `BrawlerStdGame`).
- For index k >= 1 the candidates lie on a ring of `kJoinerRingRadius` (1.5 m) in the x-z plane around the primary
  pose (y is up), at the angles theta = (k-1) x 120 degrees, theta + 120 and theta + 240, measured from +x towards +z.
  So indices 1, 2 and 3 start at 0, 120 and 240 degrees and do not stand on each other.
- `HeightProbe` is `std::function<std::optional<float>(float x, float z)>` and may be empty.
  - With a probe: the probe at the primary gives the ground under it; if that is `std::nullopt`, every candidate is
    skipped. A candidate whose probe gives `std::nullopt` is skipped. Otherwise its y is the probe at the candidate plus
    the primary's height above its own ground, `primary.y - probe(primary)`: the joiner keeps the primary's height
    above the ground, on a slope too.
  - Without a probe, y is `primary.y`. That is v0: the stand-in's floor is flat. A terrain probe is task 54's, or later.
- The first candidate not skipped is the result; if every one is skipped, `std::nullopt`.
- The index is checked against `maxLocalPerConnection` with `OG_CHECK`, as in `recordSeat`.

**The ring is a table, not trigonometry.** `kJoinerRingDirections` holds the three unit directions (1, 0),
(-0.5, sqrt(3)/2) and (-0.5, -sqrt(3)/2), and `kJoinerRingOffsets` the radius times each, computed at compile time. A
candidate is the primary plus one offset, one float addition per axis. So the result is bit-exact and the same on every
compiler and architecture: there is no libm call (og-brawler is a `sim_trig_lint` root), and a single addition leaves
the compiler nothing to fuse into a multiply-add. The probe's y is two statements (the height above the ground, then
the sum) for the same reason. Index k starts at entry (k-1) mod 3 and walks the table in order.

## §6 What it logs

Through `OGBLOG_G`, ASCII only: `[Warning][Admission] simIdsLeft=%u` and `[Error][Admission] simIdsExhausted` (§3).
`admissionLine()` is returned, not logged (§2).

## §7 What the compiler checks

- A `static_assert` that the ring has at least `maxLocalPlayersPerClient - 1` entries and that they are distinct, so
  every joiner index of one connection starts on its own angle.
- A `static_assert` that the table's angles are 0, 120 and 240 degrees from +x towards +z: entry 0 is exactly (1, 0),
  each entry is a unit vector, and each next entry is the one before turned by +120 degrees, within 1e-6.
- A `static_assert` that the policy is neither copyable nor movable. A copy or an assignment of its allocator would
  issue an id a character still holds.
- `OG_CHECK`s: the constructor's ranges (§2), and `recordSeat`'s and `joinerPosition`'s preconditions (§4, §5).

## §8 The tests

`BrawlerSeatPolicyTest.cpp`, tag `[BrawlerSeatPolicy]` (in `[@og]`'s whitelist, `OgTagAliases.cpp`), ten cases:
- the ids run 1, 2, 3, ... to 255 and `simIdsLeft` counts down;
- the allocation that leaves 32 logs the warning, and so does each later one (33 lines, the counts 32 down to 0);
- after the last id, three calls each return `std::nullopt` and log the error line once, without an abort;
- indices 1, 2 and 3 around the primary (3, 2, -3) give three bit-exact points, 1.5 m away, distinct, at y = 2 without
  a probe;
- index 0, and a missing primary pose, give `std::nullopt`, with and without a probe;
- a probe that refuses index 1's first candidate gives its second;
- a probe that refuses all three candidates, or the primary, gives `std::nullopt`;
- on a sloped probe, y keeps the primary's height above the ground;
- the admission line says `(SessionConstants)` for 8 and 4, and `(config)` for 6 and 2, 8 and 2, and 6 and 4;
- a seat is recorded, looked up and vacated, and the next id is a new one (3), not the vacated seat's.

The cases use the Backlog's literals (32, 1.5 m), not the header's constants, so a changed constant fails them.

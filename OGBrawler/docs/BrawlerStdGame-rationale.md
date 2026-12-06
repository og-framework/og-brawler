<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerStdGame.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerStdGame.h` (og-brawler-bevy task 4b). The header has no guards file: its rules are its
four `OG_CHECK`s (`afterSessionConfigured`, `seatEntity`, `placeAt` and `startFromAuthority`), those of `BrawlerRoster` it calls,
the client start hook's `static_assert` in og-brawler-tests (§3), and the og-brawler-tests cases that pin the rest (§6).

**If this file and the header disagree, the header is authoritative and this file is stale.**

* **§1** says what the class template is and who owns an instance.
* **§2** is its hooks, each with the Unreal hook it mirrors.
* **§3** is the teleport target: the slot's point, a host placement, or none; and a client's start at the authority's position.
* **§4** is the log lines.
* **§5** is what differs from Unreal, and why.
* **§6** is the tests.

---

## §1 What it is

`template <typename EngineTraitsT> class BrawlerStdGame` is the brawler's **game instance** for a host that is not Unreal. It
derives from `BrawlerStdTraits<EngineTraitsT>` (`BrawlerStdTraits-rationale.md`), so it has every static hook of the game traits
and `kParkSnap`, and it adds the per-session state and the instance hooks Unreal's `BrawlerSessionGameUImpl` has: the spawn table's
seed, the character bindings, the spawn slot and teleport of each character, and the pre-diet cap warning.

**Owner.** og-sim-host's Std port owns one instance per peer, as `GameTraitsT::Game`, and calls the hooks at the positions
where Unreal's session calls its game (task 4c; og-sim-host's `StdSessionHost-rationale.md` §12). The host's constructor
arguments after the backend and the endpoint configuration construct it, so a host given a `BrawlerStdGameConfig` there hands it to
the game. Task 4's C ABI configures it through `BrawlerStdGameConfig`. An authority and two
clients in one process have three instances, so three rosters and three spawn tables.

**Threads.** Every hook, `placeAt` and the accessors are for the peer's frame thread, with one exception: on an authority,
og-sim-session's runtime configures the session on its runner, so `afterSessionConfigured` runs there while the frame thread waits
inside the session's start (og-sim-host's `StdSessionHost-rationale.md` §12). The two never run at the same time. Unreal's game
has no lock either: it is called on the game thread, and its authority's `afterSessionConfigured` on the runner in the same
way. The class has none.

**Config.** `BrawlerStdGameConfig` is the host's spawn placements (`brawlerRingout::LevelSpawnPoint`: a name and a position), an
optional kill-plane height, and (task 51b) the seat policy's `maxPlayers` and `maxLocalPerConnection`, defaulted to og-brawler's
`hardPlayerCeiling` (8) and `maxLocalPlayersPerClient` (4). The defaults keep the authored table, the authored kill plane and the
session constants. The game is default-constructible and constructible from a `Config`; it owns a `BrawlerSeatPolicy` built from
the two numbers, so it is neither copyable nor movable (the port constructs it in place).

The header includes std, glm, og-simulation and og-brawler only (the tier table's `OGBrawler` row).

## §2 The hooks

Each hook has the name of Unreal's game hook (root `Source/OGBrawlerUnreal/BrawlerSessionGameUImpl.h`) and its parameters in
Unreal's order, without the engine's types: no `UWorld&` and no character, and a `bool isAuthority` for the net mode. The effect ids
E1–E19 are the std-game design's table of Unreal's effects.

| hook | what | mirrors (Unreal) |
|---|---|---|
| `beforeWorldBuild(isAuthority, compositionExists, staticData)` | `BrawlerRoster::seedSpawnPoints` with the config's placements and kill plane; keeps the seeded table, the seed, the kill plane and the role | `BrawlerSessionGameUImpl::beforeWorldBuild` → `BrawlerRosterUImpl::seedSpawnPointsFromLevel` (E10). Unreal also checks the movement gravity against the world's (E11); a Std world's gravity comes from the same static data (`BrawlerStdTraits::worldConfig`), so there is nothing to compare |
| `afterSessionConfigured(isAuthority)` | `OG_CHECK` that the table was seeded, then the seed's log lines (§4) | `BrawlerSessionGameUImpl::afterSessionConfigured` → `BrawlerRosterUImpl::checkSeeded` (E12) |
| `afterBodiesCreated(simulatable, simId, isAuthority)` | on every role, `BrawlerRoster::stampCharacterBindings` (E1, E2). On the authority: `acquireSpawnSlot` (E5), the slot line (E6), the no-slot warning, and the teleport (§3) | `BrawlerSessionGameUImpl::afterBodiesCreated` → `BrawlerRosterUImpl::onBodiesCreated` |
| `afterRegistered(simId, isAuthority)` | `BrawlerRoster::onRegistered`, and above `kPreDietCharacterCap` the `[PreDietCap]` warning (E7) | `BrawlerSessionGameUImpl::afterRegistered` → `BrawlerRosterUImpl::onRegistered` |
| `onUnregistered(simId)` | `BrawlerRoster::forgetCharacter` (E8), then erases the id's placement and spawn position, and vacates its seat in the policy (task 51b) | `BrawlerSessionGameUImpl::onUnregistered` → `BrawlerRosterUImpl::forgetCharacter`; Unreal then forgets the input-history feed (E9, an Unreal visualization) |
| `presentAuthoritySlice(simId, slice)` | empty | `BrawlerSessionGameUImpl::presentAuthoritySlice`, which writes the score to the character actor (E14) |
| `startFromAuthority(simulatable, simId, state, authorityTick)` | og-sim-host's optional client start hook (task 76c, §3): `OG_CHECK` that the role is a client, then the teleport to `authorityStartOf(state)`, recorded for `spawnPositionOf`, and the `[Brawler.ClientStart]` line | none: Unreal's client starts at the replicated actor's location (D-2) |
| `authorityStartOf(state)` (static) | the authority state's pending teleport target, if its movement initial conditions hold one, else its movement position; pure | none |
| `placeAt(simId, position)` | `OG_CHECK` that the table is seeded and the role is the authority, then records the position for that id; a later call for the id replaces it | none: Unreal's game mode places the pawn before the roster sees it |
| `spawnPositionOf(simId)` | the teleport target written at that id's bodies-created (the authority's, or a client's start), or `nullopt` | none |
| `seatEntity(connection, localIndex, poseOf)` | the authority's seat hook (task 51b, §7): a sim id from the policy, the seat recorded, a joiner placed beside its primary, and the prototype | none: Unreal's game mode spawns the pawn and its roster takes the id |
| `seatPolicy()` | the `BrawlerSeatPolicy`, read-only | none |
| `roster()` | the `BrawlerRoster`, read-only | none |

**Why the seed logs at `afterSessionConfigured`.** `beforeWorldBuild` runs before the session starts, and og-sim-session's runtime
installs the game's loggers inside the start (`SessionRuntime.h:1072`, `Game::installGameLoggers`), before it calls the host's
`onSessionConfigured` (`:1082`). So `OGBLOG_G` has no sink yet when the seed runs; the seed is kept and logged one hook later.

**The kill plane** goes into the static data only through `BrawlerRoster::seedSpawnPoints`, after its two checks and before the
seed reads it (`BrawlerRoster-rationale.md` §2).

## §3 The teleport target

On the authority, `afterBodiesCreated` takes the slot first, then picks the target:

1. the position `placeAt` recorded for the id, if there is one;
2. else the seeded table's point at the slot, if the slot is below `brawlerRingout::kMaxSpawnPoints`;
3. else none: no teleport is written, and the character starts where its prototype is.

It writes the teleport when there is a target and records the target for `spawnPositionOf`. A character with no slot is logged
once, with or without a placement. A client's `afterBodiesCreated` writes no teleport; its start is the next paragraph's.

**The client's start** (og-brawler-bevy task 76c). og-sim-host's Std host has an optional game hook, `startFromAuthority`, and a
client switch, `StdSessionHost::startClientsAtAuthority()`, which compiles only for a game that has the hook (og-sim-host's
`StdSessionHost-rationale.md` §15). With the switch on, the host adopts a client's character only once og-sim-net holds an
authority state for it and the caller's gate approves that state. At the character's bodies-created, after `afterBodiesCreated`
and on the frame thread, it hands the game exactly the approved state and its authority tick. The game then:

1. `OG_CHECK`s that it is a client: the authority's first position is its own target (above), and the hook is a client's;
2. takes `authorityStartOf(state)`: the movement initial conditions' `teleportPos` if their `teleportPending` is set (a teleport
   the authority has written and not yet integrated, such as a ring-out respawn's), otherwise the movement state's
   `bodyState.position`;
3. writes it as the spawn teleport, with `BrawlerRoster::writeSpawnTeleport`, the same initial condition the authority uses;
4. records it for `spawnPositionOf`, so the host's `afterRegistered` seeds the client's render pose at the start, not at the
   origin;
5. logs `[Brawler.ClientStart]` (§4).

The character's first integrate consumes the teleport (`BrawlerMovementSimulation.h`, the `teleportPending` branch), as on the
authority. Only the position is taken: the teleport zeroes the velocity, and the authority's later corrections bring the rest.
`authorityStartOf` is static and pure, so a host's start gate can compute the same start before it approves (og-brawler-bevy's
terrain gate, task 76d). The start lives in the same map as the authority's target, so `onUnregistered` erases it.

With the switch off, or on a host that never calls the hook (Unreal's), nothing changes: a client writes no teleport, as before.

**Where the hook's shape is checked.** `BrawlerStdGame.h` is a template on its engine traits and has no `static_assert`. The check
is og-brawler-tests' `BrawlerStdTraitsTest.cpp`, on the session test's concrete game:
`static_assert(ogsimhoststd::StdGameClientStartHookWellFormed<SessionPeer::Game, SessionPeer::Simulatable>)`. A hook that takes the
state mutable fails it (seen failing in task 76c). og-sim-host's `StdPort` asserts the same concept for any game it is built
with.

**A placement** is the authority's. It lives from `placeAt` to `onUnregistered` and is used once, at the id's bodies-created; a
sim id is never reused, so it cannot reach a second character. It must be made before the id's bodies are created: on the Std host,
in the same frame-thread call that queues the entity. A placement made later has no effect.

**The slot stays the allocator's** with or without a placement: arrival order, for the ring-out respawns, as on Unreal, where the
first position is the game mode's and the slot only decides respawns.

## §4 The log lines

All go through `OGBLOG_G`, ASCII only.

| line | when | Unreal's text |
|---|---|---|
| `tryRegister: ring-out spawnSlot=%u assigned to id=%u` | authority, `afterBodiesCreated`, every acquire, `kNoFreeSlot` included | identical (`BrawlerRosterUImpl.cpp:160-162`) |
| `[Warning][Ringout.spawnSlot] id=%u holds no spawn slot (%u)` | authority, `afterBodiesCreated`, no slot | none |
| `[Warning][PreDietCap] character %d exceeds pre-diet cap %d - input-loss margins unsafe (T44/T38 sec. 16); land item 40` | authority, `afterRegistered`, once per registration above the cap | `BrawlerRosterUImpl.cpp:175-178`, with its em dash and section sign written in ASCII |
| `[Warning][Ringout.spawnPoints] REJECTED %s at (...)` | `afterSessionConfigured`, each rejected placement | identical (`BrawlerRosterUImpl.cpp:85-91`) |
| `[Warning][Ringout.spawnPoints] seeded from the host: %d placement(s) given, %d rejected, %d slot(s) filled, %d left authored (isAuthority=%d)` | `afterSessionConfigured` | `BrawlerRosterUImpl.cpp:95-100`, with "the host" and "placement(s) given" for "the level" and "APlayerStart actor(s) found", and the role for the net mode |
| `[Warning][Ringout.spawnPoints]   slot %u -> (%.4f, %.4f, %.4f) [level\|authored]` | `afterSessionConfigured`, each slot | identical (`BrawlerRosterUImpl.cpp:104-109`) |
| `[Admission] maxPlayers=%d maxLocalPerConnection=%d (%s)` | authority, `afterSessionConfigured`, after the seed lines (task 51b) | `OGBrawlerUEGameMode.cpp:55`, the policy's `admissionLine()` |
| `[Error][Admission] conn=%u index=%u is not below maxLocalPerConnection=%d: …` | authority, `seatEntity`, an index the policy does not allow | none |
| `[Warning][Admission] simIdsLeft=%u`, `[Error][Admission] simIdsExhausted` | authority, `seatEntity`, from the policy's `allocateSimId` | none (Unreal aborts on exhaustion) |
| `[Brawler.ClientStart] id=%u authorityTick=%u to=(%.4f, %.4f, %.4f)` | client, `startFromAuthority`, once per started character (task 76c, §3) | none |

On Unreal the seed lines and the slot line go to `LogOGMgmt` and the cap line to `LogOGNet`; here they go to og-brawler's sink,
which `BrawlerStdTraits::installGameLoggers` routes to the host's log function. The slot line's text is kept for the harnesses that
read it.

**The pre-diet cap warning** is one line per registration above the cap, with no latch, and a warning, not an assert: an over-cap
session still runs. Those are Unreal's G-04; here the case `BrawlerStdGame.UnregisterFreesTheSlotAndThePreDietCapWarnsPerCharacterAboveFour`
pins them (the fifth and the sixth each log one line, text exact; the fourth logs none).

## §5 What differs from Unreal

* **D-1, the authority's default first position is the slot's point.** Unreal's is the game mode's: a random player start,
  unoccupied ones first. That is not reproducible, so the Std default is deterministic. The ring-out respawn system rewrites
  `spawnSlot` by occupancy at respawns and deaths, on both hosts, so a first spawn and the respawns need not agree.
* **D-6, no occupancy preference.** The default ignores where other brawlers stand, so a joiner can land on a brawler that walked
  to its point. An occupancy-aware first placement is a host policy through `placeAt`.
* **D-2, a client's start.** With the Std host's switch on, a client starts at the state its host approved (the authority's
  pending teleport target if one is pending, otherwise its position). With it off, it writes no teleport, as before. Unreal's
  client starts at the replicated actor's location, which Iris's creation header carries; a Std client has no such value, so its
  start comes from the authority's correction, which carries the synced movement and ring-out state (§3).
* **D-3, no slot means no slot teleport** (§3), and one warning line.
* **D-4, the logs go to og-brawler's sink** (§4), and the seed is logged after the start.
* **D-5, `presentAuthoritySlice` is empty.** A later body must ignore ids it does not know: the runner publishes the slices, so one
  can arrive before `afterRegistered` or after `onUnregistered`.
* **Not mirrored:** Unreal's net-mode check in `onBodiesCreated` (E4; a Std hook is given the role, not a net mode), the sim id
  allocator (E13; `BrawlerRoster-rationale.md` §5), the score to the actor (E14), the input-history visualization (E9),
  `afterVisualization` (E17, empty for the brawler), and the game mode's join lines (E19).

## §6 The tests

og-brawler-tests' `Source/OGBrawlerStdTests/Std/BrawlerStdTraitsTest.cpp`, sixteen cases under `[BrawlerStdGame]`, all also tagged
`[BrawlerStdTraits]`, which is that binary's `[@og]`. The first twelve call the hooks directly, with no session; a `LogCapture`
installs a sink for the `OGBLOG_G` lines and restores the previous one.

* `BrawlerStdGame.TheConfigsKillPlaneIsWrittenBeforeTheSeedReadsIt`: a kill plane of −3 rejects a placement at height −2.5; the
  default accepts it.
* `BrawlerStdGame.TheAuthoritysBodiesCreatedStampsTakesASlotAndTeleportsToItsPoint`: ids 1 and 2 get slots 0 and 1, bindings,
  and each its own slot's point; one slot line each.
* `BrawlerStdGame.AClientsBodiesCreatedStampsTheBindingsOnly`: bindings, no teleport, no slot, no spawn position.
* `BrawlerStdGame.AClientStartsFromTheAuthoritysPosition` (task 76c): after a client's bodies-created, `startFromAuthority` with an
  authority state at P and no pending teleport gives the movement initial conditions {1, P}, `spawnPositionOf` = P, no slot and
  one `[Brawler.ClientStart]` line, text exact; `onUnregistered` erases the start. Seen failing: a hook that writes no teleport
  leaves `teleportPending` 0.
* `BrawlerStdGame.AClientStartsAtTheAuthoritysPendingTeleportTarget` (task 76c): an authority state at P with a pending teleport
  to Q gives {1, Q}. Seen failing: an `authorityStartOf` that ignores the pending teleport gives P.
* `BrawlerStdGame.TheNinthAuthorityBrawlerHoldsNoSlotAndGetsNoTeleport`: initial conditions 8, no teleport, one warning.
* `BrawlerStdGame.ANoSlotBrawlerWithAPlacementStillTeleportsToIt`: initial conditions 8, the teleport at the placement, one warning.
* `BrawlerStdGame.UnregisterFreesTheSlotAndThePreDietCapWarnsPerCharacterAboveFour`: the freed slot goes to the next id; the cap
  lines of §4.
* `BrawlerStdGame.PlaceAtReplacesTheSlotsPointAndUnregisterErasesIt`: a placement replaces the point and keeps the slot; an
  unregistered placement is gone.
* `BrawlerStdGame.SpawnPositionOfIsTheTeleportWrittenUntilUnregistered`.
* `BrawlerStdGame.AfterSessionConfiguredLogsTheSeed`: the seed line, the rejected line and the eight slot lines, text exact.
* `BrawlerStdGame.TheGameIsConstructibleBothWaysAndCarriesTheParkSnap`: compile-time.
* `BrawlerStdGame.TheStdPortsPresentControlsAreTheDefaultsWithTheBrawlersParkSnap` constructs an authority on og-sim-host's Std host
  and reads its present controls, with no session.
* Three run a session through og-sim-host's Std host over og-net's test network:
  `BrawlerStdGame.ClientsJoinAtTheirSpawnSlotsAndALeaversSlotGoesToTheNextJoiner` (og-sim-host's `StdSessionHost-rationale.md`
  §12), `BrawlerStdGame.AJoinerOfIndexOneStandsBesideItsPrimaryAtItsFirstAuthorityPose` (§7) and
  `BrawlerStdGame.ALateClientStartsEveryBrawlerAtTheAuthoritysPosition` (task 76c, below).

**The late client (task 76c).** The joiner case's authority and client A run: A's primary takes slot 0, and A's index 1 stands
beside it, placed by the seat policy, not at a spawn point. A gets no input, so both stand still. Client B, with
`startClientsAtAuthority()`, connects once A's index 1 has been registered on the authority for 1 s, and adopts every character,
its own included, through `adoptRoster` (the host forbids a client `addEntity` with the switch on). B records each id's first
applied render pose. The checks:
* A's two characters on B are within 0.25 m of the authority's final pose for the same id (measured 0 m);
* A's index 1 on B is farther than 2 m from `kSpawn01` and from the origin;
* B's own character's first applied pose is within 0.25 m, planar, of the authority's first applied pose for B's id (measured
  0 m). B's primary takes the lowest free slot, slot 2, which is the authored point (2, 2, 2): the config's third placement, at
  height −4.5, is rejected by the kill-plane margin. The spawn's 2 m drop makes a 3D check depend on timing, so the check is
  planar and names no spawn constant.

Seen failing: B without the switch starts every character at (0, 0.06, 0).

**The hook's compile-time check** is the `static_assert` in the same file (§3). Seen failing: a `startFromAuthority` whose state
parameter is non-const fails it (C2338), alongside the direct calls and og-sim-host's `requires` clause on
`startClientsAtAuthority`.

## §7 The seat hook (og-brawler-bevy task 51b)

og-sim-host's Std host asks the game for each seat og-sim-session's desk grants (`StdSessionHost-rationale.md` §13):
`seatEntity(connection, localIndex, poseOf)`. On the authority, after `beforeWorldBuild` (an `OG_CHECK`):

1. an index at or above the policy's `maxLocalPerConnection` logs `[Error][Admission] …` and returns nothing. The desk normally
   refuses it first (`IndexOutOfRange`); this catches a desk configured wider than the game, where the policy's `recordSeat` would
   abort;
2. `allocateSimId()`: nothing (the ids are exhausted; the policy logs it) returns nothing, which the desk answers `SpawnFailed`;
3. the seat is recorded in the policy (`recordSeat`) and in the game's own id-to-seat map;
4. for index 1 and up: the primary's pose is `poseOf(simIdOf(connection, 0))`, the host's latest authority pose of the primary;
   `joinerPosition(localIndex, primaryPose, {})` places the joiner on a 1.5 m ring around it (no height probe yet: the stand-in's
   floor is flat), and `placeAt` records it before the bodies exist, in the same frame-thread call that queues the entity (§3);
   no primary pose, or no candidate, leaves the slot's point (D-1);
5. the prototype is `makeSimulatable` over the static data the session was built with (`beforeWorldBuild`'s).

`onUnregistered(simId)` vacates the id's seat in the policy, so the same index can be granted again; ids are never reused. The
spawn slot stays the roster's (`acquireSpawnSlot` at bodies-created, released at `onUnregistered`), so a joiner takes the next
free slot as any character does, and only its first position is the placement.

**Test.** `BrawlerStdGame.AJoinerOfIndexOneStandsBesideItsPrimaryAtItsFirstAuthorityPose` (og-brawler-tests' `OGBrawlerStdTests`):
an authority with the desk (`maxPerConnection = 4`) and the spawn config; a client stands 60 frames, then joins index 1. The
joiner's first applied authority pose, and its seed, are within 2 m of the primary's pose at that frame (measured 1.5 m), and more
than 2 m from its slot's point (`kSpawn01`, slot 1). Seen failing: without the `placeAt` call the joiner stands at its slot's
point, 8.54 m away.

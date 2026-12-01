<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerStdGame.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerStdGame.h` (og-brawler-bevy task 4b). The header has no guards file: its rules are two
`OG_CHECK`s, those of `BrawlerRoster` it calls, and the og-brawler-tests cases that pin the rest (§6).

**If this file and the header disagree, the header is authoritative and this file is stale.**

* **§1** says what the class template is and who owns an instance.
* **§2** is its hooks, each with the Unreal hook it mirrors.
* **§3** is the teleport target: the slot's point, a host placement, or none.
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
| `placeAt(simId, position)` | `OG_CHECK` that the table is seeded and the role is the authority, then records the position for that id; a later call for the id replaces it | none: Unreal's game mode places the pawn before the roster sees it |
| `spawnPositionOf(simId)` | the teleport target written at that id's bodies-created, or `nullopt` | none |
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
once, with or without a placement. A client writes no teleport: its first position is the authority's correction.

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
* **D-2, a client writes no teleport.** Unreal's client teleports to the replicated actor's location; a Std client has no such
  value before the authority's first correction, which carries the synced movement and ring-out state.
* **D-3, no slot means no slot teleport** (§3), and one warning line.
* **D-4, the logs go to og-brawler's sink** (§4), and the seed is logged after the start.
* **D-5, `presentAuthoritySlice` is empty.** A later body must ignore ids it does not know: the runner publishes the slices, so one
  can arrive before `afterRegistered` or after `onUnregistered`.
* **Not mirrored:** Unreal's net-mode check in `onBodiesCreated` (E4; a Std hook is given the role, not a net mode), the sim id
  allocator (E13; `BrawlerRoster-rationale.md` §5), the score to the actor (E14), the input-history visualization (E9),
  `afterVisualization` (E17, empty for the brawler), and the game mode's join lines (E19).

## §6 The tests

og-brawler-tests' `Source/OGBrawlerStdTests/Std/BrawlerStdTraitsTest.cpp`, thirteen cases under `[BrawlerStdGame]`, all also tagged
`[BrawlerStdTraits]`, which is that binary's `[@og]`. They call the hooks directly, with no session; a `LogCapture` installs a sink
for the `OGBLOG_G` lines and restores the previous one.

* `BrawlerStdGame.TheConfigsKillPlaneIsWrittenBeforeTheSeedReadsIt`: a kill plane of −3 rejects a placement at height −2.5; the
  default accepts it.
* `BrawlerStdGame.TheAuthoritysBodiesCreatedStampsTakesASlotAndTeleportsToItsPoint`: ids 1 and 2 get slots 0 and 1, bindings,
  and each its own slot's point; one slot line each.
* `BrawlerStdGame.AClientsBodiesCreatedStampsTheBindingsOnly`: bindings, no teleport, no slot, no spawn position.
* `BrawlerStdGame.TheNinthAuthorityBrawlerHoldsNoSlotAndGetsNoTeleport`: initial conditions 8, no teleport, one warning.
* `BrawlerStdGame.ANoSlotBrawlerWithAPlacementStillTeleportsToIt`: initial conditions 8, the teleport at the placement, one warning.
* `BrawlerStdGame.UnregisterFreesTheSlotAndThePreDietCapWarnsPerCharacterAboveFour`: the freed slot goes to the next id; the cap
  lines of §4.
* `BrawlerStdGame.PlaceAtReplacesTheSlotsPointAndUnregisterErasesIt`: a placement replaces the point and keeps the slot; an
  unregistered placement is gone.
* `BrawlerStdGame.SpawnPositionOfIsTheTeleportWrittenUntilUnregistered`.
* `BrawlerStdGame.AfterSessionConfiguredLogsTheSeed`: the seed line, the rejected line and the eight slot lines, text exact.
* `BrawlerStdGame.TheGameIsConstructibleBothWaysAndCarriesTheParkSnap`: compile-time.
* Three more run a session through og-sim-host's Std host over og-net's test network:
  `BrawlerStdGame.TheStdPortsPresentControlsAreTheDefaultsWithTheBrawlersParkSnap`,
  `BrawlerStdGame.ClientsJoinAtTheirSpawnSlotsAndALeaversSlotGoesToTheNextJoiner` (og-sim-host's `StdSessionHost-rationale.md`
  §12) and `BrawlerStdGame.AJoinerOfIndexOneStandsBesideItsPrimaryAtItsFirstAuthorityPose` (§7).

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

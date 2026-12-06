<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerRoster.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerRoster.h` (og-brawler-bevy task 4b). The header has no guards file: the rules it
carries are two `static_assert`s and three `OG_CHECK`s, and the og-brawler-tests cases pin the rest (§4).

**If this file and the header disagree, the header is authoritative and this file is stale.**

* **§1** says what the class is and who uses it.
* **§2** is its members, each with the Unreal line it mirrors.
* **§3** is the order of the three per-character effects.
* **§4** is where each of Unreal's roster guards went.
* **§5** is what it does not hold yet.
* **§6** is the test.

---

## §1 What it is

`class BrawlerRoster` is the engine-free mirror of the state and the per-character effects of Unreal's brawler roster, root
`Source/OGBrawlerUnreal/BrawlerRosterUImpl.h` and `.cpp`. It holds:

* the authority's set of registered ids, the pre-diet cap's denominator;
* the ring-out `SpawnSlotAllocator`, which is the **only** spawn-slot allocator of a host that uses it;
* the flag that the spawn table was seeded.

It is not a template and it logs nothing: each caller logs in its own channel. og-brawler's `BrawlerStdGame` (the Std host's game,
`BrawlerStdGame-rationale.md`) calls it and logs through `OGBLOG_G`; Unreal keeps its own roster today, and a later task (68b) can
make `BrawlerRosterUImpl` delegate to this class while keeping its `UE_LOG` lines.

The header includes std, glm, og-simulation and og-brawler only (the tier table's `OGBrawler` row).

## §2 The members

Unreal's lines are in root `Source/OGBrawlerUnreal/`.

| member | what | mirrors (Unreal) |
|---|---|---|
| `kPreDietCharacterCap` | 4, with a `static_assert` that it is at most `brawlerRingout::kMaxSpawnPoints` | `BrawlerRosterUImpl.h:28-36` |
| `seedSpawnPoints(placements, killPlaneHeight, staticData, compositionExists)` | checks `!seeded` and `!compositionExists` (`OG_CHECK`), then writes the kill plane if one is given, then seeds `staticData.m_ringoutStaticData.spawnPoints` through `brawlerRingout::seedFromLevelPlacements`, marks the table seeded and returns the seed | `BrawlerRosterUImpl.cpp:47-81` (the checks `:50-59`, the seed `:74-79`, the flag `:81`); the placements are the caller's, where Unreal walks the level's `APlayerStart`s (`:61-72`) |
| `seeded()` | the flag | `m_ringoutSpawnPointsSeeded`, read by `BrawlerRosterUImpl::checkSeeded` (`.cpp:113-121`) |
| `stampCharacterBindings(simulatable)` | `OG_CHECK` that the movement declaration's own body is its parent, then `setCharacterBindings` with `capsuleBodyId` = that body | `BrawlerRosterUImpl.cpp:126-140` |
| `writeSpawnTeleport(simulatable, position)` | the movement initial conditions' `teleportPending = 1` and `teleportPos = position` | `BrawlerRosterUImpl.cpp:142-146`, with the position a parameter where Unreal reads the capsule's location |
| `acquireSpawnSlot(simulatable, id)` | the ring-out initial conditions' `spawnSlot = acquire(id)`, written through, and returns it | `BrawlerRosterUImpl.cpp:154-158` |
| `spawnSlotOf(id)` | the allocator's `slotOf(id)` | none: Unreal reads its allocator nowhere else |
| `onRegistered(id, isAuthority)` | on the authority, inserts the id and returns the set's size; on a client returns 0 and inserts nothing | `BrawlerRosterUImpl.cpp:166-181`, without the warning, which the caller logs |
| `forgetCharacter(id)` | erases the id, then releases its slot | `BrawlerRosterUImpl.cpp:183-189` |
| `m_authorityRegisteredIds` | `std::set<uint32_t>`, with the set-not-counter `static_assert` | `BrawlerRosterUImpl.h:54-61` |
| `m_spawnSlots`, `m_spawnPointsSeeded` | the allocator and the flag | `BrawlerRosterUImpl.h:63, 67` |

Ids are `uint32_t`, the allocator's type; Unreal's are `unsigned int`, the same width on every target this builds for.

**The kill plane.** `seedSpawnPoints` takes it because the seed's rejection test reads it
(`brawlerRingout::spawnPointClearsKillPlane`, height above the kill plane plus `kSpawnPointKillPlaneMargin`, 1 m). So an override
must be written before the seed, and only after the checks, or a refused second seed would still have changed the static data.
Unreal passes none: its kill plane is the authored default (`brawlerRingout::StaticData`, −5 m).

**Not role-gated, by signature.** `seedSpawnPoints` and `forgetCharacter` take no role, so neither can be gated on one. Every peer
seeds, because every peer's ring-out step reads the spawn points (a client predicts its own respawn); and a client's release is a
no-op, because a client never acquires (`SpawnSlotAllocator::release` returns without a write when no entry holds the id).

## §3 The order of the three per-character effects

Unreal's `onBodiesCreated` stamps the bindings, writes the teleport, then (on the authority) takes the slot. The three are separate
functions here so a caller can compose them. `BrawlerStdGame` calls them as bindings, slot, teleport, because its default teleport
target is the slot's point. The three write disjoint fields (the simulatable's character bindings, the movement initial conditions
and the ring-out initial conditions) before the character's first step, and nothing reads them in between, so the order is not
observable.

## §4 Unreal's roster guards, and where each went

Unreal's `BrawlerRosterUImpl-guards.md` has five. None needs a guard here:

| Unreal | the prohibition | here |
|---|---|---|
| G-01 | the seed is a one-time write of the static data, before the composition exists, on every role | the two `OG_CHECK`s of `seedSpawnPoints`, as Unreal's two `checkf`s; no role parameter (§2) |
| G-02 | a refused sim id is final | not mirrored: this class has no sim id allocator yet (§5) |
| G-03 | the slot is written through from `acquire`, never clamped and never derived per peer | `acquireSpawnSlot` writes `acquire`'s answer and returns what it wrote. The case `BrawlerRoster.SpawnSlotsGoInArrivalOrderAndTheNinthGetsNoFreeSlotWrittenThrough` reads the ninth character's initial conditions as 8 (`kNoFreeSlot`); a clamp to 0 fails it (task 4b's control) |
| G-04 | the pre-diet cap warns once per over-cap character, at Warning, and never asserts | the warning is the caller's: `BrawlerStdGame::afterRegistered` (`BrawlerStdGame-rationale.md` §4) |
| G-05 | the release is ungated | no role parameter (§2). The case `BrawlerRoster.ForgetCharacterReleasesTheSlotForTheNextArrival` gives the next arrival the freed slot; the release removed fails it (task 4b's control) |

## §5 What it does not hold yet

* **The sim id allocator** (Unreal's `allocateSimCharacterId`, `BrawlerRosterUImpl.cpp:23-45`). The Std host still issues sim ids in
  admission order, from 1. The authority's seat policy adds it here (the std-game design's RQ1).
* **The score push** and the input-history forget are Unreal's presentation, not roster state.

## §6 The test

og-brawler-tests' `Source/OGBrawlerTests/BrawlerRosterTest.cpp`, six cases under `[BrawlerRoster]`, which is in `[@og]`
(`OgTagAliases.cpp`). Each builds a `SimulatableBrawler` from a default `simulatableBrawler::StaticData` and sets the movement
declaration's bodies by hand:

* `BrawlerRoster.StampCharacterBindingsCopiesTheMovementDeclarationsOwnBody`: own = parent = body 7 gives `capsuleBodyId` 7.
* `BrawlerRoster.WriteSpawnTeleportArmsTheMovementTeleportAtThePosition`: pending 1, the position bit-equal.
* `BrawlerRoster.SpawnSlotsGoInArrivalOrderAndTheNinthGetsNoFreeSlotWrittenThrough`: ids 1 to 8 get slots 0 to 7, the ninth 8 in
  its initial conditions, and a second acquire for id 3 returns 2.
* `BrawlerRoster.ForgetCharacterReleasesTheSlotForTheNextArrival`: after forgetting id 3, id 10 gets slot 2.
* `BrawlerRoster.OnRegisteredCountsTheAuthoritysSetOfIdsAndNothingOnAClient`: 1, 2, 2 for ids 1, 2, 1; 3 after forgetting an id
  that never registered; 0 on a client.
* `BrawlerRoster.SeedSpawnPointsSeedsTheTableFromThePlacementsOnce`: the placements sorted by name into slots 0 and 1, one rejected
  below the kill plane, the rest authored, equal to `seedFromLevelPlacements` on the same input and written into the static data.

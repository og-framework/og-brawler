<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerStdTraits.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerStdTraits.h` (og-brawler-bevy task 4a). The header has no prohibition, so it has no
guards file: the two rules it carries are `static_assert`s (§4).

**If this file and the header disagree, the header is authoritative and this file is stale.**

* **§1** says what the struct template is, who uses it, and why it is a template.
* **§2** is its members, each with the Unreal code it mirrors.
* **§3** is the static data it makes, value by value.
* **§4** is the compile-time checks.
* **§5** is what a host adds to it, and what it does not cover yet.
* **§6** is the test, and why it is a binary of its own.

---

## §1 What it is

`template <typename EngineTraitsT> struct BrawlerStdTraits` is the brawler's game for a host that is not Unreal: the types a session
names, the game hooks og-sim-session's `SessionRuntime` calls, the Jolt binding values and the world host's config. A Bevy, Godot or
engine-less host instantiates it over og-simulation-jolt's `StdJoltEngineTraits` and adds what is its own (§5). og-brawler-bevy's C
ABI (task 4) is the first such host.

It mirrors Unreal's brawler game (root `Source/OGBrawlerUnreal/`: `BrawlerSessionTraitsUImpl.h`, `BrawlerSessionGameUImpl`,
`BrawlerJoltBindingUImpl`) without sharing code with it: Unreal keeps its own traits, and every member here names the Unreal function
it mirrors (§2). What the two sides share is og-brawler's: the composition (`BrawlerComposition`), the systems' emplacement, the
neutral input and the root body (`BrawlerSessionGame`), the category ids (`CollisionCategoryConstants.h`).

**Why a template.** `StdJoltEngineTraits` is itself a template over the host's step engine and log function, so the engine traits
are a host's choice. og-brawler may not include og-simulation-jolt, og-sim-net or og-net headers (the tier table's `OGBrawler` row),
so the header names every engine type through `EngineTraitsT`: the two physics adapters, `kName`, `computeDeterminismFingerprint`,
`logEngineMessage`, and the world host's `Config` through `EngineTraitsT::WorldHost<SimulatableBrawler>`. The world config's fields
(`isAuthority`, `runInline`, `gravity`, `mappedCategories`, `log`) are written by name, so an engine traits type whose world host has
a config with those fields fits; with `StdJoltEngineTraits` it is og-simulation-jolt's `JoltTickWorldHostConfig`.

The header includes og-simulation's and og-brawler's own headers only.

## §2 The members

| member | what | mirrors (Unreal) | task 4 uses it for |
|---|---|---|---|
| `EngineTraits`, `Simulatable`, `PlayerInput`, `State`, `StaticData` | the engine traits it is given, `SimulatableBrawler` and its three types | `BrawlerSessionTraitsUImpl`'s aliases of the same names | its game traits type, which derives from this struct |
| `Composition`, `SystemsExec` | `BrawlerComposition<EngineTraitsT>` and its systems executor | `BrawlerCompositionUImpl` (the same template over Unreal's Jolt traits) | the session's composition |
| `WorldConfig` | the world host's config type | `TickDriverBackendUImpl::WorldConfig` (og-simulation-ue) | the return type of `worldConfig` |
| `AuthorityPresentationSlice` | `BrawlerSessionGame::AuthorityPresentationSlice` | `BrawlerSessionGameUImpl::AuthorityPresentationSlice` | the score per character |
| `kParkSnap` | `brawlerBodyParking::kParkSnap`, 500 (`BrawlerBodyParking-rationale.md`; computed from `brawlerProjectileSimulation::kParkHeight` until og-brawler-feature-separation task A2) | `BrawlerJoltBindingUImpl::kParkSnap` | the presenter's park snap (§5) |
| `kMappedCategories` | the category table's bits, `0x3F` | `BrawlerJoltBindingUImpl::mappedCategories` | the world config |
| `makeStaticData()` | `StaticData{}` | `BrawlerSessionGameUImpl::makeStaticData`, over the shipped console variables (§3) | the static data before the ABI's config changes it |
| `makeSimulatable(staticData)` | `SimulatableBrawler(staticData)` | `UOGBrawlerSimulatableComponent::makeSimulatable` | the prototype of every character the host registers |
| `emplaceSystems(...)` | forwards to `BrawlerSessionGame::emplaceSystems<Composition>` | `BrawlerSessionGameUImpl::emplaceSystems` (the same forward) | the session's systems executor |
| `neutralInput()` | forwards to `BrawlerSessionGame::neutralInput` | `BrawlerSessionGameUImpl::neutralInput` (the same forward) | the session's neutral input and the host's input mailboxes |
| `installGameLoggers(bool)` | routes og-brawler's `ogblog` sink to `EngineTraitsT::logEngineMessage` | `BrawlerSessionGameUImpl::installGameLoggers`, which routes it to `LogOGBrawler` | the brawler's own log lines, in the host's log |
| `backendFingerprint()` | the engine's determinism fingerprint, 16 hex digits, or `none` | `buildIdentityUImpl::backendFingerprint` (`OGBuildIdentityUImpl.cpp`) | the `[SimHost.Backend]` line |
| `backendToken()` | `kName`, then `:` and the fingerprint when there is one | `buildIdentityUImpl::backendToken` | the ABI's backend token (`jolt:<hex>`, as Unreal's) |
| `rootBodyId(simulatable)` | forwards to `BrawlerSessionGame::rootBodyId` | `BrawlerSessionGameUImpl::rootBodyId` (the same forward) | the session's body check |
| `authorityPresentationSlice_Step(systems, id)` | the score system's score and entry for `id` | `BrawlerSessionGameUImpl::authorityPresentationSlice_Step` | the score the authority presents |
| `worldConfig(isAuthority, staticData)` | the world host's config (below) | `TickDriverBackendUImpl::worldConfig` (og-simulation-ue) over `BrawlerJoltBindingUImpl` | the session's world |

Every function is static and defined below the struct, inside the header's `OGSIM_OPTIMIZE_OFF` pair, as `BrawlerSessionGame`'s
are.

**`worldConfig`** writes what Unreal's does, field by field: `isAuthority` as given, `runInline = false`, the gravity from the static
data's movement gravity through `brawlerStdTraits::worldGravity` (§4), `mappedCategories = kMappedCategories`, and
`log = &EngineTraitsT::logEngineMessage`. Unreal sets `contactCounts` from the console variable `og.Jolt.ContactCounts`, default 0;
this struct leaves the config's default, `false`, since a Std host has no console variables. The other fields keep their defaults
on both sides.

**`installGameLoggers`** sets og-brawler's process-wide `ogblog` sink. On a Std host `logEngineMessage` is the host's log function
(`ogsimhoststd::logLine` in the test), which routes each line to the calling thread's peer, so every peer in one process can install
the same sink. Unreal splits the lines by their `[Verbose]` and `[Warning]` prefixes into log levels; here the prefix stays in the
line. The `isAuthority` argument is unused on both sides.

**`backendIdentity`** (private) computes the fingerprint once per instantiation, with `logEngineMessage` as the Jolt runtime's log,
and formats it as `resolveBackendIdentity` in `OGBuildIdentityUImpl.cpp` does. Over Jolt the test's run printed
`fingerprint=da3fb8fcd6728b59`, the value og-brawler-bevy task 2's stand-in printed as `jolt:da3fb8fcd6728b59`.

## §3 The static data

`makeStaticData()` returns `StaticData{}`, whose five movement parameters default to the values Unreal ships. Unreal reads them once
from four console variables and the engine's gravity, and converts centimetres to metres (`ueFrame::lengthToSim`, centimetres / 100):

| parameter | `StaticData{}` | Unreal's shipped value |
|---|---|---|
| movement model | `ContinuousAccelBrake` | `OGBrawler.MovementModel`, default 0 = `ContinuousAccelBrake` |
| max walk speed | 1.0 m/s | `OGBrawler.MoveSpeed`, default 100 cm/s |
| step period | 20 ticks | `OGBrawler.StepPeriodTicks`, default 20 |
| step speed | 1.0 m/s | `OGBrawler.StepSpeed`, default −1, which follows `MoveSpeed`: 100 cm/s |
| gravity | −9.8 m/s² | `UPhysicsSettings::DefaultGravityZ`, the engine's −980 cm/s² (the project's `Config/DefaultEngine.ini` does not set it) |

The console variables and their read are in root `Source/OGBrawlerUnreal/MovementSchemeCVar.cpp`
(`AOGBrawlerSimulationManager::readMovementStaticDataCVars`); no `Config/*.ini` file sets them. Every other static-data constant,
the ring-out kill plane, respawn delay and spawn points among them, is authored in `simulatableBrawler::StaticData` and the same on
both sides. Unreal then replaces the spawn points with the level's player starts (`BrawlerRosterUImpl::seedSpawnPointsFromLevel`); a
Std host that has spawn points of its own writes them into the static data before its session starts (task 4's config).

## §4 The compile-time checks

Both are namespace-scope `static_assert`s in `brawlerStdTraits`, so they are checked by every file that includes the header.

* **The category table is Unreal's.** `kCategoryTable` lists the six categories in the order of
  `BrawlerJoltBindingUImpl::categoryChannels`, and `kMappedCategories`, its bits, must be `0x3F`. A row dropped or replaced fails it.
  *Seen failing (task 4a):* `world` replaced by a second `body` fails it, and the test's own copy of the check. A category added to
  `CollisionCategoryConstants.h` does not fail it; that edit is guarded there (`CollisionCategoryConstants-guards.md` G-01, which
  names this table).
* **The world gravity keeps `+0` in its two flat components.** `worldGravity(g)` is `simFrame::withHeight(glm::vec3(0.f), g)`, and the
  assert evaluates it at −9.8: the up component is −9.8 and the other two have the bit pattern of `+0`. `simFrame::kUp * g` would
  make them `-0`, and the step and shadow worlds would integrate with `-0` where Unreal's have `+0`. This is og-simulation-ue's
  `TickDriverBackendUImpl` G-06 as a compile-time check: the formula lives in one constexpr function, so the assert sees the formula
  `worldConfig` uses. *Seen failing (task 4a):* with `return simFrame::kUp * gravity;` the assert fails.

The two clang arms (clang-cl with eager template parsing, and the Android NDK's clang with libc++) compile the header with every
member instantiated over `StdJoltEngineTraits`; MSVC accepts a dependent `get` without `template`, and the libc++ arm fails on it
(task 4a's notes).

## §5 What a host adds, and what this does not cover yet

A host's game traits type derives from `BrawlerStdTraits<E>` and adds:

* `using Game = BrawlerStdTraits<E>;`, or a type derived from it that adds or replaces hooks. og-brawler's own is
  `BrawlerStdGame<E>` (`BrawlerStdGame-rationale.md`, og-brawler-bevy task 4b), which adds the game instance hooks below;
* a `NetConfig` with `tickFrequencyHz` (and the wire token fragment where the host needs it; og-sim-net is not og-brawler's to
  include);
* the specialization `SimulatableOwnerTraits<SimulatableBrawler>` naming the host's channel for both roles
  (`ogsimhoststd::Channel<SimulatableBrawler>` on the Std host). **One per program:** it is a specialization of an og-simulation
  template, so a binary that also holds another one (og-brawler-tests' mock owners) has two definitions of one class (§6);
* the host itself (og-sim-host's `StdSessionHost<GameTraits>`), its static world and its connection handling.

Two things Unreal does that this header does not, both closed outside it:

* **After a brawler's bodies are created,** Unreal's roster (`BrawlerRosterUImpl::onBodiesCreated`) stamps the character bindings
  (the capsule's body id, which the hit detector, the hit routing and the attack machine read), seeds a teleport to the pawn's
  capsule position, and on the authority takes a spawn slot. This struct is all-static and holds no per-session state, so these
  are `BrawlerStdGame<E>::afterBodiesCreated` over og-brawler's `BrawlerRoster` (task 4b), with the spawn table's seed, the
  pre-diet cap warning and the unregister release beside it. og-sim-host's Std port owns the game instance and calls them (task
  4c). Before task 4c its `bodiesCreated` hook had an empty body, so a Std brawler had no character bindings and started at its
  prototype's position.
* **The park snap.** Unreal hands `kParkSnap` to the presenter (`UEPresentControls::fromConsoleVariables`); the Std port presents with
  `PresentControls{}` and the game's `kParkSnap` (task 4c; before it, `parkSnap` was infinite). `BrawlerStdGame<E>` inherits this
  struct's `kParkSnap`, 500.

## §6 The test

og-brawler-tests' `Source/OGBrawlerStdTests/Std/BrawlerStdTraitsTest.cpp`, one case,
`BrawlerStdTraits.AnAuthorityAndAClientStepAndRegisterABrawlerOverStdJoltWithoutUnreal` (`[BrawlerStdTraits]`). Over
`StdJoltEngineTraits<ogsimhoststd::Engine, &ogsimhoststd::logLine>` it checks the world config field by field and the backend token,
then runs an authority and a client on og-sim-host's Std host over og-net's virtual network, on a floor box. The client takes its id
from the roster and registers its brawler; the authority registers it from the connection. It checks: both registered it once, no
refusals; the authority stepped and the client predicted at least 75 ticks after it; the brawler's own log lines reached the
authority's log; one `[SimHost.Backend]` line with this struct's fingerprint; no `[SpatialQuery.` error on either peer; and on both
peers the last 30 presented poses stand on the floor (y between 1.0 and 1.12; measured 1.06).

**A binary of its own.** og-brawler-tests' `OGBrawlerTests` binary specializes `SimulatableOwnerTraits<SimulatableBrawler>` with
mock owners (`SimulationNetSyncTest.cpp`, `SimulationInputResolutionTest.cpp`), and this case needs the Std channel. Two different
specializations in one program violate the one-definition rule, and the linker would fold the functions both files instantiate (task
4a measured 24 external functions of `SimulationNetSync<SimulatableBrawler>` and `SimulationInputResolution<SimulatableBrawler>`
defined by both objects). So the case is in its own folder, fenced from `OGBrawlerTests` by a `.ubtignore` beside it (UBT scans a
module's folder recursively), and built by its own target, root `Source/OGBrawlerStdTests/`, whose `[@og]` alias is
`[BrawlerStdTraits]`. og-brawler-tests' CMake glob covers `Source/OGBrawlerTests/` only.

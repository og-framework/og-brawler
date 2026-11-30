<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerComposition.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerComposition.h` (og-brawler-bevy task 1). Prohibitions: `BrawlerComposition-guards.md`.

**If this file and the header disagree, the header is authoritative and this file is stale.**

* **§1** says what the struct template is and who instantiates it.
* **§2** is its members.
* **§3** is the compile-time checks on it.
* **§4** is the systems list.
* **§5** is where it came from and what stayed in Unreal.
* **§6** is the test.

---

## §1 What it is

`template <typename EngineTraitsT> struct BrawlerComposition` is the brawler's composition: the simulatable pack, the storage, the
three peers, the integration and systems executors, the hit detector, the systems list and the manager built from them. It names
no engine type. Of its parameter it reads two member types, the physics adapters `EngineTraitsT::BodyAdapter` and
`EngineTraitsT::QueryAdapter`, and nothing else, so an engine traits type needs only those two for the composition (a session needs
more of it).

| who | instantiates it over |
|---|---|
| Unreal, root `Source/OGBrawlerUnreal/BrawlerCompositionUImpl.h` | `EngineTraits`, the Jolt traits `BrawlerSessionTraitsUImpl.h` names: `using BrawlerCompositionUImpl = BrawlerComposition<EngineTraits>;` |
| og-brawler-tests, `BrawlerCompositionTest.cpp` | `brawlerCompositionTest::JoltEngineTraits`, which holds the two Jolt adapter aliases and nothing else |

It is a struct and not a namespace so that the whole composition passes as **one template argument**: a session's traits type
names it as its `Composition`, and og-sim-session's `SessionRuntime` reads `Simulatables`, `Systems` and the core aliases through
it (§3). Only the template's name reaches file scope (`⛔G-01`).

The header includes og-simulation's and og-brawler's own headers only: no engine, og-simulation-jolt, og-tickdriver, og-sim-net or
og-net header. Nothing in it is a function, so it has no `OGSIM_OPTIMIZE_OFF` pair.

## §2 What it holds

Member aliases in this order, two of them alias templates (`IntegrationExecFor` and the systems' expander `SystemsExecFor`), and
one `static_assert` (§3):

| member | what |
|---|---|
| `Simulatables` | `SimulatableList<SimulatableBrawler>`, the pack |
| `Storage`, `NetSync`, `InputResolution`, `Reconciliation` | og-simulation's storage and three peers, `apply_t` of the pack |
| `RenderSnapshot` | `RenderSnapshotT<kMaxSimulatableSlots * 6>` |
| `IntegrationExecFor`, `IntegrationExec` | the integration executor's bind wrapper and the executor over the pack |
| `HitDetectionSystem` | `brawlerHitDetection::System` over the two adapters |
| `Systems` | the four systems in firing order (§4) |
| `SystemsExecFor`, `SystemsExec` | the systems executor's bind wrapper and the executor over `Systems` |
| `Manager` | og-simulation's `SimulationManager` over the integration executor, the three peers, the systems executor, the storage and the static data |

**`Simulatables` is the single source of truth for the pack.** The storage, the three peers, the integration executor and the
systems executor are all derived from it, and the manager from them; widen it and they all follow (`⛔G-01`). The og-simulation
primitives are named unqualified because og-simulation's core lives in the global namespace.

**`IntegrationExecFor` is a bind wrapper.** `SimulationIntegrationExecutor`'s leading three parameters are engine- and game-specific
(the static data and the two physics adapters), so `apply_t` cannot unpack the pack marker into them. The wrapper fixes those three
slots first, and `apply_t` then applies the pack, which keeps `Simulatables` the single source of truth. Its two adapter slots are
the template's only use of `EngineTraitsT`, with the hit detector's.

**`SystemsExec`'s template order is the systems' firing order** (og-simulation's systems executor: firing order is template
parameter order), and that order is the order of the `Systems` list it is built from (§4). Detection must fire before routing in the
same `preIntegrate` pass; the `static_assert` below the alias holds that (§3). The roles each system fires on are not set here: each
system declares its own role affinity (`kRoleAffinity`), and the executor gates every hook on the role the manager hands it.

**The 6 in `RenderSnapshot`** is the number of bodies in the brawler's physics composite. The class-scope `static_assert` in
og-tickdriver's `TickDriverPresenter` checks it: the snapshot's `kMaxBodies` must equal `kMaxSimulatableSlots` times the presenter's
`kDeclarationsPerSlot` (`declarationCountOf` the source's `PhysicsComposite`, the brawler's physics composite).

## §3 The compile-time checks

* **Detection fires before routing.** The `brawlerHitDetection::firesBefore` `static_assert` under `SystemsExec`. It is a member of
  the class template, so it is checked for every instantiation: Unreal's and the test's. Its message is the one it carried in the
  Unreal header, unchanged, and still names `BrawlerSystemsExec`, the name `SystemsExec` had in the Unreal manager before the
  composition had its own header. *Seen failing (og-brawler-bevy task 1):* with routing listed before detection in `Systems`,
  og-brawler-tests failed to compile at this assert, instantiated from the test over its non-Unreal traits, and the Unreal Editor
  build failed at it too.
* **Unreal keeps the pre-move types.** Three `static_assert`s in root `Source/OGBrawlerUnreal/BrawlerCompositionUImpl.h` compare
  Unreal's instantiation with the composition spelled out as it was before the move: `Systems` with the four systems in their
  order, `SystemsExec` with the executor over them, and `Manager` with the manager over that executor. This is the order fence at
  the Unreal site. A list that keeps detection before routing but changes any other position passes `firesBefore` and fails the
  fence. *Seen failing (task 1):* the score and respawn-slot systems swapped (the first two asserts fail), and the manager's
  net-sync and input-resolution arguments swapped (the third fails). The fence pins Unreal's instantiation only; another engine's
  is checked by `firesBefore` and its own session's checks.
* **The session's core systems and executors are og-simulation's.** og-sim-session's `SessionRuntime::compositionContractsHold`
  asserts that the session's own `Storage`, `Reconciliation`, `InputResolution`, `NetSync`, `ManagerType`, `IntegrationExec` and
  `SystemsExec` are its traits' `Composition`'s (user ruling 2026-10-24: a game uses og-simulation's own core systems and executors).
  The session spells the two executors itself, from this struct's `Simulatables` and `Systems`, so a reordered `Systems` list changes
  both sides and passes those rows; `firesBefore` and, on Unreal, the fence are what fail it.

## §4 The systems list

`Systems` is og-simulation's `SystemList` (`SimulatableList.h`): `SystemList<HitDetectionSystem, brawlerHitRouting::System,
brawlerRingout::ScoreSystem, brawlerRingout::RespawnSlotSystem>`, and `SystemsExec` is `apply_t<SystemsExecFor, Systems>`, the shape
of `IntegrationExec` (§2). A session spells its own `SystemsExec` from `Systems`, so a game hands the session its list, not an
executor.

**The fourth system.** `brawlerRingout::RespawnSlotSystem` (`BrawlerRingoutRespawnSystem.h`) is `AuthorityOnly`. It moves a respawn
off a spawn point another character occupies, by rewriting the wire-carried `brawlerRingout::InitialConditions::spawnSlot` in its
`preIntegrate` (the respawn tick) and `postIntegrate` (the death tick). Its position in the list is free: no other system reads or
writes `spawnSlot`, and the score system reads only the ring-out `State` and `DerivedState`, which it does not write. The golden
harness (`GoldenTraceScene.h`, og-brawler-tests) carries the same four systems in the same order.

**Why og-simulation's `SystemList`, not `SimulatableList`.** `SimulatableList` is the simulatable pack: the systems executor takes
the simulatables through it, and its `IsSimulatableList` concept gates each system's `RequiredSimulatables`. A list of systems
spelled as a `SimulatableList` would model that concept and read as a list of simulatables. `SimulatableList.h` asserts that
`SystemList` does not model `IsSimulatableList`.

**Why inside the struct.** Only the template's name reaches file scope (`⛔G-01`), so the expander `SystemsExecFor` is a member alias
template, as `IntegrationExecFor` is.

**`SystemsExecFor` is the systems' bind wrapper.** Like `IntegrationExecFor` (§2), it fixes the executor's leading parameters (the
simulatable list and the static data), and `apply_t` applies the list's pack to it through the `apply<F, SystemList<Ts...>>`
specialization.

**The order.** Firing order is template order (§2), so the list's order is the order the systems fire in. Detection before routing
is `firesBefore`'s; any other order is the game's choice (the user's ruling, 2026-10-24: a game chooses its systems and their order,
its static data, its engine through its traits, and its physics backend). On Unreal the fence (§3) pins today's order, so changing
it there is an edit of the fence too.

**Who builds the executor.** `BrawlerSessionGame::emplaceSystems<CompositionT>(systemsExec, bodyAdapter, queryAdapter)` (og-brawler's
`BrawlerSessionGame.h`) emplaces it: the hit detector over the two adapters it is handed, then the routing, score and respawn-slot
systems, value-initialised, in the list's order.

## §5 Where it came from (og-brawler-bevy task 1)

Until og-brawler-bevy task 1 the composition was `struct BrawlerCompositionUImpl` in root `Source/OGBrawlerUnreal/`, over Unreal's
global `EngineTraits` alias. The task moved it here in two steps:

* **(a) the move, verbatim.** The includes and the struct, byte for byte, into this header; the Unreal header included it.
* **(b) the adaptation.** The struct became this class template over `EngineTraitsT`; its four `EngineTraits::` names became
  `typename EngineTraitsT::` (two in `IntegrationExecFor`, two in `HitDetectionSystem`); the G-01 tag points at this file's guards.
  The Unreal header became the alias `BrawlerCompositionUImpl = BrawlerComposition<EngineTraits>` and the order fence (§3).

**`using`, not a derived struct.** Unreal names the composition as an alias, so `BrawlerCompositionUImpl` and
`BrawlerComposition<EngineTraits>` are one type and every member is the instantiation's own. A derived struct would have been a second
type with the same members. No file declares `BrawlerCompositionUImpl` ahead of its definition, so the alias keeps every existing
spelling compiling.

## §6 Tests

og-brawler-tests' `BrawlerCompositionTest.cpp` (`[SimulatableBrawler]`, in the `[@og]` set) includes this header first, so the
header compiles without any engine header before it. It instantiates the composition over `brawlerCompositionTest::JoltEngineTraits`
(the two Jolt adapter aliases), asserts its `Systems` and `IntegrationExec` at compile time, and in
`BrawlerComposition.ItsSystemsExecutorIsEmplacedOverJoltAdaptersWithoutUnreal` builds a Jolt world and the two adapters, emplaces the
systems executor through `BrawlerSessionGame::emplaceSystems`, and checks that the hit detector holds those two adapters and that
the score system starts with no entry.

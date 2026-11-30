<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerSessionGame.h` — rationale

Companion to og-brawler's `OGBrawler/BrawlerSessionGame.h` (og-session-runtime task 26). Prohibitions:
`BrawlerSessionGame-guards.md`.

**If this file and the header disagree, the header is authoritative and this file is stale.**

---

## §1 What it is

`BrawlerSessionGame` holds the brawler's session statics that name no engine type: the facts an engine-free session runtime asks
of the game (og-session-runtime design §3.5, question Q13: "move only the statics that are already engine-free"). Unreal's
`BrawlerSessionGameUImpl` (root `Source/OGBrawlerUnreal/`) forwards to them; a Godot adapter would do the same.

| static | what |
|---|---|
| `neutralInput()` | the input the resolution uses for a tick with none: `simulatableBrawler::getZeroPlayerInput()`, whose aim is `(0,0,1)` (⛔G-01) |
| `AuthorityPresentationSlice` | the authority-only state the frame presents for one character: its ring-out score and whether the score system has an entry for it (default: 0, none) |
| `rootBodyId(simulatable)` | the character's own body, the movement composite's `PhysicsDeclaration::bindings.ownBodyId` |
| `emplaceSystems<CompositionT>(systemsExec, bodyAdapter, queryAdapter)` | emplaces the composition's systems executor: `CompositionT::HitDetectionSystem` over the two adapters it is handed, then the hit routing, ring-out score and ring-out respawn-slot systems, value-initialised (og-brawler-bevy task 1) |

All three are defined `inline` inside the header's `OGSIM_OPTIMIZE_OFF` pair. `neutralInput()` and `rootBodyId(…)` are plain
functions, so they compile with optimisation off, as their bodies did in the Unreal class's header and `.cpp`.
`emplaceSystems` is a function template, and MSVC compiles a template's instantiation with the optimisation state at the end of
the instantiating translation unit, which is on in every engine `.cpp`; so in Unreal's Development build its body now compiles
optimised, where it compiled unoptimised in `BrawlerSessionGameUImpl.cpp`. It holds no floating-point arithmetic.

`emplaceSystems` takes the composition as an explicit template argument (`CompositionT`: Unreal's `BrawlerCompositionUImpl`, or
any `BrawlerComposition<EngineTraitsT>`) and deduces the two adapter types from its arguments; the hit detector's constructor
takes them as `CompositionT`'s adapter types, so an adapter that does not convert to them fails to compile there. Its local alias
`BrawlerHitDetectionSystem` keeps the three moved statements byte for byte as they were in the Unreal hook.

## §2 What moved, and what did not

og-session-runtime task 26 step (a) moved the three items above unchanged from `BrawlerSessionGameUImpl.h` / `.cpp` (root commit
`6e7edb6`); step (b) gave this header its own documents, its guard a new id here (the Unreal file's G-01 is retired) and the
slice's score its og-brawler spelling `uint32_t` (CoreTypes' `uint32` at (a); og-simulation's `OGTypes.h` declares the same
alias for standalone builds, so both compiled). The design's list named more; they stay in the Unreal class:

| static | why it stays |
|---|---|
| `authorityPresentationSlice_Step(systems, id)` | it names the Unreal composition's `SystemsExec`, whose hit-detection system is built over the Jolt adapters; its body reads only the score system, so a version templated on the executor could move (left for later) |
| `backendFingerprint()` | it is `OGBuildIdentityUImpl.h`'s (the engine's CoreMinimal.h, FString), which resolves the Jolt determinism fingerprint |
| `installGameLoggers(isAuthority)` | it installs an Unreal log sink (`FString`, `UE_LOG`, `LogOGBrawler`) |
| `gravity` | it is not a static of either class: the session hooks' `BrawlerSessionHooksUImpl::gravity(staticData)` |
| `tickFrequencyHz` | it is not a static of either class: `UEBrawlerNetConfig::tickFrequencyHz`, in a file that includes og-sim-net |

og-session-runtime task 26 kept `emplaceSystems(…)` in the Unreal class, because it named the engine's adapters
(`EngineTraits::BodyAdapter`, `QueryAdapter`, the Jolt traits) and the Unreal composition's `SystemsExec`. og-brawler-bevy task 1
moved the composition into og-brawler (`BrawlerComposition.h`), and with it the hook's body, here, as the template over the
composition of §1. `BrawlerSessionGameUImpl::emplaceSystems` keeps its declaration and forwards:
`BrawlerSessionGame::emplaceSystems<BrawlerCompositionUImpl>(systemsExec, bodyAdapter, queryAdapter)`.

og-brawler includes no og-tickdriver, og-simulation-jolt, og-sim-net or og-net header (its row in the module tier table); this
header includes `<cstdint>`, `<optional>` and `<utility>` (`std::piecewise_construct`), og-simulation's `BodyId.h` and
`CompilerControl.h`, and og-brawler's `SimulatableBrawler.h` and the three system headers `emplaceSystems` constructs
(`BrawlerHitRoutingSystem.h`, `BrawlerRingoutRespawnSystem.h`, `BrawlerRingoutScoreSystem.h`). It does not include
`BrawlerComposition.h`: the composition is the template's argument, and the hit detector's type comes from it.

## §3 Tests

og-brawler-tests' `BrawlerSessionGameTest.cpp` (`[SimulatableBrawler]`, in the `[@og]` set): the neutral input equals the zero
input field by field and differs from a value-initialised input in its aim; the slice defaults to no score entry and carries its
score as `uint32_t`. The test includes this header first.

`emplaceSystems` is exercised by og-brawler-tests' `BrawlerCompositionTest.cpp` (`[SimulatableBrawler]`): over a non-Unreal
composition (`BrawlerComposition` over the Jolt adapters) it emplaces the executor and checks that the hit detector holds the two
adapters it was handed (`BrawlerComposition-rationale.md` §6). On Unreal the session calls it through the hook on both roles.

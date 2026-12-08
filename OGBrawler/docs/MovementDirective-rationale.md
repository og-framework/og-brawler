<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `MovementDirective.h` — rationale

Source: `OGBrawler/Character/MovementDirective.h`. Its prohibition is in `MovementDirective-guards.md`.

**Provenance.** og-brawler-feature-separation task A19 (2026-12-08), the last task of that initiative's first stage. The
design is the initiative's roles addendum, §R4.3, in its workspace outside this repository.

## 1. What it is

Until A19 the movement simulation read the attack machine's `State` through three predicates of its own, and the
hold-guard bit of the input byte itself. Since A19 it asks one function once per tick and reads the answer:

| field | value | movement's `integrate` reads it as |
|---|---|---|
| `frozen` | `rooted \|\| machineFreezesMovement(machineState)` | `frozen`: step 1's gate and the state's frozen bit |
| `launched` | `machineLaunchesMovement(machineState)` | `committed` |
| `locked` | `machineLocksMovement(machineState)` | `locked` |
| `attackEndTick` | `machineState.m_attackEndTick` | the `locked` branch's end tick (`BrawlerMovementSimulation-guards.md` G-24) |

`brawlerCharacter::directiveOf(machineState, rooted)` builds it. Movement's `integrate` calls it where it used to bind
`machineState`, passing `deps.external.get<dAttackMachineSimulation::State>()` and its new `rooted` parameter, and reads
only the directive after that: there is no `machineState` local any more. The three locals `frozen`, `committed` and
`locked` keep their names, so every line below them is unchanged except the end-tick read.

The namespace is `brawlerCharacter`, the folder `OGBrawler/Character/`: the directive is the character's word to its
movement, made from what the attacks and the guard decided, and it belongs to neither of them.

## 2. The three predicates

`machineFreezesMovement`, `machineLaunchesMovement` and `machineLocksMovement` moved verbatim from
`BrawlerMovementSimulation.h`, with their names and their namespace `brawlerMovementSimulation` (the initiative keeps
names and namespaces on a move). They are not private to the directive because two tests outside the movement call one
of them by name: `PlatformEdgeTest.cpp` and `SupportLawScorecardTest.cpp` use
`brawlerMovementSimulation::machineLaunchesMovement`. `BrawlerMovementSimulation.h` includes this header, so every file
that reached the predicates through it still does.

Their history (why the freeze and the launch are two whole predicates, why `HitFlinch` alone stopped freezing, why the
lock carries no tag) is in `BrawlerMovementSimulation-rationale.md` §20. The prohibition on the pair that reads
`m_hitReaction` is `MovementDirective-guards.md` G-01.

## 3. `rooted`, and the order of the `||`

`rooted` is `brawlerGuard::rootsCharacter(input)` (`GuardSeam.h`). `SimulatableBrawler::integrate` computes it beside the
ground sample, before the machine runs, and passes it to movement's `integrate` as its last argument.

**It is the value movement computed before A19.** Movement tested
`(input.getPlayerInput().flags & kInputFlagHoldGuard) != 0u`, where `getPlayerInput()` is its own `PlayerInputView`, which
`PlayerInputView::from` fills with `.flags = in.flags` from the `SyncedPlayerInput` that `SimulatableBrawler::integrate`
holds by `const` reference for the whole tick. `rootsCharacter` tests `(input.flags & kInputFlagHoldGuard) != 0u` on that
same struct: the same byte, the same mask, on the same tick. `MovementDirective.RootedIsTheOldBitTestOnEveryFlagsByte`
compares the two on all 256 flags bytes, through the view.

`rooted` comes from input, not from any `State`, so passing it hides no ordering edge. A guard kind whose
`rootsCharacter` read its own state would make that edge real, and it would have to be declared then.

`frozen` keeps the old order of its `||`: the input bit first, then the machine. Neither side has a side effect, so the
order changes no value; it is kept so that the expression reads as it did.

## 4. The machine edge is still declared

Movement's `Dependencies::External` is still `ExternalDeps<const dAttackMachineSimulation::State&>`, and `integrate` still
takes the machine's `State` from `deps.external`. So `compositeDetail::findFirstViolation` still sees the machine →
movement edge, and the composite's `ExecutionOrder` must still run the machine first.
`MovementDirective.MovementStillDeclaresTheMachineEdge` checks it at compile time: the shipped order validates, a machine
owner before movement validates, and movement before that owner is an `ExecutionOrderViolation` with movement as the
consumer.

## 5. What movement no longer names

`OGBrawler/Movement/` names no `DAttackState::`, no `brawlerGuard` and no `kInputFlagHoldGuard`. The bit constant moved
to the flags byte's own header (`BrawlerSyncedPlayerInput-rationale.md` §9), and the guard seam reaches it there.
Movement still includes the machine's header, for the `State` type of its external dependency.

## 6. Access

`directiveOf` takes the machine's `State` by `const` reference and `rooted` by value, and returns the directive by value.
Movement's new parameter is a `bool` by value. Nothing gains a writable path: movement read the machine's `State`
through a `const` reference before and still does.

## 7. The pins

`MovementDirectiveTest.cpp` in og-brawler-tests:

| case | pins |
|---|---|
| `MovementDirective.EveryRowIsTheOldPredicates` | the four fields against the old expressions written out, over the four machine states, both reaction kinds, both `rooted` values and four end ticks; and how many rows each field is true on |
| `MovementDirective.RootedIsTheOldBitTestOnEveryFlagsByte` | `rootsCharacter` against the old bit test through movement's view, on every flags byte |
| `MovementDirective.MovementStillDeclaresTheMachineEdge` | movement's external dependency, and the order the validator accepts (§4) |

The movement's own suite drives `integrate` through three rigs. `BrawlerMovementSimulationTest.cpp`'s rig asks
`rootsCharacter` of a `SyncedPlayerInput` carrying its flags byte, so its hold-guard cases still go through the bit; the
rigs in `BrawlerGroundSampleTest.cpp` and `GroundAlignedKnockbackTest.cpp` send a zero flags byte and pass `false`.

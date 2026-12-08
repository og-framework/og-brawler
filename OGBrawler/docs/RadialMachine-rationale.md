<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: startSwing -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
<!-- lint-external-ref: handleDualPress -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
<!-- lint-external-ref: queueFollowUp -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
<!-- lint-external-ref: chainQueuedSwing -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
# `RadialMachine.h` — rationale

The radial swing's part of the attack state machine: its eight hooks in `brawlerRadial`, the follow-up ids and table,
the follow-up press, and the swing's initial conditions. The **prohibitions** are in `RadialMachine-guards.md`; nothing
here is a fence. The machine's narrative (the swing entry, the dual press, the follow-up rule) stays in
`DAttackMachineSimulation-rationale.md`, which describes the machine as one; this file holds what the header's tags
point at, and the hook contract.

**Provenance.** og-brawler-feature-separation task A13 (2026-12-07) moved the radial's per-attack pieces out of
`DAttackMachineSimulation.h` verbatim (the follow-up ids, `followUpSequenceFor`, `followUpPressSequence`,
`setRadialSimulationInitialConditions`, and four blocks of `integrate3` as functions). Task A14 (2026-12-08) turned the four
blocks into the hooks, gave the header this docs pair and re-homed its derivation (§2, the machine rationale's §8.2).

⚠ **This file is not the source of truth for any VALUE.** Where it quotes a number, the code and the tests win.

---

## 1. The hooks

`integrate3` (the core, `DAttackMachineSimulation.h`) asks each feature the same eight questions; the order it asks them
in is the core's, and is in `DAttackMachineSimulation-rationale.md` §18.

| hook | what it does | it was (A13) |
|---|---|---|
| `wantsStart(playerInput)` | `attackLeft \|\| attackRight` | the test at the top of `startSwing` |
| `start(…)` | classify the press; on a real swing write the end tick, go `Attacking` and set the radial's initial conditions; returns whether it started | the body of `startSwing` |
| `onOtherStarted(ic)` | hand the radial `kOtherAttackStarted` (the projectile's id) so it early-returns and the weapon stays idle | the radial write inside `launchHadouken` |
| `whileAttacking(…, pressClaimedByAnotherAttack)` | the dual press, then the follow-up queue; a press another attack claims is no follow-up press | `handleDualPress`, then `queueFollowUp` |
| `isBusy(radialState)` | the radial still has a swing (`currenSequenceId` is not `InvalidAttackSequenceId`) | the second half of the exit test |
| `chain(…)` | start the queued swing; returns whether there was one | the queued-chain branch (`chainQueuedSwing`) |
| `cancel(ic, state)` | drop the queue and clear the radial's initial conditions | the two lines every cancel wrote after the active id |
| `ownsAttackId(id)` | `kAttackIds.contains(id)`, ids 0 to 4 (`RadialAttackIds.h`) | `isRealAttackSequence` in the dual press |

**Access.** Each hook takes only what its old lines read or wrote: the machine's `State&` where it writes it, the
radial's `InitialConditions&` only in the hooks that write it, the radial's `State` and the ground sample by const
reference, and nothing of the projectile's. `whileAttacking` learns whether the projectile claims the press as a
`bool`, computed by the core (`DAttackMachineSimulation-guards.md` G-09), so this header includes nothing of the
projectile's.

**Ids.** `kAttackIds` is `{ 0, 5 }`: the five authored sequences, which index the sequence table. `kOtherAttackStarted`
is `kHadoukenSequenceSentinel`, the value the radial simulation early-returns on; a `static_assert` beside it holds that
it is outside the radial's ids and is not `InvalidAttackSequenceId`, and one in the core holds that it is the
projectile's one id. `ownsAttackId` agrees with `isRealAttackSequence` on every value the active id takes: the writes are
`classify` (0, 1 or 4), 4, the queue (4, 2 or 3), the sentinel and `InvalidAttackSequenceId`.

---

## 2. The `Idle` swing entry: the radial's deactivate tick plus one ∴D-01

<!-- header lines 708-711 -->
> [movement-sim task 84] WRITE SITE 1 of 3. End tick = the radial's deactivate tick
> + 1: the edge fires THIS tick (the radial resets its timer to 0 and then adds one
> dt), it deactivates on `tick + swingTickCount`, and this machine -- which runs
> BEFORE the radial -- sees that Invalid one tick later and exits then.

Derivation. On tick T the machine writes the new sequence into the radial's `InitialConditions`, and
the radial, running later on the same tick, takes its edge: `setInitialConditions` resets
`attackTimer` to 0 and the swing branch adds one `dt`. After k = `swingTickCount(getDuration(), dt)`
additions, the radial's `<` test fails on tick T + k and it deactivates. The machine runs **before**
the radial, so it first sees the invalid sequence on tick T + k + 1 and goes `Idle` then. That tick is
the field's value.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this section was `DAttackMachineSimulation-rationale.md`
§8.2, with id D-02. It moved here verbatim after an R0 check of every sentence against the tree; the only
correction is the heading. The machine still runs before the radial in `SimulatableBrawler::integrate`, and
`brawlerRadial::start` writes the new sequence into the radial's `InitialConditions`
(`setRadialSimulationInitialConditions`) on tick T. The chain (`brawlerRadial::chain`, guard G-04) uses the same
formula, for the reason G-04 gives.

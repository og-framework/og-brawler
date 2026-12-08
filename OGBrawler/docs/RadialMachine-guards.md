<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: startSwing -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
<!-- lint-external-ref: handleDualPress -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
<!-- lint-external-ref: chainQueuedSwing -- RETIRED by og-brawler-feature-separation task A14: one of task A13's four block functions of integrate3, folded into the brawlerRadial hooks; named only in the record of where an entry's statement came from. It must NOT resolve -->
# `RadialMachine.h` — guards

Every prohibition for the radial swing's part of the attack state machine: its eight hooks in `brawlerRadial` and the
helpers they call. Each entry has an **opaque, stable id**; in the header a single line `// ⛔G-nn` sits exactly where
the wrong edit would be typed.

**If this file and `RadialMachine.h` disagree, the header is authoritative and this file is stale.** Fix this file; do
not soften the header to match it.

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time or run-time check, moves to
[§R, Retired ids](#r-retired-ids) and its number is spent forever.

⛔ **Nothing in this file is a rationale.** What the header holds and why is in `RadialMachine-rationale.md`.

**Provenance.** og-brawler-feature-separation task A13 (2026-12-07) moved the radial's machine code into this header
verbatim, with its tags; task A14 (2026-12-08) gave it its hooks and re-homed the tags' entries here verbatim, each after an
R0 check (the note at the end of each entry): G-01 was `DAttackMachineSimulation-guards.md` G-03, G-02 was G-05, G-03
was G-06, G-04 was G-07, G-05 was G-10; G-06 is G-09's first half, split off by A14. Quoted fence text keeps the
provenance of the doc it came from: `<!-- header lines A-B -->` are the machine header's pre-conversion lines.

**Not here, because a check holds them:** the follow-up table (`followUpSequenceFor`, two `static_assert`s), the
near-pole fallback axis's bits (`static_assert` after `aimFallbackAxis`), and `brawlerRadial::kOtherAttackStarted`
being a sentinel outside the radial's own ids (`static_assert` in `RadialAttackIds.h`).

---

## G-01 — `glm::abs`, never unqualified `abs`, in the near-pole test

**Tag site:** `RadialMachine.h`, `setRadialSimulationInitialConditions`, on
`const bool aimEqualsForward = glm::abs(glm::abs(aimDot) - 1.f) < 0.0001f;`.

<!-- header lines 235-244 -->
```cpp
// [movement-sim task 32] glm::abs, NOT unqualified abs -- byte-identical to the
// guard site task 29 fixed in DAttackGuardSimulation.h, and fixed for the same
// reason. Under C's `::abs(int)`, which may be the only overload visible at this
// header's point of definition on the Godot/Jolt toolchains, the expression
// collapses to `|aimDot| == 1` EXACTLY: the near-pole epsilon band disappears and
// the normalize(cross(...)) below is handed a near-zero vector.
// Task 32 measured that this was ALREADY binding the float overload on this
// toolchain (MSVC 14.38): PORTABILITY HARDENING, not a behaviour fix. Pinned by
// DAttackAbsQualificationTest.cpp
// "DAttackAbs.MachineNearPoleAimTakesTheEpsilonBandBranch" (axis.z +1 vs -1).
```

**The prohibition.** Do not replace either `glm::abs` with an unqualified `abs`.

**What breaks if the edit is made.** On a toolchain where C's `::abs(int)` is the overload that binds,
the expression collapses to `|aimDot| == 1` exactly, the 1e-4 near-pole band disappears, and
`normalize(cross(defaultForward, aimDirection))` is handed a near-zero vector. On this toolchain the
edit compiles (task 18 compiled it: clean), and the quote records that MSVC 14.38 already binds the
float overload, so no build or test here fails on it. That is why a person has to read it.

**R0 (verified 2026-09-23).** The guard sub-simulation's copy
(`DAttackGuardSimulation.h`, `aimEqualsForward`) is byte-identical. The test exists:
`DAttackAbs.MachineNearPoleAimTakesTheEpsilonBandBranch` drives `integrate3` (the legacy `integrate`
until og-brawler-feature-separation task A1 deleted it; the angle and axis the rig reads are bit-identical
across the switch), which calls the same `setRadialSimulationInitialConditions`, and it expects the axis's `simFrame::turnComponent` -1 under the
float overload and +1 under the int one (+1 and -1 before og-sim-metres-yup task 26 negated `turnComponent`;
the axis itself did not change, and a `static_assert` after `aimFallbackAxis` pins its bits).

**Placement.** A substitution on the tagged statement.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-03. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
The tag site (`aimEqualsForward` in `setRadialSimulationInitialConditions`, which stayed in namespace
`dAttackMachineSimulation`) is as written; the guard sub-simulation's copy (`DAttackGuardSimulation.h`) is still
byte-identical; the named case still drives `integrate3`, which reaches the function through
`brawlerRadial::start`. No sentence needed a correction.

---

## G-02 — One forward/side decision, shared with the indicator: `dAttackDirection::classify`

**Tag site:** `RadialMachine.h`, `brawlerRadial::start` (called from `integrate3`'s `Idle` case), on
`state.m_activeAttackSequence = dAttackDirection::classify(`.

<!-- header lines 697-700 -->
```cpp
// ⛔ ONE DEFINITION, SHARED WITH THE INDICATOR. The forward/side decision
// lives in dAttackDirection::classify so the drawn indicator and the attack
// that fires cannot disagree. This path is AUTHORITATIVE; the classifier
// knows nothing about rendering.
```

**The prohibition.** Do not replace the `classify` call with a local forward/side decision, and do
not give the drawn indicator a decision of its own.

**What breaks if the edit is made.** The attack indicator (`DAttackVisualizationUtils.h`, which calls
the same `dAttackDirection::classify`) and the attack that fires can disagree: the player is shown one
swing and gets another.

**R0 (verified 2026-09-23).** The two production callers are this statement and
`DAttackVisualizationUtils.h`. The only other caller is the classifier's own test file.

⚠ **R0 (2026-10-03, og-attackstatetransition-cleanup task 2).** There are now three production callers:
this statement, `dAttackMachineSimulation::followUpPressSequence` in this header (which side a press
during a swing asks for, guard **G-06** of this file), and `DAttackVisualizationUtils.h`. The same prohibition
holds at the second site, and G-06 carries it there, because one tag stands on one statement. Test
files that call `classify` today: `DAttackDirectionClassifierTest.cpp`,
`IntegrateThreeAttackSelectionTest.cpp` and `AttackStateTransitionTest.cpp`, not the classifier's own
test file alone.

**Placement.** A substitution on the tagged statement.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-05. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
Corrected in place: the tag site's function (`startSwing`, og-brawler-feature-separation task A13, is now the
body of `brawlerRadial::start`) and the guard that carries the prohibition at `followUpPressSequence` (G-09 of
the machine's guards doc until A14; that statement's half of G-09 is G-06 here). ⚠ **R0 (2026-12-08, A14).** The
2026-10-03 count above is short. The production callers of `dAttackDirection::classify` today are five: the tagged
statement and `followUpPressSequence` (both in `RadialMachine.h`), `DAttackVisualizationUtils.h`,
`DAttackAimVisualization.h` and `DAttackBlockPredictionVisualization.h` (grep, non-comment lines). Test files that
call it: `DAttackDirectionClassifierTest.cpp`, `AttackStateTransitionTest.cpp`, `GroundAlignedVisualizationTest.cpp`,
`MachineDifferentialTest.cpp`, `StartPrecedenceTest.cpp`, and the frozen copies in `LegacyMachineOracle.h` and
`GoldenTraceReferenceScene.h`. `IntegrateThreeAttackSelectionTest.cpp` no longer calls it.

---

## G-03 — The dual-tap branch writes no end tick

**Tag site:** `RadialMachine.h`, `brawlerRadial::whileAttacking` (called from `integrate3`'s `Attacking` case), the
`attackState.attackTimer < 0.1` branch of the dual-press test. It is an **absence tag**: the line under
it is blank, and that is where the forbidden write would go.

<!-- header lines 752-764 -->
```cpp
// [movement-sim task 84] NO END TICK IS WRITTEN HERE, AND THAT IS DELIBERATE.
// This branch re-enters setRadialSimulationInitialConditions on EVERY tick the
// buttons stay down inside the 0.1 s window. When the active sequence is already 4
// the radial's edge predicate (`currenSequenceId != activeAttackSequence`) is
// FALSE, so the swing is NOT restarted -- the log line says "restart" and the
// weapon does not move. That no-op is pre-existing and is filed as its own Backlog
// item; it is not fixed here. Writing `tick + swingTickCount(...) + 1` on this
// branch would push the predicted end LATER on every one of those held ticks while
// the radial ended on its original schedule: an attack that never ends and a slide
// that never stops. Pinned by
// DAttack.Integrate3.DualTapRestartLeavesTheEndTickAlone.
// If that Backlog item is ever fixed so the branch DOES restart the radial, this
// non-write becomes wrong and must be revisited in the same change.
```

**The prohibition.** Do not add a `State::m_attackEndTick` write to this branch, while the branch
re-runs every tick that both buttons stay down inside the first 0.1 s of a swing.

**What breaks if the edit is made.** For a swing that is already sequence 4, every held tick pushes the
predicted end later, while the radial keeps its original schedule: an attack that never ends and a
slide that never stops. `DAttack.Integrate3.DualTapRestartLeavesTheEndTickAlone` pins it for that
path.

**R0 (verified 2026-09-23 by reading the code; not run).** The quote is true for the path it
describes: when the active sequence is **already 4**, the radial's edge predicate
(`currenSequenceId != activeAttackSequence`) is false and nothing restarts. ⚠ **It is not the only
path into this branch.** `dAttackDirection::classify` decides the `Idle` entry from the stick alone,
so both buttons pressed with the stick sideways, or a second button inside 0.1 s of a side swing,
enters `Attacking` as sequence 0 or 1. On the next tick this branch sets 4, the edge predicate is
**true**, and the radial **does** restart as sequence 4, while `m_attackEndTick` still holds the side
swing's prediction. On that path the missing write is wrong on the first branch tick, and still
correct on every later one. The pin drives a neutral stick only (sequence 4 from `Idle`), so it does
not cover that path. The owner is brawler-movement-simulation Backlog task 85; see
`DAttackMachineSimulation-rationale.md` §8.4.

**Placement.** Clause D: the forbidden addition is typed directly under the tag.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-06. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
Corrected in place: the tag site's function (`handleDualPress`, A13, is now the first half of
`brawlerRadial::whileAttacking`) and the §8.4 reference, which names the machine's rationale where it
stays. The branch, its blank line and the named case are as written.

---

## G-04 — The chain MUST rewrite the end tick

**Tag site:** `RadialMachine.h`, `brawlerRadial::chain` (`integrate3`'s `Attacking` case, the queued-chain branch),
on `state.m_attackEndTick = currentTick + swingTickCount(`.

<!-- header lines 808-812 -->
```cpp
// [movement-sim task 84] WRITE SITE 3 of 3, and the formula is site 1's. The radial
// is Invalid on this tick -- that is the gate this block sits behind -- so assigning
// a new activeAttackSequence really does re-edge it, and the new swing has its own
// duration. The end tick MUST be rewritten here: leaving the previous swing's value
// would stop the slide at a tick that has already passed.
```

**The prohibition.** Do not delete this write. The chained swing has its own duration, and the value
left over from the previous swing is a tick that has already passed.

**What breaks if the edit is made.** The movement sub-simulation reads a past end tick, clamps the
remaining count to one, and stops the slide for the whole chained swing.
`DAttack.Integrate3.ChainedSequenceRewritesTheEndTick` and the chained routes of
`DAttack.Integrate3.AttackEndTickMatchesTheFirstIdleTick` catch it at run time.

**R0 (verified 2026-09-23).** The block sits behind
`attackState.currenSequenceId == InvalidAttackSequenceId`, so the radial is idle on this tick and the
new active sequence does re-edge it. The formula is the `Idle` swing entry's, derived in
`RadialMachine-rationale.md` §2 (∴D-01).

**Placement.** A deletion of the tagged statement.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-07. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
Corrected in place: the tag site's function (`chainQueuedSwing`, A13, is now the body of `brawlerRadial::chain`)
and the derivation's address (the machine rationale's §8.2 moved here as §2 of `RadialMachine-rationale.md`).
The gate the R0 names is the core's now: `integrate3` calls `brawlerRadial::chain` only when
`brawlerRadial::isBusy(attackState)` is false, which is `currenSequenceId == InvalidAttackSequenceId`, and the
projectile is not busy. Both named cases exist and pass; A14's poison of the chain's initial-conditions call
(not this statement) failed `ChainedSequenceRewritesTheEndTick` among others.

---

## G-05 — The dual press acts on a real swing only, never under the projectile sentinel

**Tag site:** `RadialMachine.h`, `brawlerRadial::whileAttacking` (called from `integrate3`'s `Attacking` case), on
`if (ownsAttackId(state.m_activeAttackSequence) && playerInput.attackLeft && playerInput.attackRight)`.

Added by og-attackstatetransition-cleanup task 2 (2026-10-03). It replaces no comment.

**The prohibition.** Do not delete `ownsAttackId(state.m_activeAttackSequence)` from the
tagged condition (it was `isRealAttackSequence(state.m_activeAttackSequence)` until og-brawler-feature-separation task A14).

**What breaks if the edit is made.** Under `kHadoukenSequenceSentinel` the radial's `attackTimer` is 0
(the sentinel path returns before advancing it), so a dual press takes the `attackTimer < 0.1` restart
branch. That overwrites the sentinel with 4, the commitment test then reads false, and the exit below
runs on the same tick: the machine goes `Idle` in the middle of the commitment, and the held buttons
start sequence 4 on the next tick. With the stick back as well, `Idle` fires again on that next tick,
so holding both buttons and back fires a projectile **every second tick** and fills the pool.
`DAttack.AttackTransitions.DualPressCannotHijackProjectile` was seen failing both ways on the code
before this guard: `Idle` on the press tick and sequence 4 from the next; shots on ticks 1, 3, 5, …
with 35 `[Projectile.poolFull]` lines.

**A second path the same token closes.** The swing's guard-block recoil, earlier in the same case,
clears the active sequence, so on a guard-block tick the condition is false too. Without the token, a
dual press on that tick reaches a character that is already in `GuardFlinch`: inside the first 0.1 s
it sets the active sequence to 4 and hands it to the radial; past 0.3 s it queues 4, the queue
survives the recoil and `Idle`, and the next swing chains into 4 instead of its follow-up.
`DAttack.AttackTransitions.DualPressOnAGuardBlockTickQueuesNothing` pins both.

**R0 (measured 2026-10-03).** Both paths were run with this token deleted (a poison build of the
header; restored byte-identical, md5 checked). `DualPressCannotHijackProjectile` failed in both
sections and `DualPressOnAGuardBlockTickQueuesNothing` failed on both rows: active 4 on the
block tick inside the window; queued 4 on the block tick past 0.3 s, still queued after the recoil,
and the next swings `{ 0, 4, 0, 2, … }`. Nothing else in `[AttackTransitions]` failed. Guard **G-03**
(no end-tick write on the restart branch) is unchanged and still holds for every real swing.

**Placement.** A deletion of a token from the tagged condition.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-10. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
Corrected in place: the tag site (`handleDualPress`, A13, is now the first half of `brawlerRadial::whileAttacking`),
the token, and the id of the dual-tap guard. The token is `ownsAttackId` (`brawlerRadial::kAttackIds`, ids 0 to 4)
since A14; on every value `State::m_activeAttackSequence` takes (0 to 4 and the two sentinels) it is
`isRealAttackSequence`, so both paths read as before. "The exit below" is the core's exit in `integrate3`, which
runs after this hook on the same tick: on the sentinel overwritten by 4 the projectile is not busy
(`brawlerProjectile::isBusy` reads its own id) and the radial is idle, so it still exits to `Idle`.

---

## G-06 — A follow-up press's side is the classifier's, never the button's

**Tag site:** `RadialMachine.h`, `dAttackMachineSimulation::followUpPressSequence`, on its `return` statement (five
lines: the `pressClaimedByAnotherAttack` test and the `dAttackDirection::classify` call are both on it).

Split by og-brawler-feature-separation task A14 (2026-12-08) out of `DAttackMachineSimulation-guards.md` G-09, which stood on this statement
until A14 and forbade two edits on it. A14 moved the projectile-input test to the core (`integrate3` computes
`pressClaimedByAnotherAttack` once and passes it in), so that half of G-09 stands on the core's line now. This half, the
classifier's answer, stayed on this statement and needs its own id. The text below is G-09's edit 1, verbatim.

**The prohibition.**
1. Replacing the `dAttackDirection::classify` call with a side taken from the button
   (`attackLeft` / `attackRight`) or from any decision made here.

**What breaks if the edit is made.**
1. The side of a swing comes from `classify` (the `Idle` entry, guard **G-05**). A follow-up keyed on
   the button chains only when the button happens to match the side: with the old rule a left swing
   chained only on attack 2 and a right swing only on attack 1, which is the PIE report this task
   fixed (rationale §14.1). A decision of its own can also disagree with
   the indicator, as G-05 says.

`DAttack.AttackTransitions.LeftSwingFollowUpWithAttack1` and `RightSwingFollowUpWithAttack2` fail on
edit 1 (both were seen failing on the button-keyed rule). `FollowUpPressIsTheClassifiedSideWithoutProjectileIntent`
pins the function directly, for every whole degree around a tilted aim.

**R0 (2026-12-08, A14).** In the quote, "guard **G-05**" is the machine's id; it is G-02 of this file, and "rationale
§14.1" is `DAttackMachineSimulation-rationale.md` §14.1, which stays there. "This task" is
og-attackstatetransition-cleanup task 2. The three named cases exist; `FollowUpPressIsTheClassifiedSideWithoutProjectileIntent`
now passes `wantsProjectile(<the same view>)` as the claim, so its expected values are unchanged.

**Placement.** A substitution of a token on the tagged statement.

---

## §R — Retired ids

⛔ **Spent forever.** No id has retired from this file yet.

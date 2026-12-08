<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: wasProjectileBlockedThisTick -- RETIRED by og-attackstatetransition-cleanup task 4: the inbound-slice flag that drove the projectile-block recoil (guard G-04 of DAttackMachineSimulation-guards.md). It must NOT resolve -->
# `DAttackMachineSimulation.h` — guards

Every prohibition the attack state machine's header still needs a person to read. Each entry has an
**opaque, stable id**; in the header a single line `// ⛔G-nn` sits exactly where the wrong edit would
be typed.

**If this file and `DAttackMachineSimulation.h` disagree, the header is authoritative and this file is
stale.** Fix this file; do not soften the header to match it.

⚠ **Not to be confused with `DAttackMachineSimulationRuntimeTweakables-guards.md`**, which belongs to a
different header and has its own `G-01…`. The id space is per document: a tag carries the path of the
document it resolves against. Never cite a bare `G-nn` without naming this file.

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time or run-time check,
moves to [§R, Retired ids](#r-retired-ids) and its number is spent forever.

⛔ **Nothing in this file is a rationale.** The derivations, the provenance and the facts that forbid no
particular edit live in `DAttackMachineSimulation-rationale.md`.

**Re-homed by og-brawler-feature-separation task A14 (2026-12-08):** G-03, G-05, G-06, G-07 and G-10 to `RadialMachine-guards.md`
(G-01 to G-05), and G-08 to `ProjectileMachine-guards.md` (G-01), with the statements they stand on
([§R](#r-retired-ids)). G-09's first half went with its statement too (`RadialMachine-guards.md` G-06).
This header is the core since A14: what it still guards is the input to the machine's own tick
accounting (G-02, in `DAttackMachineTypes.h`), the claim one feature's press puts on the other's (G-09)
and the order the features are asked to start in (G-11).

**Provenance.** Converted by og-netcode-v2-field-defects task 18 (2026-09-23). The pre-conversion file
is og-brawler `b572456` plus task 9's four uncommitted hunks (907 lines, 210 comment lines). Every
entry opens with the comment it replaces, **verbatim**, marked `<!-- header lines A-B -->` with the
pre-conversion line numbers; "above" and "below" inside a quote describe that file.

**How each entry was placed.** Each forbidden edit was scored by where it is typed relative to the tag
(substitution, addition or deletion on the tagged statement; an absence tag; a reorder; typed
elsewhere). Only edits typed on the tagged statement got a tag. Ordering constraints got none: a tag
moves with its own line, so it is not in view when the other line of the pair is moved. Those, and
the prohibitions the compiler already holds, are listed in [§C, the census](#c-census--every-prohibition-the-pre-conversion-header-stated).

---

## G-02 — `swingTickCount` repeats the radial's float additions; never `ceil(duration / dt)`, never `k * dt`

**Tag site:** `DAttackMachineTypes.h`, `dAttackMachineSimulation::swingTickCount`, on
`t = t + dt;` inside the loop.

<!-- header lines 149-159 -->
```cpp
// This is a LOOP, and it is a loop deliberately: `ceil(duration / dt)` is NOT this number.
// DAttackRadialSimulation::integrate ends a swing on the float predicate
// `state.attackTimer < activeAttackSequence.getDuration()` with `attackTimer` accumulated as
// `attackTimer = attackTimer + deltaSeconds` from `0.f`. Repeated float addition is not
// multiplication: the shipped side swings run 0.7 s and 42 * (1/60) is 0.7 in real arithmetic but
// lands BELOW 0.7f in float, so the radial takes 43 steps where the division says 42. Nothing a
// reader can inspect tells them which side a given (duration, dt) pair falls on, and the helper
// must not guess -- so it performs THE SAME float operations in THE SAME order as the radial and
// returns the count the radial itself will reach. The agreement is pinned by
// DAttack.Integrate3.AttackEndTickMatchesTheFirstIdleTick, which drives the whole
// SimulatableBrawler for every authored sequence and the Hadouken.
```

**The prohibition.** Two edits are forbidden. (1) Replacing the loop with a division such as
`ceil(duration / dt)`. (2) Replacing the repeated addition with a multiplication (`t = k * dt`, or
counting by division). The helper must perform the same float additions, in the same order, from the
same `0.f`, with the same `<` predicate as `dAttackRadialSimulation::integrate`, whose swing ends when
`state.attackTimer < activeAttackSequence.getDuration()` first fails.

**What breaks if the edit is made.** The predicted end tick (`State::m_attackEndTick`) disagrees with
the tick the machine really returns to `Idle` on, for any duration where the two computations land on
different sides. The movement sub-simulation's attack slide then stops a tick early or late.
`DAttack.Integrate3.AttackEndTickMatchesTheFirstIdleTick` catches it at run time, for every authored
sequence and the Hadouken.

**R0 (verified 2026-09-23, measured on MSVC 14.38 with `/fp:fast /O2`).** The quote's conclusion is
true and its stated cause is not. Sequences 0 and 1 have `getDuration()` = `0.6f + 0.1f` =
`0.70000005f` (bits `3f333334`), because the constructor appends the zero-velocity point. 42 float
additions of `1.f / 60.f` land **exactly on** `0.7f` (bits `3f333333`), not below it. That is one ulp
under the duration, so the loop takes **43** steps, while `ceilf(0.70000005f / (1.f / 60.f))` is
**42**. The Hadouken's `swingTickCount(0.3f, 1.f / 60.f)` is 18 both ways.

⚠ **Why this is not a `static_assert`.** Task 18 tried
`static_assert(swingTickCount(0.6f + 0.1f, 1.f / 60.f) == 43u)` on a `constexpr` helper. It compiled,
and then **so did the poison**, a `ceil`-shaped body: MSVC's constant evaluator gives 43 where the
same division at run time gives 42. A compile-time pin cannot witness run-time float behaviour here.
It was rejected as vacuous. ⚠ That was under `/fp:fast`. Under `/fp:precise`, the mode since
og-input-latency task 20, a one-file probe (MSVC 19.38, 2026-11-18, `/O2` and `/Od`) gives 42 for a
ceil-shaped body in the constant evaluator as at run time, and 43 for the loop in both, so such a pin
would no longer be vacuous. None is written yet.

**Placement.** Both edits are typed on the tagged statement. Replacing the loop deletes it; the
multiplication substitutes it.

---

## G-09 — A follow-up press's side is the classifier's, never the button's, and a projectile input is no press

**Tag site:** `DAttackMachineSimulation.h`, `integrate3`'s `Attacking` case, on
`const bool pressClaimedByAnotherAttack = brawlerProjectile::wantsStart(playerInput);` (since og-brawler-feature-separation task A14;
until then `RadialMachine.h`, `dAttackMachineSimulation::followUpPressSequence`, on its `return` statement).

Added by og-attackstatetransition-cleanup task 2 (2026-10-03). It replaces no comment. It replaces
the button-keyed follow-up test that stood in `integrate3`'s `Attacking` case (`attackLeft` with an
active 0 or 2 queued 2, `attackRight` with an active 1 or 3 queued 3).

**The prohibition.** Two edits are forbidden on the tagged statement.
1. Replacing the `dAttackDirection::classify` call with a side taken from the button
   (`attackLeft` / `attackRight`) or from any decision made here.
2. Deleting the `wantsProjectile(playerInput)` test, or narrowing it to one of its two halves.

**What breaks if the edit is made.**
1. The side of a swing comes from `classify` (the `Idle` entry, guard **G-05**). A follow-up keyed on
   the button chains only when the button happens to match the side: with the old rule a left swing
   chained only on attack 2 and a right swing only on attack 1, which is the PIE report this task
   fixed (rationale §14.1). A decision of its own can also disagree with
   the indicator, as G-05 says.
2. Back + attack 2 is the projectile input. The classifier calls a stick between its 10° backpedal
   cone and the matcher's π/8 cone a SIDE, so without the test a projectile input during a left
   swing queues the left follow-up (3), and the projectile the player asked for never comes.

`DAttack.AttackTransitions.LeftSwingFollowUpWithAttack1` and `RightSwingFollowUpWithAttack2` fail on
edit 1 (both were seen failing on the button-keyed rule). `ProjectileInputMidSwingIsNotAFollowUp` fails
on edit 2 (seen failing: the swing chained into 3). `FollowUpPressIsTheClassifiedSideWithoutProjectileIntent`
pins the function directly, for every whole degree around a tilted aim.

**R0 (verified 2026-10-03).** At 15° off dead-back on the side `classify` calls left, `classify`
returns `kLeftSequenceId` and `wantsHeldProjectile` is true (both `REQUIRE`d by the test).
`wantsProjectile` is `triggeredActionId == kHadoukenActionId || wantsHeldProjectile(playerInput)`,
the same test the `Idle` case fires on. Edit 2 was made on a poison build (the test replaced by
`false`; restored byte-identical, md5 checked): `ProjectileInputMidSwingIsNotAFollowUp` and
`FollowUpPressIsTheClassifiedSideWithoutProjectileIntent` failed, and nothing else in
`[AttackTransitions]`.

**Placement.** Edit 1 substitutes a token on the tagged statement, edit 2 deletes or substitutes a
token on it.

⚠ **Since og-brawler-feature-separation task A14 (2026-12-08) this entry holds edit 2 only.** A14 made the follow-up press a
radial question that takes the answer to "does another attack claim this press?" as a parameter
(`followUpPressSequence(playerInput, pressClaimedByAnotherAttack)`), and the core asks it once per
`Attacking` tick, on the tagged line, through the projectile's own hook. Edit 1 stays on
`followUpPressSequence`'s `return` and is `RadialMachine-guards.md` G-06 (split off verbatim); guard **G-05**
named above is `RadialMachine-guards.md` G-02. Edit 2 now reads: do not replace
`brawlerProjectile::wantsStart(playerInput)` on the tagged line with `false`, with one of
`wantsProjectile`'s two halves, or with a radial question. `brawlerProjectile::wantsStart` is
`dAttackMachineSimulation::wantsProjectile`, the same test the `Idle` case asks first (G-11), so the claim
and the start precedence cannot disagree. **R0 (2026-12-08, A14, measured).** A poison build that passed
`false` instead of the claim at the radial's call (`followUpPressSequence(playerInput, false)`; restored
byte-identical) failed `DAttack.AttackTransitions.ProjectileInputMidSwingIsNotAFollowUp`, both machine
differential cases (closed loop first at tick 5453, `machine.m_queuedAttackSequence` 2 where the legacy
machine has none) and the interaction scene's journal and golden trace. Deleting the claim on the tagged
line is the same edit one call earlier.

---

## G-11 — In `Idle` the projectile is asked first: the start precedence

**Tag site:** `DAttackMachineSimulation.h`, `integrate3`'s `Idle` case, on
`if (brawlerProjectile::wantsStart(playerInput))`, the first of the two `wantsStart` tests.

Added by og-brawler-feature-separation task A14 (2026-12-08). It replaces no comment. Until A14 the same order was the `Idle` case's
`wantsProjectile` test ahead of the swing (rationale §6.1, an ordering with no tag, census row 15); A14 made the two
features ask through their own `wantsStart` hooks, and the order of the two tests is now the only place the
precedence is written.

**The prohibition.** Do not ask the radial first: do not substitute `brawlerRadial` for `brawlerProjectile` on the
tagged statement, and do not move the radial's `wantsStart` block above it. Do not drop the `break` that ends the
projectile's block either: the radial must not be asked on a tick the projectile started.

**What breaks if the edit is made.** Back + attack 2 is a projectile input and a radial press at once: `attackRight`
is held, and `dAttackDirection::classify` calls a stick between its 10° backpedal cone and the matcher's π/8 cone a
side swing. Asked first, the radial starts that swing and the projectile the player asked for never comes; the
matcher's trigger tick is lost the same way. The radial's initial conditions then carry a real swing where the
machine would have handed the radial its "other attack started" marker.

**Measured (2026-12-08, poison build, the radial's block first with a `break`; restored byte-identical).**
`DAttack.StartPrecedence.HeldProjectilePressAtIdleLaunchesAndDoesNotSwing` failed (it was seen passing on the code
before A14 and after it), as did 10 `[AttackTransitions]` cases (among them `HeldFromIdleFires`,
`BackConeIsTheMatchersCone` and `HeldBackAndAttack2RefiresProjectile`), `HadoukenCommitmentHoldsAttackingState`, both
machine differential cases (closed loop first at tick 12, the legacy machine's sentinel against a swing 0), and the
projectile and interaction scenes' journals and golden traces: 20 cases.

**Placement.** A substitution on the tagged statement. The reorder is typed elsewhere, but it brings the radial's test
onto this line.

---

## C. Census — every prohibition the pre-conversion header stated

Closed, so nobody reads a missing id as a deletion. "Measured" means task 18 made the forbidden edit
on a shadow copy and compiled it (single translation unit, the `OGBrawlerTests` flags).

| # | prohibition (pre-conversion lines) | disposition | shape |
|---|---|---|---|
| 1 | never include `BrawlerMovementSimulation.h`, directly or transitively (14-17, 559-563) | **compiler-held, measured**: `C2653` in every TU that reaches this header first, `SimulatableBrawler.h` included. Clean only when the movement header is entered first. No entry; rationale §1 | addition, typed in the include list or in another header |
| 2 | `PlayerInput` fields are not `const` (73) | **compiler-held, measured**: `C2678`/`C3892` wherever the input is deserialized (`readFromSyncedBuffer`), as `InputRedundancyBundleCodec.h` and `RelayedInputRingCodec.h` do. Rationale §3. ⚠ Since og-syncedInput-rework task 4 the type is deleted; the deserialized input is `simulatableBrawler::SyncedPlayerInput`, which the same codecs read | substitution |
| 3 | `triggeredActionId` stays last (79-83) | **compiler-held, measured**: `C2440` in `zero()`'s five-argument initializer. ⚠ Since og-syncedInput-rework task 4 that `zero()` is deleted; the wire field order is held by the descriptor-tuple `static_assert` in `BrawlerSyncedPlayerInput.h` | reorder |
| 4 | `kDAttackStateCount` bumped with the enum (59-60) | **converted by task 18**: a `static_assert` plus C4062-as-error around `dAttackStateName`. Every poison fired (add only, add + name, add + bump, a mid-enum insert), and the full edit compiled clean | addition, typed at the enum |
| 5 | write `spawnDir`, NOT velocity (660-661) | **compiler-held, measured**: `C2039`, there is no velocity field | substitution |
| 6 | `inboundHit` is a plain parameter, NOT an `ExternalDeps` entry (19-21, 586-591) | **compiler-held, measured**: `C2338` "UNOWNED EXTERNAL REF" | addition, typed in `Dependencies` |
| 7 | the neutral input is `(0,0,1)`, never `PlayerInput{}` (85-91) | **G-01**, retired by og-syncedInput-rework task 4 (§R); now `static_assert`s in `BrawlerSyncedPlayerInput.h` | substitution |
| 8 | `swingTickCount` is the radial's loop (147-163) | **G-02** (a `static_assert` was tried and rejected as vacuous) | deletion + substitution |
| 9 | `glm::abs`, never unqualified `abs` (235-244) | **G-03** | substitution |
| 10 | projectile-block recoil from any origin state (610-622) | **G-04**, retired by og-attackstatetransition-cleanup task 4 (§R): the transition itself was deleted at the user's ruling | addition |
| 11 | one direction decision, shared with the indicator (697-700) | **G-05** | substitution |
| 12 | the dual-tap branch writes no end tick (752-764) | **G-06** | absence |
| 13 | the chain rewrites the end tick (808-812) | **G-07** | deletion |
| 14 | the inbound-hit veto sits AHEAD of the switch, the Hadouken trigger and the attack inputs (591-596) | **ordering — no tag.** Rationale §7.1 | reorder |
| 15 | the Hadouken trigger sits AHEAD of the button handling (636-640) | **ordering — no tag.** Rationale §6.1 | reorder |
| 16 | the Hadouken commitment gate holds the exit to `Idle` (793-797) | a fact that names no forbidden edit. Rationale §6.3 | — |
| 17 | the sentinel is handed to the radial so it early-returns (668-669) | a fact that names no forbidden edit. Rationale §6.2 | — |
| 18 | `m_attackEndTick` appended last (202-203) | a record of how the field was added, not a live prohibition. Rationale §5 | — |

**By shape:** 7 tagged, all typed on the tagged statement (3 substitution, 1 addition, 1 deletion,
1 deletion + substitution, 1 absence). 2 ordering constraints, untagged. 5 compiler-held (measured).
1 converted by a new assertion. 3 facts with no forbidden edit, in the rationale.
⚠ Since og-syncedInput-rework task 4: 6 tagged; G-01 retired with the type it stood on.
⚠ Since og-attackstatetransition-cleanup task 4: 5 tagged; G-04 retired with the transition it stood on.

**Added after the conversion** (not in the census above, which closes over the pre-conversion
header): **G-08** (og-attackstatetransition-cleanup task 1), two substitutions on one statement.
**G-09** (task 2), a substitution and a deletion on one statement. **G-10** (task 2), a deletion. The
follow-up mapping itself (`followUpSequenceFor`) is held by two `static_assert`s, with no entry. The
near-pole fallback axis `aimFallbackAxis` (og-sim-metres-yup task 26) is held by one `static_assert` on its
bits, with no entry (rationale §16).

⚠ **Since og-brawler-feature-separation task A14 (2026-12-08)** six of these live elsewhere, with their statements: rows 9, 11, 12
and 13 (G-03, G-05, G-06, G-07) and G-10 are `RadialMachine-guards.md` G-01 to G-05, G-08 is
`ProjectileMachine-guards.md` G-01 (§R here). G-09 keeps its id on the core's line, and its classify half
is `RadialMachine-guards.md` G-06. Row 15 (the Hadouken trigger ahead of the button handling) is tagged
since A14, as **G-11**. Left here: G-02, G-09 and G-11. Two `static_assert`s in this header, with no
entry, hold the features' attack ids: the two ranges are disjoint, and the radial's "other attack
started" marker is the projectile's one id (rationale §18).

---

## §R — Retired ids

⛔ **Spent forever.** This number may not appear as a `⛔G-nn` tag again.

---

### G-01 — RETIRED (og-syncedInput-rework task 4): the machine input slice was deleted

**Was:** *The neutral input is `(0,0,1)` aim, NOT `PlayerInput{}`, and its value is a wire value*.
The entry below is the text as task 18 and og-syncedInput-rework task 3 left it.

**Tag site:** `DAttackMachineSimulation.h`, inside `PlayerInput::zero()`, on its `return` statement.

<!-- header lines 85-91 -->
```cpp
// THE NEUTRAL INPUT for this sub-simulation, folded into the composite by
// SimulationComposite::zero() — which is all getZeroPlayerInput() now is.
// [movement-sim task 22] The value is copied VERBATIM from what that function
// handed this type before the fold; it is a wire value, not something to re-derive.
// ⛔ (0,0,1) forwards, NOT PlayerInput{}: a value-initialised (0,0,0) aim would
// reach normalize(), and the difference is also the TAG the input-resolution and
// net-sync anti-vacuity tests discriminate on. Keep zero() != PlayerInput{}.
```

**The prohibition.** Do not make `zero()` return `PlayerInput{}`, and do not change the value it
returns. The value was copied verbatim from what the pre-fold `getZeroPlayerInput()` handed this
slice; it is a wire value, not something to re-derive.

**What breaks if the edit is made.** The neutral input is what the resolution peers substitute for a
tick that has no input, so a changed value changes the bytes every peer fills a gap with. The
anti-vacuity assertions that tell "the game zero" apart from a default-constructed input lose the
field they discriminate on. Until og-syncedInput-rework task 3, the case
DAttack.SimulatableBrawler.ZeroInputIsTheFold pinned both halves at run time: the zero input's bytes
against a captured copy, and this slice's aim `== (0,0,1)`. A `static_assert` was tried and cannot be
written: `glm::vec3` has no `constexpr` constructor in this build (`C2131`, measured by task 18).

⚠ **Since og-syncedInput-rework task 3 (2026-10-03) this paragraph is history.** Task 3 deleted that
case with the six-slice input composite. This slice's `zero()` is no longer on the wire and nothing
calls it: `simulatableBrawler::getZeroPlayerInput()` returns `simulatableBrawler::SyncedPlayerInput::zero()`,
and the resolution tests' `isGameZeroInput` compares against that. The same two halves are now
pinned on that type: `SimulatableBrawler.SyncedPlayerInput.ZeroSerializesToTheCapturedBytes` (its
39 bytes) and `SimulatableBrawler.SyncedPlayerInput.ZeroIsNotValueInitialised` (aim `== (0,0,1)`, and
unequal to the value-initialised input). The prohibition on the wire value is carried by
`BrawlerSyncedPlayerInput-guards.md` G-02. Task 4 retires this id with the slice.

**R0 (verified 2026-09-23).** `SimulationComposite::zero()` folds each slice's `zero()`, and
`simulatableBrawler::getZeroPlayerInput()` is `return PlayerInput::zero();`: true. Two parts of the
quote are not:
* `(0,0,1)` was **+Z, the up axis** in the Z-up frame this was written in (`defaultForward` was `(1,0,0)`). It is
  not "forwards". (Since og-sim-metres-yup task 19 the aim is `simFrame::kUp` = `(0,1,0)`, and the local the fence
  names was `turnAxis`, `simFrame::kTurnAxis`; since og-sim-metres-yup task 26 it is `aimFallbackAxis`,
  `(0, -1, 0)`, pinned by a `static_assert`.)
* For **this** slice, "a value-initialised (0,0,0) aim would reach normalize()" is not what separates
  the two values. Every read of the machine aim projects it onto the ground plane first (the Hadouken trigger,
  `setRadialSimulationInitialConditions` and `dAttackDirection::classify`), and `(0,0,1)` and `(0,0,0)`
  project to the same zero vector. The neutral input also presses no attack button, so it reaches
  none of those reads. The prohibition stands on the other two reasons: the wire value and the test
  tag.

**Placement.** A substitution on the tagged `return`: typed under the tag.

⛔ **Why it retired.** og-syncedInput-rework task 4 (2026-10-03) deleted `class PlayerInput`, its
`zero()`, its `SerializableFields` specialization and its `SimulationInput` assertion from
`DAttackMachineSimulation.h`. The tag stood on the `return` inside `zero()` and went with it. The
machine reads its input through its own `PlayerInputView`, filled from `simulatableBrawler::SyncedPlayerInput`.

⚠ **R0 on the text above (2026-10-03).**
* *"The neutral input also presses no attack button, so it reaches none of those reads"* is
  **FALSE**. The chain branch of `integrate3` starts `m_queuedAttackSequence` when the current
  sequence ends, whatever this tick's buttons are, and calls `setRadialSimulationInitialConditions`,
  which normalizes the aim's XY projection with no length check. A neutral-filled tick at the end
  of a swing with a queued chain therefore reaches that read and normalizes a zero vector. Both
  candidate aims project to the same zero vector there, so the conclusion stands: the choice between
  them changes nothing for that reader, and the prohibition rested on the wire value and the test
  tag. The missing length check is a pre-existing defect, not fixed by this retirement. Found by
  og-syncedInput-rework task 2; re-verified on this tree.
* *"A `static_assert` was tried and cannot be written: `glm::vec3` has no `constexpr` constructor"*
  is not what the compiler does. `glm::vec3(0.f, 0.f, 1.f)` is a constant expression; a
  value-initialised `glm::vec3{}` member read in a constant expression is `C2131`. The successor is
  exactly such an assertion.

**Successor.** The prohibition is a compile-time check now: the `static_assert`s at the foot of
`BrawlerSyncedPlayerInput.h`, whose messages end *"Was guard G-02 of BrawlerSyncedPlayerInput-guards.md."*
(the `(0,0,1)` aim of `simulatableBrawler::SyncedPlayerInput::zero()`) and *"Was guard G-01 of
BrawlerSyncedPlayerInput-guards.md."* (the value-initialised aim differs from it). Those two guards,
which carried this entry's prohibition from task 2 on, were retired into the assertions in the same
change (`BrawlerSyncedPlayerInput-guards.md` §R).

---

### G-03 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `RadialMachine-guards.md` G-01

**Was:** *`glm::abs`, never unqualified `abs`, in the near-pole test*, on `aimEqualsForward` in `setRadialSimulationInitialConditions`.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`RadialMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `RadialMachine-guards.md` G-01, and the tag there now names that doc. ⛔ The number 3 is spent here.

---

### G-04 — RETIRED (og-attackstatetransition-cleanup task 4): the projectile-block recoil was deleted

**Was:** *The projectile-block recoil fires from ANY origin state*. The entry below is the text as
og-attackstatetransition-cleanup task 4 found it.

**Tag site:** `DAttackMachineSimulation.h`, `integrate3`, on
`if (inboundHit.wasProjectileBlockedThisTick && state.m_currentState != DAttackState::GuardFlinch)`.

<!-- header lines 610-622 -->
```cpp
// [hit-resolution T15] Shooter-side GuardFlinch from a blocked projectile.
// The manager routing pass sets wasProjectileBlockedThisTick=true on THIS character
// (the shooter) when any of its projectile slots ended the prior tick with
// endReason=4 (blockedByGuard, per T14). Fires the same recoil the radial swing's
// attacker-side guard-block path produces (wasGuardBlockedThisTick, read in the
// Attacking case below; it was the radial State's hasHitGuard until
// og-netcode-v2-field-defects task 9). Unlike the guard-block path, this one intentionally fires from any origin state — including
// Idle — because a projectile can be blocked long after the shooter's Hadouken
// commitment window has expired and they've returned to Idle. Same cancellation
// as the HitFlinch veto above: active/queued sequences cleared so the switch below
// lands in the GuardFlinch case with m_timeInCurrentState freshly reset. The
// `!= GuardFlinch` guard prevents re-transition if the character is already
// flinching (rapid successive blocks coalesce to a single flinch window).
```

**The prohibition.** Do not narrow this condition to an origin state, for example by gating it on
`Attacking` the way the swing's guard-block recoil is gated.

**What breaks if the edit is made.** A projectile can be blocked long after its shooter's Hadouken
commitment window has ended and the shooter is back in `Idle`. With an origin gate, that block
produces no recoil at all.

**R0 (verified 2026-09-23).** The signal is set by `brawlerHitRouting::System::postIntegrate`, branch
4, on the prior tick, for any of the shooter's projectile slots that ended that tick with
`endReason == 4` (blocked by guard). ⚠ **Since og-netcode-v2-field-defects task 20** it is set by
`preIntegrate` of the consuming tick, for slots whose `endTick` is the tick integrated last
(task 20 Rework (1)). ⚠ **Since og-netcode-v2-field-defects task 17** no slot `endTick` is matched
at all: `brawlerHitDetection::System`'s projectile pass finds the slot `BlockedByGuard` at its
closed-form position on the step's own tick, routing branch 4 copies that onto this slice in the
same `preIntegrate`, and the machine reads it in that same step's `integrate`, the tick the shot
reaches the guard, while the projectile sub-simulation ends the slot with `endReason` 4. That is
the systems executor's routing system, not "the manager routing pass" the quote names. ⚠ **A same-tick interaction the quote does not state:** the inbound-hit
veto runs first. When `wasHitThisTick` and `wasProjectileBlockedThisTick` are both set on one tick,
the veto moves the machine to `HitFlinch`, and this block then moves it on to `GuardFlinch` (the
`!= GuardFlinch` test passes). The hit's `m_hitReaction` and `m_flinchDuration` stay written. That is
found by reading the code, not by running it; it is recorded in the rationale, §7.3.

**Placement.** An addition to the tagged condition: typed on the tagged statement.

⛔ **Why it retired.** User ruling, 2026-10-03 (og-attackstatetransition-cleanup Backlog task 4):
the shooter must NOT enter `GuardFlinch` when its projectile is blocked. The punish window comes
from a longer lock after every shot instead: `kHadoukenCommitmentSeconds` (0.875 s, 53 ticks at
60 Hz, from task 4; 0.74167 s, 45 ticks, since task 6: `DAttackMachineSimulation-rationale.md` §15). Task 4 deleted the `if` the tag stood on, and
with it the only reader of its input. The input went too: the slice field
`wasProjectileBlockedThisTick` and the routing loop that set it (`brawlerHitRouting::System`, the
branch the routing rationale numbers 4). A block now only ends the slot: the projectile integrate
still writes `endReason` 4 from the detector's `BlockedByGuard` outcome. The melee guard-block
recoil (`wasGuardBlockedThisTick`, read in the `Attacking` case) is unchanged.

⚠ **R0 on the text above (2026-10-04).** The same-tick interaction in its R0 paragraph (a hit and
a block on one tick end in `GuardFlinch` with the hit's reaction stranded) cannot happen any more:
a hit on a block tick now stands, with its own reaction and dwell. Verified by reading the header.

**Successor.** No prohibition: the forbidden edit (narrowing the transition to an origin state) has
no statement left to be typed on. The behaviour is pinned instead:
`DAttack.AttackTransitions.ProjectileBlockDoesNotFlinchShooter` (a block while `Idle`, mid-commitment
and in rapid fire: no `GuardFlinch`, the slot ends with `endReason` 4, the schedule is unchanged) and
`DAttack.AttackTransitions.MeleeGuardBlockRecoilIsUnchanged` (the swing's recoil is still 18 ticks
at both shipped `dt` values). Both were seen against the code before task 4: the first failed there
(`GuardFlinch` on the block tick), the second passed (18).

---

### G-05 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `RadialMachine-guards.md` G-02

**Was:** *One forward/side decision, shared with the indicator: `dAttackDirection::classify`*, on the `Idle` swing entry's `classify` call.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`RadialMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `RadialMachine-guards.md` G-02, and the tag there now names that doc. ⛔ The number 5 is spent here.

---

### G-06 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `RadialMachine-guards.md` G-03

**Was:** *The dual-tap branch writes no end tick*, on the blank line of the dual press's restart branch.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`RadialMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `RadialMachine-guards.md` G-03, and the tag there now names that doc. ⛔ The number 6 is spent here.

---

### G-07 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `RadialMachine-guards.md` G-04

**Was:** *The chain MUST rewrite the end tick*, on the chain's end-tick write.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`RadialMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `RadialMachine-guards.md` G-04, and the tag there now names that doc. ⛔ The number 7 is spent here.

---

### G-08 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `ProjectileMachine-guards.md` G-01

**Was:** *"Holding back" is the matcher's step and the classifier's epsilon, never a local cone or a client tweakable*, on `wantsHeldProjectile`'s `return`.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`ProjectileMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `ProjectileMachine-guards.md` G-01, and the tag there now names that doc. ⛔ The number 8 is spent here.

---

### G-10 — RETIRED (og-brawler-feature-separation task A14, 2026-12-08): moved to `RadialMachine-guards.md` G-05

**Was:** *The dual press acts on a real swing only, never under the projectile sentinel*, on the dual press's condition.

**Why it retired.** Its statement left this header. og-brawler-feature-separation task A13 moved it into
`RadialMachine.h` verbatim, with the tag; task A14 gave that header its own docs pair and moved this entry, verbatim
after an R0 check, to `RadialMachine-guards.md` G-05, and the tag there now names that doc. ⛔ The number 10 is spent here.

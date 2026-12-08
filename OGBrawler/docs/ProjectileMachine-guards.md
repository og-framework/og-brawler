<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `ProjectileMachine.h` — guards

Every prohibition for the projectile's part of the attack state machine: its eight hooks in `brawlerProjectile` and the
helpers they call. Each entry has an **opaque, stable id**; in the header a single line `// ⛔G-nn` sits exactly where
the wrong edit would be typed.

**If this file and `ProjectileMachine.h` disagree, the header is authoritative and this file is stale.** Fix this file;
do not soften the header to match it.

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time or run-time check, moves to
[§R, Retired ids](#r-retired-ids) and its number is spent forever.

⛔ **Nothing in this file is a rationale.** What the header holds and why is in `ProjectileMachine-rationale.md`.

**Provenance.** og-brawler-feature-separation task A13 (2026-12-07) moved the projectile's machine code into this
header verbatim, with its tags; task A14 (2026-12-08) gave it its hooks and re-homed the tag's entry here verbatim after an
R0 check (the note at its end): G-01 was `DAttackMachineSimulation-guards.md` G-08.

**Not here, because a check holds it:** the projectile's id range being disjoint from the radial's
(`static_assert` in `DAttackMachineSimulation.h`).

---

## G-01 — "Holding back" is the matcher's step and the classifier's epsilon, never a local cone or a client tweakable

**Tag site:** `ProjectileMachine.h`, `dAttackMachineSimulation::wantsHeldProjectile`, on its
`return` statement (three lines; both tokens below are on its continuation line).

Added by og-attackstatetransition-cleanup task 1 (2026-10-03). It replaces no comment; there was no
held trigger before it.

**The prohibition.** Two substitutions are forbidden on the tagged statement.
1. Replacing `kBackShortcutStep` with a step, cone or angle typed here, or with another constant such
   as the classifier's `dAttackDirection::kBackpedalConeHalfAngle`.
2. Replacing `dAttackDirection::kMoveMagnitudeEpsilon` with `g_moveStickDeadzone` or any other value
   from `DAttackMachineSimulationRuntimeTweakables.h`.

**What breaks if the edit is made.**
1. "Holding back" gets two definitions. The motion matcher fires the first projectile on the button's
   rising edge with motion 3 of `brawlerAttack::gameMotions()`, whose only step is `kBackShortcutStep`. The machine
   fires every later projectile with its own cone. A stick between the two cones gives a projectile
   on the press and a classified swing on the hold, or the reverse. Changing the cone in
   `ProjectileMotions.h` changes both, which is the point.
2. `g_moveStickDeadzone` is a per-process atomic, set from a console variable
   (`MovementSchemeCVar.cpp`). The server, each client and every resimulation run this function on
   the same wire input; with a tweakable in it, peers with different values decide differently, and
   one fires a projectile where another swings. A simulation reads wire input and static data only.

`DAttack.AttackTransitions.BackConeIsTheMatchersCone` catches a cone change that moves the edge past
15° or 30° off dead-back. A change between those, and edit 2, are caught by no test.

**R0 (verified 2026-10-03).** The client zeroes `moveDirectionWorld` below `g_moveStickDeadzone`
(`UOGBrawlerInputCollectionComponent::buildMoveDirectionWorld`), so a stick under the deadzone reaches
the simulation as the zero vector, and the epsilon only has to reject that zero.
`inputSequence::stickMatchesStep` gates on the length of `moveDirectionWorld`'s ground-plane part. ⚠ The 2D stick
(`PlayerInputView::moveDirection`, the wire's `moveStick`) is **not** zeroed: the client packs the
routed raw stick (`dInput::stickRouting::routeSticks` applies the deadzone only to pick a source in
one scheme, and in that scheme as the lower bound of the back-stick stop zone, which routes a light
back pull to the zero stick). This predicate does not read it.

**Placement.** Both edits are substitutions on the tagged statement.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this entry was
`DAttackMachineSimulation-guards.md` G-08. A13 moved its tagged statement into this header; A14 moved the
entry here verbatim, with only its id and the corrections below changed, after an R0 check of every sentence
against the tree. Section numbers and guard ids the entry names without a file are the machine's docs.
The tag site and both tokens are as written. "The classifier's epsilon" is the constant the classifier reads:
since A14 `dAttackDirection::kMoveMagnitudeEpsilon` is declared in the core `Attack/MoveMagnitude.h`, which the
classifier and this header include, so this header no longer includes the radial's classifier. Motion 3 of
`brawlerAttack::gameMotions()` is `kHadoukenBackShortcut`, whose only step is `kBackShortcutStep`; the client still
zeroes `moveDirectionWorld` under the deadzone (`dInput::stickRouting::moveDirectionWorld`, which the named member
reaches through `brawlerInputCollection::SampleReads`).

---

## §R — Retired ids

⛔ **Spent forever.** No id has retired from this file yet.

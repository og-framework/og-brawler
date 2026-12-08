<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `MovementDirective.h` — guards

Every prohibition for the movement directive and the three machine predicates it is made of. Each entry has an
**opaque, stable id**; in the header a single line `// ⛔G-nn` sits exactly where the wrong edit would be typed.

**If this file and `MovementDirective.h` disagree, the header is authoritative and this file is stale.** Fix this
file; do not soften the header to match it.

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time or run-time check, moves to
[§R, Retired ids](#r-retired-ids) and its number is spent forever.

⛔ **Nothing in this file is a rationale.** What the header holds and why is in `MovementDirective-rationale.md`.

**Provenance.** og-brawler-feature-separation task A19 (2026-12-08) moved the three predicates into this header
verbatim, with their tag, and re-homed the tag's entry here verbatim after an R0 check (the note at the end of the
entry): G-01 was `BrawlerMovementSimulation-guards.md` G-22. Quoted fence text keeps the provenance of the doc it
came from.

**Not here, because a test holds it:** the directive's four fields against the old expressions, written out, on
every machine state, both reaction kinds and both `rooted` values (`MovementDirective.EveryRowIsTheOldPredicates`).

---

## G-01 — `m_hitReaction` is meaningless outside `HitFlinch`

**Tag site:** `MovementDirective.h`, immediately above
`inline bool machineFreezesMovement(const dAttackMachineSimulation::State& machineState)` — the
FIRST of the two sibling predicates that read the byte. **One tag, one entry, two sites**: the
prohibition is the same sentence at both, and splitting it would have put two ids on one idea.
The second site is `machineLaunchesMovement`, directly below.

**Added by:** task 27, 2026-09-12. Not part of task 68’s conversion census.

> ⛔ **NEVER TEST `m_hitReaction` WITHOUT TESTING `m_currentState == DAttackState::HitFlinch`
> IN THE SAME EXPRESSION.** The byte is written ONLY by the hit veto, on entry, and it is never
> cleared on exit — outside `HitFlinch` it is the STALE kind of the last hit this character
> took, and it is read by nothing.

**What breaks if it moves.** `HitReactionKind::Stun` is 0, so a character that has never been hit
reads `Stun` and a `machineFreezesMovement` shortened to `m_hitReaction == Stun` would freeze
**every idle character in the game** — a total-failure mode that no slope, wall or replay case
would be needed to notice. The other direction is the quiet one: a character that took a knockback
an hour ago still reads `Knockback`, so a `committed` test shortened the same way would suspend the
movement model and hold whatever velocity the body had, permanently. ⭐ The pair is written as
two whole predicates, each spelling the state test out again, rather than as one shared boolean
local: a local can be read without the test that produced it, and a predicate cannot.

⚠ **It does not convert to a `static_assert`.** The claim is about what a runtime byte MEANS in
a state the compiler cannot see. What the compiler does pin, in `OGBrawler/Attack/HitReaction.h`, is the
half that is expressible: `Stun == 0`, so a default-constructed `State` — which is exactly what
`injectCorrectionState` reads a correction into — reads as the pre-task-27 behaviour.

✅ **Re-verified 2026-09-12:** the only writer of `m_hitReaction` is the inbound-hit veto in
`dAttackMachineSimulation::integrate3`; the only readers are the two predicates this tag sits on.

**Re-homed (og-brawler-feature-separation task A19, 2026-12-08).** Until A19 this entry was
`BrawlerMovementSimulation-guards.md` G-22. A19 moved the three predicates (`machineFreezesMovement`,
`machineLaunchesMovement`, `machineLocksMovement`) verbatim into this header, with their names, their namespace
`brawlerMovementSimulation` and this tag, and moved the entry here verbatim, with only its id and its Tag site's file
changed, after an R0 check of every sentence against the tree:

* The two sites are as written: the tag stands above `machineFreezesMovement`, and `machineLaunchesMovement` is
  directly below it. `machineLocksMovement` does not read the byte and carries no tag.
* `HitReactionKind::Stun` is 0 and `OGBrawler/Attack/HitReaction.h` pins it with a `static_assert`, as written. The
  assertion's message says `injectCorrectionState` default-constructs the `State` before reading into it; that is
  taken from the message and was not re-traced here.
* "A `committed` test": movement's `integrate` still has its local `committed`; since A19 it is the directive's
  `launched` field, which is `machineLaunchesMovement` of the same state (`MovementDirective-rationale.md`).
* Re-verified 2026-12-08: the one product writer of `m_hitReaction` is the inbound-hit branch of
  `dAttackMachineSimulation::integrate3` (`DAttackMachineSimulation.h`), which sets it on entry to `HitFlinch`;
  nothing clears it. The product readers that interpret it are the two predicates this tag sits on. The wire
  descriptor `SIM_MEMBER(S, m_hitReaction)` in the same header copies the byte without interpreting it, as it did in
  2026-09.


---

## §R — Retired ids

None yet.

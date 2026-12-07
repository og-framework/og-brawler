<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `HoldGuard.h` — guards

Every prohibition for the hold guard's two block predicates. Each entry has an **opaque, stable id**; in the header a
single line `// ⛔G-nn` sits exactly where the wrong edit would be typed.

**If this file and `HoldGuard.h` disagree, the header is authoritative and this file is stale.** Fix this file; do not
soften the header to match it.

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time or run-time check, moves to
[§R, Retired ids](#r-retired-ids) and its number is spent forever.

⛔ **Nothing in this file is a rationale.** What the header holds and why is in `HoldGuard-rationale.md`.

**Provenance.** og-brawler-feature-separation task A4 (2026-12-07) moved the two predicates into this header verbatim,
with their tags; task A5 (2026-12-07) re-homed the tags' entries here verbatim, each after an R0 check (the note at
the end of each entry): G-01 was `DAttackRadialSimulation-guards.md` G-03, G-02 was
`BrawlerProjectileHitDetection-guards.md` G-12. Quoted fence text keeps the provenance of the doc it came from.

**Not here, because a test holds them:** the arcs' and the ring's bits (`GuardSeam.ArcAndRingBitsArePinned`), and
the `<` and `<=` of each arc (`GuardSeam.EachLaneAtTheMiddleArcBoundary`, `GuardSeam.EachLaneAtTheOuterArcBoundary`,
`GuardSeam.TheMissileAtBothArcBoundaries`).

---

## G-01 — `wouldGuardBlock`'s outer gate stays POSITIVE (`td < outerShieldAngle`)

**Tag site:** `HoldGuard.h`, on `if (td < outerShieldAngle)` in `wouldGuardBlock`.

**The fence, verbatim** <!-- pristine lines 373-374 -->:
```
// preserved verbatim), and the POSITIVE `td < outerShieldAngle` gate (NOT a negated
// early-return) preserves the sim's "NaN falls through to attack-lands" semantics.
```

**The prohibition.** Do not rewrite the gate as an early return such as
`if (td >= outerShieldAngle) return false;`.

**Why, re-derived at task 19.** `td = std::acos(dot(...))`. If rounding pushes the dot of two unit
vectors past 1, `td` is NaN while `normalizedCollisionDirection` is still finite. With the
positive gate, `NaN < x` is false, the function returns `false`, and the attack lands. With the
negated early return, `NaN >= x` is also false. Control then falls into the inner test,
`td < shieldAngle` is false, and the `else` arm reads `side`, on the flat branch
`simFrame::turnComponent(guardAxis)` (the
component along the turn axis, `y` in the shipped frame since og-sim-metres-yup task 26) of a finite, near-zero `glm::cross`. That component can have
either sign, so the swing can be reported as **blocked** on NaN.
(A NaN from `normalize` of a zero vector propagates into `guardAxis` and `side` and returns `false` under
both forms. Only the rounding NaN separates them.)

**One branch since og-ground-aligned-attacks task 14b.** From task 7 the predicate computed `td` and
`side` in one of two branches, flat or the guard's plane, and then ran one shared decision block, so this
gate had a single site for both. Task 14b retired the flat branch (`DAttackRadialSimulation-rationale.md`
§7), and with it the unclamped `std::acos` the paragraph above derives from. The remaining computation
clamps the dot to [−1, 1] before its `acos` and returns `false` on a zero projected direction before the
gate. Since og-input-latency task 22 that `acos` is `simTrig::acos`, which clamps its input itself. So for finite, non-degenerate inputs the rounding NaN above no longer reaches the gate [derived from
the clamp]. The gate stays positive, so the fall-through holds again if an unclamped `td` comes back. Keep
the one decision block: a second copy of it is a second site this tag does not cover.

**What breaks if the edit is made.** Since task 14b, nothing observable for finite inputs: the clamp
alone keeps `td` finite. The edit removes the second of two defences. If the clamp is then dropped too,
near-collinear guard contacts become blocks where the shipped predicate lets them through. The detector and
the block-prediction visualization both change, and no test pins this case.

**Score (§9.1): substitution on the tagged statement → `yes`.**


**Re-homed (og-brawler-feature-separation task A5, 2026-12-07).** Until A5 this entry was
`DAttackRadialSimulation-guards.md` G-03. A4 moved its tagged statement into this header verbatim; A5 moved the entry here verbatim, with
only its id changed, after an R0 check of every sentence against the tree: the tag site (`if (td < outerShieldAngle)`, the
positive gate, the clamp to [−1, 1] and `simTrig::acos` ahead of it) is as the entry describes; the task-19 and task-14b
paragraphs are history and still read true; the predicate's two callers (the detector and the block-prediction
visualization) reach it through `brawlerGuard::respond` since A5, so "both change" still holds; no test pins the
NaN case (the outer-boundary cases of `GuardSeam.EachLaneAtTheOuterArcBoundary` use a finite `td` exactly at the
arc, where the two forms agree). Its "pristine lines" are `DAttackRadialSimulation.h` as task 19 converted it
(that file's guards doc, "Provenance").


---

## G-02 — A zero projection is NOT blocked: keep the explicit return

**Tag site:** `HoldGuard.h`, in `projectileGuardBlocks`, on
`if (glm::dot(incoming, incoming) <= 0.f)` (`return false;`) after the projection.

**The prohibition.** ⛔ Do not delete this return on the ground that the angle test says "not
blocked" for a degenerate shot anyway. A shot along the guard's up projects to the zero vector, and
`glm::normalize` of it is not a direction; what the clamp, `simTrig::acos` and the comparison then make of
it is the compiler's floating-point model, not a rule.

**What breaks if the edit is made.** Measured by poison (task 20b, the return deleted):
`GroundAlignedProjectileBlock.AShotAlongAFlatGuardsUpIsAHitNotANaN` goes RED. Its
`projectileGuardBlocks(guard, ±guardUp, pi)` returns `true` for both signs (`CHECK_FALSE( predicate )`
fails, `predicateAtHalfAnglePi=1`): the degenerate shot came out blocked. With the shipped half angle
(0.25 rad) the same shot still came out a hit in that build, so the outcome rested on the compiler.
Since task 20b every guard runs the projection, so a vertical shot onto a flat guard reaches this
return; before it only a tilted guard could, and task 8 measured the deletion inert there.


**Re-homed (og-brawler-feature-separation task A5, 2026-12-07).** Until A5 this entry was
`BrawlerProjectileHitDetection-guards.md` G-12. A4 moved its tagged statement into this header verbatim; A5 moved the entry here verbatim, with
only its id changed, after an R0 check of every sentence against the tree: the tag site is as written; the named case
still calls the predicate with a half angle of pi (`brawlerGuard::hold::projectileGuardBlocks`), and A4's poison of
this statement (`<=` to `<`) turned that case RED (A4's notes, arm 1); the shipped half angle is still 0.25 rad,
now `brawlerGuard::arcsOf().middle`.


---

## §R — Retired ids

None yet.

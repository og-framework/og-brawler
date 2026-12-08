<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: brawlerMovement::kInputFlagHoldGuard -- a RETIRED token -- og-brawler-feature-separation task A19 deleted this re-export from this header; the prose records its history -->
# `MovementQueries.h` — rationale

Source: `OGBrawler/Movement/MovementQueries.h`. This file has no guards document: nothing in the header carries a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A6 (2026-12-07), the movement queries. The design is that initiative's
roles addendum, §R4.2, in its workspace outside this repository.

## 1. What it is

The attack code, the hit systems, the guard seam and the composite read the movement through these names, in namespace
`brawlerMovement`, and do not name `brawlerMovementSimulation`. Each query is one line over the read its caller made
before A6, the same expression, so every caller gets the bits it got before (§2).

| name | replaces | caller |
|---|---|---|
| `brawlerMovement::positionOf(brawler)` | `brawler.getAllState().getState().get<brawlerMovementSimulation::State>().bodyState.position`, twice in `brawlerRadial::directionAwayFromAttacker` | routing's away-from-attacker fallback (`BrawlerHitRoutingSystem-rationale.md` §4.2) |
| `brawlerMovement::targetCapsuleOf(sd)` | `TargetCapsule{ sd.capsuleRadius, sd.capsuleHalfHeight }` in the per-character `brawlerHitDetection::detectRadialHits` | the radial detector, and the test helper `shippedCapsule()` in `BrawlerAttackBandTest.cpp` |
| `brawlerMovement::knockbackDwell(sd, knockbackSpeed, lockoutDuration)` | `glm::max(spec.lockoutDuration, spec.knockbackSpeed / launchDecel)` and the `OG_CHECK` on `launchDecel > 0` in `brawlerHitRouting::System::resolveHitReaction` | `resolveHitReaction` (§3) |
| `brawlerMovement::attackGroundOf(state, sd, bindings, query)` | the call `brawlerMovementSimulation::sampleAttackGround(state, sd, bindings, query)` in `SimulatableBrawler::integrate` | the composite, once per tick before the machine (`BrawlerGroundFrame-rationale.md`) |
| `brawlerMovement::rootTransformOf(bindings, physics)` | `physics.getBodyTransform(characterBindings.capsuleBodyId)` in `dAttackMachineSimulation::launchHadouken` | the projectile's launch; declared in `MovementRootQuery.h` (§4) |
| `brawlerMovement::desiredPlanarVelocity` | a using-declaration of `brawlerMovementSimulation::desiredPlanarVelocity` | the movement's own free branch calls the original (§5) |

`brawlerMovement::TargetCapsule` holds `radius` and `halfHeight`, where `halfHeight` is the total half height including the
caps (the paragraph "The capsule" in `BrawlerHitDetectionSystem-rationale.md`). It was declared in `brawlerHitDetection` until
A6. `brawlerHitDetection::TargetCapsule` is now a using-declaration of it in `BrawlerHitDetectionSystem.h`, kept for the
five test files that spell it that way.

## 2. Bit-exact with what it replaced

* `positionOf`, `targetCapsuleOf` and `rootTransformOf` are reads: they return the value the caller read, through the
  same accessor. `positionOf` returns a reference, and both of routing's locals copy it as before.
* `knockbackDwell` evaluates the same `glm::max` of the same two floats, with the same division.
* `attackGroundOf` returns what `sampleAttackGround` returns for the same arguments.
* The goldens (`[GoldenTrace]`, exact), A0's byte oracle and call journal, A0's reference scenes and the Jolt fingerprint were
  equal before and after A6. `BrawlerAttackBandTest.cpp` reads the shipped capsule through `targetCapsuleOf`, so a wrong
  capsule from the query fails it.

## 3. `knockbackDwell` and its check

The `OG_CHECK` was the first statement of `resolveHitReaction`, so it ran for every reaction, a Stun included, before the
slice was written. `resolveHitReaction` now calls `knockbackDwell` as its first statement, for every reaction, keeps the
value in a local, and writes it only for a Knockback (a Stun's dwell is its lockout, as before). The check therefore still
runs on every reaction and in the same place. Computing the value for a Stun has no effect on the slice. The check's
message names the statement it replaced.

`HitRouting.KnockbackDwellIsTheLockoutWhenItOutlastsTheTravel` (og-brawler-tests) pins the `max`: without it the dwell is
the travel alone and the case fails.

## 4. Why `rootTransformOf` is declared in `MovementRootQuery.h`

`BrawlerMovementSimulation.h` includes `DAttackMachineSimulation.h`, because the movement reads the machine's State. The
machine calls `rootTransformOf`, so it cannot include this header: this header includes the movement simulation, and a
translation unit that reached the movement simulation first would then read this header's uses of the movement's types
before the movement had declared them. `MovementRootQuery.h` needs only the character bindings, so the machine
includes it, and this header includes it too, so every caller of the queries sees all of them.

`positionOf` is a function template over the brawler type for a related reason: `SimulatableBrawler.h` includes this
header (for `attackGroundOf`), so this header cannot include `SimulatableBrawler.h` to name the class. Its only
instantiation is `SimulatableBrawler`.

## 5. `desiredPlanarVelocity`

The function is `brawlerMovementSimulation::desiredPlanarVelocity` in `BrawlerMovementSimulation.h`. Its body is the
`switch (sd.model)` that sat in the free branch of the movement's `integrate` (step 3) until A6, moved without a change
to any statement. `integrate` calls it at the same place, with the same arguments, and assigns its result to the same
local. `BrawlerMovementSimulation-rationale.md` keeps the rule for adding a movement model. This header only re-exports
the name, so the attacks have one namespace to read.

## 6. The hold-guard bit

From A6 to og-brawler-feature-separation task A19 this header re-exported `kInputFlagHoldGuard` as
`brawlerMovement::kInputFlagHoldGuard`, for one user: the guard seam's `rootsCharacter`. Before A6 `GuardSeam.h` included
the whole movement simulation for that one constant; from A6 it included this header instead.

A19 moved the constant and its `static_assert` to `BrawlerSyncedPlayerInput.h`, the flags byte's own header, keeping the
name and the namespace `brawlerMovementSimulation` (`BrawlerSyncedPlayerInput-rationale.md` §9). `GuardSeam.h` reaches it
there and spells it `brawlerMovementSimulation::kInputFlagHoldGuard`, so nothing used the re-export any more, and A19
deleted it. The value did not change.

<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: brawlerMovement::kInputFlagHoldGuard -- a RETIRED token -- og-brawler-feature-separation task A19 deleted this re-export from MovementQueries.h; the prose records its history -->
# `GuardSeam.h` — rationale

Source: `OGBrawler/Guard/GuardSeam.h`. This file has no guards document: nothing in the header carries a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A5 (2026-12-07), the guard seam's adapt step. The design is that
initiative's roles addendum, §R3.2, in its workspace outside this repository.

## 1. What it is

The attacks and the visualizations ask the guard through these names, in namespace `brawlerGuard`, and never name the
guard kind (`brawlerGuard::hold`, `HoldGuard-rationale.md`). Today there is one kind, so each function's body is that
kind's.

| name | replaces | body |
|---|---|---|
| `brawlerGuard::poseOf` | the guard-transform reads `physics.getBodyTransform(hit.bodyId)` in `BrawlerHitDetectionSystem.h` and the projectile pass, and the block-prediction visualization's game-thread read | the reader's transform of the body, and `surfaceFrame::surfaceUpOf` of it |
| `brawlerGuard::vizPoseOf` | the guard transform `DAttackTargetVisualizationTwo.h` built from the guard state, and the copy in `dAttackVisualizationUtils::guardBodyUp` | `glm::translate` by the state's body position times `glm::mat4_cast` of its rotation, and its up |
| `brawlerGuard::respond` | the two predicates' call sites | a `Swing` asks `hold::wouldGuardBlock` with its lane; a `Missile` asks `hold::projectileGuardBlocks` with `arcsOf().middle` |
| `brawlerGuard::rootsCharacter` | since og-brawler-feature-separation task A19, the movement simulation's own hold-guard bit test, `(input.getPlayerInput().flags & kInputFlagHoldGuard) != 0u` in its `integrate` | that test's expression, `(flags & kInputFlagHoldGuard) != 0u`; its one product caller is `SimulatableBrawler::integrate`, which passes the answer to movement as `rooted` (`MovementDirective-rationale.md` §3) |

`arcsOf`, `ringRadiusOf` and `raised` are declared in `HoldGuard.h`, which this header includes (`HoldGuard-rationale.md`
§2 says why).

`rootsCharacter` reads the bit as `brawlerMovementSimulation::kInputFlagHoldGuard`, declared since
og-brawler-feature-separation task A19 in `BrawlerSyncedPlayerInput.h`, the flags byte's own header, which this header
includes for the input type anyway (`BrawlerSyncedPlayerInput-rationale.md` §9). Until A6 this header included
`BrawlerMovementSimulation.h` for that one constant; from A6 to A19 it included `MovementQueries.h`, which re-exported it
as `brawlerMovement::kInputFlagHoldGuard`. Since A19 the header includes no movement header, and of the movement's
headers it reaches only the leaf `MovementRootQuery.h`, through the attack machine's header.

## 2. Bit-exact with what it replaced

* `poseOf` returns the reader's own transform of the same body, through the same adapter, so both detectors and the
  block prediction see the bits they read before. Its `up` is the expression the projectile pass already wrote into
  `SlotDetection::guardUp`. The radial detector does not read `up`: the predicate derives its own from the transform.
* `vizPoseOf` is the expression the target visualization and `guardBodyUp` each built; `guardBodyUp` now returns its `up`.
* `GuardSeam.PoseOfIsTheReadersTransform` and `GuardSeam.VizPoseOfIsTheGuardStatesTransform` compare the bits. The
  goldens, A0's byte oracle and call journal, and the Jolt fingerprint were equal before and after A5.

## 3. The threat and the outcome

`Threat` is `std::variant<Swing, Missile>`: a `Swing` carries the attacker's pivot, the contact point on the guard (the
query's `objectPosition`) and the lane; a `Missile` carries the projectile's launch direction. `GuardOutcome` is
`NotBlocked` or `Blocked`. The consequences stay with the attacks: a radial block sets `guardBlockedThisTick` (the
attacker goes to `GuardFlinch`) and records the marker; a projectile block ends the slot as blocked (end reason 4).

## 4. The radial's lane map, and ids outside 0–4

`dAttackRadialSimulation::swingLaneOf` maps 4 to `Centre`, 0 and 2 to `FromLeft`, 1 and 3 to `FromRight`, and every other
id to `Unblockable`. It lives in `DAttackRadialSimulation.h`, the radial's own header; the radial's hit-detection header
does not exist yet (og-brawler-feature-separation task A9 may move the map there).

**Why a lane that never blocks, not an optional lane.** Before A5 the predicate returned `false` for an id outside 0–4
by falling through all three sequence tests. `Unblockable` falls through the three lane tests the same way, so the
predicate runs the same path for such an id (the projection, `td`, `side`, then no lane matches) and nothing new decides
it. An optional lane would add an early return in `respond` that the old code did not have, and every `Swing` would
carry an empty state. The name is not `None`, which the X11 headers define as a macro.

`GuardSeam.TheRadialLaneMapIsTodaysSequenceTest` pins the map, and `GuardSeam.SequenceIdsAboveFourAreNeverBlocked`
probes ids 5, 6, 7, 31, 1000, the Hadouken sentinel and the invalid id at 720 headings and at the arc boundaries:
none is blocked, while ids 0, 1 and 4 are blocked at some of the same headings.

## 5. Who names what

* The attacks and the visualizations name `brawlerGuard::` seam names only, never `hold::`.
* Under `OGBrawler/Attack/` and `OGBrawler/Attacks/`, `dAttackGuardSimulation::` appears only as the type of the guard
  state a visualization hands to `vizPoseOf`, directly or through `dAttackVisualizationUtils::guardBodyUp` and
  `dAttackVisualizationUtils::aimIndicatorUp`.
* Movement names nothing of the guard. `SimulatableBrawler::integrate` asks `rootsCharacter` and hands movement a `bool`
  (since A19, `MovementDirective-rationale.md` §3).

## 6. Not built

Per-character variants: `respond`, `arcsOf` and `ringRadiusOf` take no defender handle yet (the roles addendum's L3). The
projectile pass keeps only the struck root's body id, and the block prediction sees only its own character, so both
would need a resolver then.

<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: wasProjectileBlockedThisTick -- RETIRED by og-attackstatetransition-cleanup task 4: named here as one of the three signals task 20 moved. It must NOT resolve -->
# `BrawlerHitDetectionSystem.h` — rationale

<!-- lint-external-ref: impl/design_hit_detection_system.md -- the task-9 design document, in the og-netcode-v2-field-defects initiative workspace; that workspace is not part of this repository -->
<!-- lint-external-ref: ActorInstanceHandle.cpp -- Unreal Engine 5.6 source (Engine/Source/Runtime/Engine/Private/Engine/), outside every scan root; read with gh api at commit cdda65ce -->
<!-- lint-external-ref: dAttackRadialSimulation::collisionCheck -- RETIRED by og-netcode-v2-field-defects task 9: the function this header's detectRadialHits replaces. It must NOT resolve; the day it does, detection has grown back into the radial's integrate -->

The law, the provenance and the derivations. The **prohibitions** are in
`BrawlerHitDetectionSystem-guards.md`; nothing here is a fence.

**Provenance.** Written by og-netcode-v2-field-defects task 9 (2026-09-23), user ruling "option C".
The design is `impl/design_hit_detection_system.md` in that initiative's workspace (outside this
repository). Blocks marked `<!-- DAttackRadialSimulation.h lines A-B at b572456 -->` are the old
`collisionCheck`'s own comments, carried VERBATIM from og-brawler `b572456`; their "above" and
"below" describe that file.

⚠ **This file is not the source of truth for any VALUE.** Where it quotes a number, the code and
the tests win.

---

## 1. Why melee detection is a system ∴D-01

**The defect it closes (task 9, D1).** Detection used to run inside the ATTACKER's integrate, as
`dAttackRadialSimulation::collisionCheck`. It made two reads of another character's state
mid-tick: (a) whether the target's guard shape was query-enabled, which the target's guard
sub-simulation toggles in the target's own integrate, and (b) the target's guard transform, which
the same integrate writes. `SimulationIntegrationExecutor::integrateAll` walks an
`unordered_map`, so a peer that integrated the attacker first saw last tick's guard while a peer
that integrated the target first saw this tick's. On a target's first `Idle` tick after a stun,
that is the difference between the attacker recoiling (`GuardFlinch`) and the target being thrown
(`Knockback`). The field capture showed it tick-exact on 7 of 7 phantoms.

**The fix (task 9).** Detection ran in `brawlerHitDetection::System::postIntegrate`, which the
systems executor fires after EVERY character's integrate and before the physics step, on the
prediction path and on the resim replay path alike. By then every character's machine state, guard
toggle, guard transform and weapon pose for tick T are written on every peer, so both reads see the
same thing everywhere. The guard is queryable on T on every peer; that was the authority's behaviour
before, and it is now everyone's. Hit timing to the machine did not change: detected and routed on
T, consumed on T+1.

⭐ **Task 20 (2026-09-24) moved the pass to `preIntegrate` of T+1** (§7), where it runs now: detected
and routed at the start of T+1, over the end state of T, and consumed by `integrate(T+1)`. The
read-order argument above is unchanged: `preIntegrate(T+1)` also runs after every character's
`integrate(T)`. *(R0, task 29: this paragraph pair was written in the present tense of task 9.)*

**Measured.** `HitDetection.StunExitTickOutcomeIsIndependentOfIntegrateOrder` (read a) and
`HitDetection.DetectionSeesThisTicksGuardTransform` (read b) were RED on the pre-move tree
(target-first `GuardFlinch`, attacker-first `Knockback`) and are GREEN through this header.

**What moved, and the three places it is not verbatim.** `detectRadialHits` (slice level) is
`collisionCheck`'s body, statement for statement, except:
1. **The gate** (G-01). `collisionCheck` was CALLED only from the swing branch, so it needed no
   swing test. The detector is called for every character and reads the answer off the state
   `integrate` left. Some characters in storage have not been integrated yet, so the gate is
   all returns and asserts nothing until the pair has passed (G-01, task 9 Rework (1)).
2. **The timer** (G-04). `collisionCheck` read `state.attackTimer` before `integrate` advanced it.
   The detector reads it after, so it subtracts the step.
3. **The guard-block write.** `collisionCheck` set the radial State's `hasHitGuard`, which rode the
   wire. The detector sets the radial DerivedState's per-tick `guardBlockedThisTick`.
   `brawlerHitRouting::System` copies it onto the attacker's inbound slice as
   `wasGuardBlockedThisTick` (routing branch 5), and the machine's `Attacking` case reads that on
   T+1. A derived signal is recomputed on every replayed tick, so it never needs restoring. The
   removal took 1 B out of the MIDDLE of the state composite, so
   `correctionStateBuffer::kWireFormatVersion` went 3 -> 4.

The per-character overload reads the radial slices, bindings and `DerivedState` off a
`SimulatableBrawler` and calls the slice-level one. The single-character test rigs call the two
directly, after `integrate`, which is the production tick's order.

<!-- DAttackRadialSimulation.h lines 497-497 at b572456 -->
```
	// Update parent transforms before querying
```

---

## 2. Body and guard hits merge by actor ∴D-02

<!-- DAttackRadialSimulation.h lines 585-594 at b572456 -->
```
				// [hit-resolution T11] Merge body and guard hits by ACTOR-level identity
				// (rootBodyId). Both the hurtbox and the guard shape on a character now
				// report the same rootBodyId (the capsule), so the two shape hits merge
				// into ONE RootHitData with both bodyHitIndex and guardHitIndex set — the
				// guard directional check below then runs on the correct pairing.
				// The 1337 sentinels guard the body-only vs guard-case fork below
				// (`bodyHitIndex == 1337` continue; `guardHitIndex == 1337` body-only
				// branch). T10 fixed these initializers from 0 to 1337; T11 restores the
				// body+guard merge that pre-D8 relied on, so the sentinel path is no
				// longer load-bearing but is kept correct for standalone-body cases.
```

The order-swap rig in `BrawlerHitDetectionSystemTest.cpp` reports the target's body and guard
with the same root id, which is this merge's precondition.

---

## 3. The guard-hit indicator position ∴D-03

<!-- DAttackRadialSimulation.h lines 668-678 at b572456 -->
```
			// Compute the indicator position on the attacker's weapon line. Two cases:
			//   1. If the weapon line (rootTranslation + t * currentDirection) crosses the
			//      opponent's inner circle, use the near intersection (entry side, closer
			//      to the attacker). Math: quadratic t² + 2bt + c = 0 with b = dot(v, d),
			//      c = |v|² - r², v = attacker - opponent; smaller root = -b - sqrt(...).
			//   2. If the weapon line misses the inner circle (guard hits can register via
			//      spatial overlap even when the weapon direction is off to one side), fall
			//      back to the closest point on the weapon line to the opponent — the foot
			//      of the perpendicular from opponent onto the line: t = dot(opponent - attacker, d).
			// In both cases t is clamped to the visible weapon segment [0, outerRadius] so
			// the indicator can never appear off the end of the blade or behind the attacker.
```

The two trailing comments on the branches of `t`, carried:

<!-- DAttackRadialSimulation.h lines 691-691 at b572456 -->
```
					t = -b - std::sqrt(discriminant); // near intersection on inner circle
```
<!-- DAttackRadialSimulation.h lines 693-693 at b572456 -->
```
					t = glm::dot(opponentXY - attackerXY, weaponDirXY); // closest point on weapon line
```

**In the swing's plane (og-ground-aligned-attacks task 7, design §3.3).** The solve above is the lambda
`weaponHitIndicatorPositionIn`, which takes the weapon direction, the attacker and the opponent as
arguments. `weaponHitIndicatorPosition` calls it. It reads the swing plane's up, `swingUp =
glm::mat3(initialRotation) * simFrame::kUp` (the rotated up of the radial IC; on a slope the ground
normal, `DAttackRadialSimulation-rationale.md` §5).
The solve runs on `surfaceFrame::tiltFromSurface(swingUp, ·)` of `currentDirection`, `rootTranslation` and
`hit.objectPosition`, the swing frame in which `swingUp` is `simFrame::kUp`, and its result is mapped back
with `surfaceFrame::tiltToSurface`.
* **Flat ground.** On a flat `swingUp` both tilts return their input's bits (og-simulation's
  `SurfaceFrame.h`, its guard G-01), so the solve runs on the three points themselves and returns today's
  marker. Until og-ground-aligned-attacks task 14 a flat `swingUp` took an early return into the solve on
  the untilted points; task 14 dropped it (user ruling 2026-11-01: "Add group 1 to task 14"), because the
  tilted path already gives the same bits there. `GroundAlignedMeleeBlockTest.cpp`'s flat marker case
  compares the marker with the pre-task expression bit for bit (839 markers, 0 mismatches, before and after task 14).
* **Slope.** The marker is then on the opponent's inner circle in the swing's plane,
  at the opponent's height along `swingUp`, as it is on flat ground along `simFrame::kUp`. The tilt is a
  rotation about the world origin, and the solve uses only differences and dot products, so rotating the
  points about the origin rather than about the attacker gives the same point up to rounding.
  `GroundAlignedMeleeBlockTest.cpp` measures it on the 30° plane (off the swing plane and off the inner
  circle by at most 2.4e-7 m).

---

## 4. The block classification is the shared pure predicate ∴D-04

<!-- DAttackRadialSimulation.h lines 698-702 at b572456 -->
```
			// Guard directional block classification now lives in the shared
			// dAttackRadialSimulation::wouldGuardBlock predicate (above) so the sim and
			// the attacker-side block-prediction viz cannot drift. Side effects stay at
			// the call site: weaponHitIndicatorPosition() depends on currentDirection,
			// which is not an input to the pure predicate.
```

Since og-brawler-feature-separation task A5 the detector asks the guard seam (`GuardSeam.h`):
`brawlerGuard::respond` with a `brawlerGuard::Swing` whose lane is `dAttackRadialSimulation::swingLaneOf` of the
active sequence. `respond` runs the predicate, `brawlerGuard::hold::wouldGuardBlock` in `HoldGuard.h`, which the
block-prediction visualisation reaches through the same seam. The guard pose is
`brawlerGuard::poseOf(hit.bodyId, physics)`, the transform read through the body adapter by the hit's own body id,
which is read (b) of §1:

<!-- DAttackRadialSimulation.h lines 665-665 at b572456 -->
```
			// Query guard body transform via PhysicsBodyAdapter using hit's BodyId
```

---

## 5. The system: order, roles, adapters ∴D-05

* **Firing order.** `SimulationSystemsExecutor` fires systems in template order. The manager's
  `BrawlerSystemsExec` lists this system FIRST, before `brawlerHitRouting::System`, whose branch 2
  reads the `hitsThisTick` written here and whose branch 5 reads `guardBlockedThisTick`. Both
  fire in `preIntegrate` since task 20, so the order holds in that pass.
  `OGBrawlerSimulationManager.h` pins the order with a `static_assert` on `firesBefore` (§6), and that
  assert was seen to FAIL on a swapped order.
* **Roles.** `AllRoles`, see G-09.
* **Adapters.** The executor constructs each system from the matching argument of its
  `std::piecewise_construct` constructor. The manager passes a constructed `System` built from
  `*m_physAdapter` and `*m_queryAdapter`, which are the same two adapters `m_integrationLayer` uses.
  They are `std::optional`s emplaced per role, so the executor is too (G-10 here, G-01 in
  `UESimulationSession-guards.md`, OGSimulationUnreal's; G-75 in `OGBrawlerSimulationManager-guards.md` until og-ue-simulationcomponentandmanagersplit task 24a). The system holds POINTERS rather than references so it
  stays copy- and move-assignable inside the executor's tuple.
* **Lifecycle hooks** fill and drain one map (task 27): `m_targetIdByRootBodyId`, the capsule
  `BodyId` of every registered character to its `SimCharacterId` (the storage key, G-18). It is the
  same shape as routing's `m_byRootBodyId`. The detector resolves each report hit's root through it,
  and `DAttackHit::targetId` carries the result. Unregistration erases by value. The map is
  per-process and never on the wire; only the id it yields is. Until task 27 the hooks were empty
  and the per-swing ledger was the radial's derived vector, keyed by `BodyId`. The ledger is now the
  radial's synced `State::hitTargets` (`DAttackRadialSimulation-rationale.md` §4.4), which this
  system only reads. ⚠ R0 (task 20): the visualisation reads `guardHits`, not the ledger;
  `guardHits` is per-tick since task 20 and cleared here (G-13).
* **What the radial is after this.** The radial poses its own weapon (task 2 will make that pose a
  closed-form function of wire state), does the attachment math and runs `deactivate`. It no longer
  takes a query adapter at all: `dAttackRadialSimulation::IntegrationUtils` lost its
  `SpatialQueryAdapterType` parameter, because detection was the only thing that queried.

---

## 6. `firesBefore` lives here, not in og-simulation ∴D-06

The natural home for "does executor type X fire system A before system B" is
`OGSimulation/SystemsExecutor.h`, next to the executor. Task 9 was allowed exactly one
og-simulation edit (the wire-format version), so the trait lives beside its only user. It
pattern-matches the executor's template arguments and never instantiates the executor. Both arms
are proved in `HitDetection.FiresBeforeTraitSeesTheExecutorOrder`: the shipped order reads true,
the reversed and the missing orders read false.

---

## 7. The pass runs in `preIntegrate` of T+1 (og-netcode-v2-field-defects task 20)

```
before:  integrate(T) -> postIntegrate(T): detect+route -> [physics step T] -> integrate(T+1): machine reacts
after:   integrate(T) -> [physics step T] -> preIntegrate(T+1): detect+route -> integrate(T+1): machine reacts
```

**Why.** Every inbound-slice bit was written in the post-integrate pass of T and read by
`integrate(T+1)`: state carried across a tick boundary off the wire. A resim replay starts at T+1,
so a replay anchored at the end of T never re-ran T's pass and read the frontier's stale slice (the
task 9 behaviour review's F7 for the guard block; the same hole in `wasHitThisTick` since T3 and in
`wasProjectileBlockedThisTick` since T15, a flag og-attackstatetransition-cleanup task 4 deleted). After the move the signal is produced and consumed inside
T+1 and is recomputed from the restored end-of-T state. The machine reacts on the same tick as
before: no added latency. og-simulation fires `preIntegrate` before `integrateAll` on the
prediction, authority and resim step functions alike (`SimulationManager.h`), so it needed no edit.
Measured RED -> GREEN: `HitDetection.Behaviour.ReplayAnchoredAtTheEndOfThe{Block,BodyHit,ProjectileBlock}Tick…`.

**What the gate reads.** The pair `integrate(T)` left, the same values the post-integrate pass read
(G-01, with the check for the correction-restored first replay step).

**What the reads sample.**
* LLT rigs: body transforms and query answers are fakes written by the sub-simulations during
  `integrate`. Identical at both points; the rigs schedule contact, so they cannot show a
  physics-step difference.
* UE in the former Chaos configuration, removed by og-session-runtime tasks 3–6 (code read, not
  measured in PIE; the two UE bullets are that configuration's record and were not re-analysed for
  Jolt, whose reads come from the step's own world: `JoltPhysicsBodyAdapter-rationale.md` §3,
  `JoltSpatialQueryAdapter-rationale.md` §9). ChaosPhysicsBodyAdapter::getBodyTransform read the
  physics-thread handle's `GetX()`/`GetR()`. At `postIntegrate(T)` that was the weapon pose
  `integrate(T)` wrote: translation re-attached to the capsule, rotation as physics step T-1
  committed it. At `preIntegrate(T+1)` it is the pose physics step T committed. Until task 2 poses
  the weapon closed-form it is TORQUE-driven, so its rotation is one step further along, and a
  contact first reached during step T is detected one pass earlier: reacted to on T+1 instead of
  T+2. That is earlier, never later, relative to the swing edge, and it is the same on every peer.
  The weapon's translation is whatever step T left, which can trail the capsule by one step of the
  capsule's own motion.
* UE (the same former configuration), the candidate set and target positions: ChaosSpatialQueryAdapter::overlap swept
  FPhysicsInterface::GeomSweepMulti against the world's scene-query structure, which the game
  thread updates, and took `objectPosition` from `FHitResult::HitObjectHandle.GetLocation()`,
  which is `AActor::GetActorLocation()` (UE 5.6 `ActorInstanceHandle.cpp`, lines 220-231 at
  commit `cdda65ce`). Neither sees a physics-thread write made mid-frame, at either point. On a resim
  every replayed step runs inside one physics-thread burst, so the query answers from the same
  frontier-era game-thread view in both designs, while the weapon pose is the Chaos-rewound one
  (task 10: UE rewinds its own recording; OG's anchor push is not read). The move changes neither
  source's staleness.

**Timing, measured in the LLT rigs** (the contact tick is scheduled in both, so these pin that the
move shifted nothing in the rig; the UE shift above is not visible to them):

| rig | swing edge | contact | reaction | before | after |
|---|---|---|---|---|---|
| order-swap (`StunExitTickOutcomeIsIndependentOfIntegrateOrder`) | 15 | 39 (swing tick 24) | `GuardFlinch` 40 | same | same |
| task 86 follow-up (`HitRouting.StunHitFiresOnce`) | 0 | 18 | `HitFlinch` 19 → 58; follow-up damaging 52; slack 6 | same | same |
| task 87 projectile (HitRouting.ProjectilePointBlankFollowUpWindow, follow-up half retired 2026-10-04) | fire 1 | 2 | follow-up damaging 38; stun ends 42; slack 4 | same | same |

⚠ **R0, task 29: both rows are the values on the day of task 20, and both have since moved.**
Re-measured 2026-09-26 (`-s` on the committed tree): the stun follow-up now reads `HitFlinch` 19 → 63,
follow-up damaging 52, slack 11, because the user re-tuned the forward/overhead stun from 0.65 to
0.72 s (og-brawler `b8f6086`, re-pinned by task 28). The projectile row now reads stun ends 41, slack
3, because task 17 moved the projectile's reaction one tick earlier
(`BrawlerProjectileHitDetection-rationale.md` §3). "Same | same" still holds for what the table was
built to show: task 20's move shifted nothing in the rigs.

⚠ **The projectile row's follow-up is gone (og-attackstatetransition-cleanup task 4, user ruling
2026-10-04).** That task lengthened the Hadouken commitment to 0.875 s, so the shooter's follow-up
swing connected on tick 73, 32 ticks after the stun ends on tick 41, and the user dropped that combo.
At today's 0.74167 s (45 ticks, the same initiative's task 6) it connects on tick 65, still 24 ticks
late. The case kept its shot-only half, renamed `HitRouting.ProjectilePointBlankHitStunsOnce`
(contact 2, `HitFlinch` 2 → 41). The row stays as the record of task 20's measurement.

**Which tick the pass reduces.** The melee pass reads whatever end state the timeline holds,
whatever the step kind. ⚠ Task 20 Rework (1) made routing branches 3 and 4 match a projectile slot's
`endTick` against the tick integrated last (`step.getTick() - 1`, or `- 2` on a graduated Skip);
task 17 removed that at the user's ruling, and no system in this pass uses tick arithmetic any more
(§8).

**Where the per-tick signals live.** Cleared and filled by the detector (G-13), read by routing in
the same pass, visible until the next pass. The radial still clears `hitsThisTick` and
`guardBlockedThisTick` at the top of `integrate` (its G-04, G-05), after routing has read them.

**What it did not fix, and task 27 did.** A BODY hit on the anchor tick was re-detected on the
replay only when the attacker's frontier ledger (then derived, not restored) did not hold the
target. Mid-swing, the stale ledger suppressed it, and `…BodyHitTickFlinchesTheTarget`, section
"frontier mid-swing", pinned the target `Idle`. Task 27 (candidate A of the initiative's hit-dedup
design) put the ledger on the wire: the restore brings back end-of-T's empty ledger, and the
section now reads `HitFlinch`, equal to live (RED on the tree before task 27, GREEN after). The
guard block is not affected: a blocked swing never records the target (the G-08 `break` precedes
`registerAttackHit`), and it ends the swing anyway.

---

## 8. The projectile pass (og-netcode-v2-field-defects task 17)

`preIntegrate` calls `detectProjectileHits` (`BrawlerProjectileHitDetection.h`) after the melee
loop, over the same sorted `ordered` walk. One system, two passes: the lead's recommendation,
discussed with the user. The two passes write disjoint `DerivedState` slices (radial and
projectile), so their order decides nothing today; melee first keeps the existing pass unchanged.

* **What it is.** The projectile's per-slot overlap, projectile-vs-projectile cancel and guard
  classification, moved out of the SHOOTER's `integrate`, where they read the target's guard and
  the other shots mid-tick (the same class as the melee phantom). Its law, timing and limits are in
  `BrawlerProjectileHitDetection-rationale.md`.
* **Its tick.** The step's own tick (guards G-14). The shot is tested where this step's `integrate`
  puts it, and the reaction lands in this step: one tick earlier than when the shooter's
  `integrate` detected it, which aligns the projectile with melee's latency.
* **What it hands on.** Each shooter's `brawlerProjectileSimulation::DerivedState::detectedThisTick`.
  Routing branches 3 and 4 read it in the same pass (`firesBefore` still pins detection before
  routing), and the shooter's `integrate` ends the slot from it. The sub-simulation stays the only
  writer of its wire slot (user ruling R1 (b)).
* **Adapters.** The same two this system was constructed with (G-10). The pass reads the guard
  transform through the read-only body adapter and parents only the projectile's own query volumes.

---

## 9. The retired G-07, kept (og-netcode-v2-field-defects task 27)

G-07 of the guards document read "Every accepted hit is recorded TWICE: the per-swing ledger AND
the per-tick signal", tagged on the `registerAttackHit` lambda. Its fence, verbatim:

<!-- DAttackRadialSimulation.h lines 642-644 at b572456 -->
```
	// [movement-sim task 83] Every accepted hit is recorded TWICE, and the two containers mean
	// different things: attackHits is the per-swing dedup ledger the loop above reads back,
	// hitsThisTick is the one-tick signal hit routing consumes. See DerivedState.
```

Its "what breaks" read: *"Drop the ledger push and the same target is hit on every Damaging tick of
the swing. Drop the signal push and routing never sees the hit. Route from the ledger instead and
one hit re-fires on every remaining tick (the 13 m knockback of movement-sim task 83)."*

What is still true, and where it went: the ledger push left this header, because the ledger is
synced and its writer is the radial's `integrate` (radial G-07). "Drop the signal push" is G-17.
"Route from the ledger" was G-17 until task 29 moved it to routing's branch 2, where the edit is
typed (`BrawlerHitRoutingSystem-guards.md` G-04). The dedup key is G-16 and the cap is G-15.

---

## 10. The frame routing through `simFrame`

The guard-hit indicator (§3) is a circle-and-line intersection in the ground plane. It picks the
ground-plane coordinates of the weapon direction, the attacker and the opponent with
`simFrame::planar`, and builds the indicator with
`simFrame::compose(..., simFrame::height(hit.objectPosition))`. In the Z-up, centimetre frame they were routed in (the frame the simulation shipped in until og-sim-metres-yup tasks 17 and 19) those were
the replaced `(x, y)` picks and `(x, y, z)` build, bit for bit. The two sums
`attackerXY.x + t * weaponDirXY.x` and `attackerXY.y + t * weaponDirXY.y` are still written per
component, so they are the same float operations. The intersection uses only dot products in the
plane, so it gives the same point in either 2-D chart. On a slope (§3, og-ground-aligned-attacks task 7)
the same picks run on the three points carried into the swing frame by `surfaceFrame::tiltFromSurface`,
whose up is `simFrame::kUp`, and `surfaceFrame::tiltToSurface` carries the result back.

`currentDirection` (the root transform applied to `DAttackRadialSequence::defaultForward()`, which
returns `simFrame::kForward`) and the swing tangent (`swingTangentAt`, a cross product with the world
sequence axis, signed by the authored angular velocity) are frame-covariant formula code and need no
edit.

---

## 11. A melee swing hits when the band overlaps the target's capsule (og-ground-aligned-attacks task 20) ∴D-07

**The request.** The user, 2026-10-31: "If the radial attack overlaps the capsule, it should hit", at
creases and on same-normal ground at different heights. Until task 20 the detector tested ONE POINT
against the attack band: the report hit's `objectPosition`, which is the target root's position, the
centre of its movement capsule (Jolt's query adapter reports the root body's position for every slot
hit). The band is the solid of revolution about the swing axis through the attacker's radial body
(its root plus 0.3 m world up): inner radius 0.9 m < ρ < outer radius 3.0 m, |z| < half thickness
0.35 m. So a side swing on level ground reached a target only when the target's root was between
−0.05 m and +0.65 m relative to the attacker's root. A target one step up or down, or standing on the
other face of a crease, was missed while the weapon plainly passed through its capsule.

**The query does not change.** The radial's overlap runs its last volume, a 6 m sphere
(`outerRadius * 2.f`), with the `bodyAndGuard` mask; the movement capsule's `character` category is
fenced out of that mask by a `static_assert` in `CollisionCategoryConstants.h`. So each target in reach
reports its radial weapon sphere (`body`, 0.3 m) and, while the guard is up, its guard sphere
(`guard`, 0.4 m), both centred 0.3 m above its root and both carrying the same `objectPosition`. The
capsule is tested analytically from that position.

**The test, `capsuleOverlapsAttackBand`.** For the target capsule's segment (world up through the centre,
half length `h = halfHeight - radius`; the root is rotation-locked, so the capsule stays upright) it
takes `kCapsuleBandSamples` = 17 points `q`, at `s = h * capsuleBandSampleFraction(k)` from the centre,
and for each the exact distance from `q` to the band's cross-section rectangle in (ρ, z):
`dRho = max(max(inner − ρ, ρ − outer), 0)`, `dZ = max(|z| − halfThickness, 0)`. It returns true at the
first sample with `dRho² + dZ² < radius²`.
- Every true return is a real overlap: the band is a solid of revolution about the axis, so the
  distance from `q` to the band is the distance from (ρ, z) to the rectangle.
- The only error is between samples. The segment's distance to the band can dip below the samples'
  between two of them by at most the spacing's half, so a miss is at most `h / (N − 1)` = 0.034 m. It
  happens only when the segment is tilted against the band: a slope swing, or the overhead's vertical
  plane.
- An upright capsule against a world-horizontal swing (every side swing on flat ground) is exact. ρ is
  constant along the segment, so `dRho` is too, and z is linear in s. `dZ` is 0 on the part of the
  segment inside the band's thickness and grows away from it. That part either contains an endpoint
  (a sample), or lies inside the segment and is 0.7 m long, more than the 0.0675 m sample spacing, so
  it holds a sample too. If no point of the segment is inside, the smallest `dZ` is at an endpoint.
- Sample `(N − 1) / 2` is exactly the centre (`capsuleBandSampleFraction` gives 0 there; a
  `static_assert` pins it, and the endpoints at ∓1), and `h * 0 + height = height`. A centre that passes
  the old three comparisons gives `dRho = dZ = 0 < radius²`, so **every hit of the point test is still a
  hit**. `BrawlerAttackBand: every centre the point test admits is admitted` checks it on a grid.

On a flat side swing the reach becomes: relative height of the target's root in (−1.01, +1.61) m
(pivot 0.3 m, half thickness 0.35 m plus radius 0.42 m plus h 0.54 m either way), and the centre's
on-plane distance in (0.48, 3.42) m.

**Broadphase sufficiency.** A capsule that overlaps the band has a point within
`sqrt(outer² + halfThickness²)` = 3.020 m of the pivot, so its centre is within 3.020 + 0.42 + 0.54 m and
its weapon sphere's centre within 0.3 m more: 4.28 m. The query reports the weapon sphere when its
centre is within 6 m + 0.3 m. So the report holds every target the band test can admit, with 2 m to
spare; the band test needs no wider query. `BrawlerAttackBandTest.cpp` checks the inequality on the
shipped values.

**What stays.** The centre's on-plane direction still picks the segment (`hitDirectionOnRotationPlane`,
signed, G-19); the new zero gate (G-20) skips a centre with none, which the old inner-radius gate made
unreachable. The hit position, `swingTangentAt`, `wouldGuardBlock`, the markers and the per-root
grouping are unchanged. Full-body guarding is the old rule and stays: a root's guard entry (present iff
the guard is up) decides through `wouldGuardBlock` with that root's `objectPosition`. Both of a root's
entries carry the same centre, so they get the same band answer and no lookup is needed.

**The capsule.** `TargetCapsule` holds `radius` and `halfHeight`, where `halfHeight` is the TOTAL half
height including the caps (the CapsuleGeometry convention; Jolt builds its cylinder from
`halfHeight - radius`). The per-character overload takes it from the attacker's
`m_movementStaticData` through `brawlerMovement::targetCapsuleOf` (since og-brawler-feature-separation task A6, which
moved the struct to `MovementQueries.h`; `brawlerHitDetection::TargetCapsule` is now a using-declaration of it): every brawler shares one StaticData, so the attacker's copy describes every
target. The slice overload takes it as an argument, after the radial StaticData. The rigs that test
other properties of the old point test (the `glm::abs` and signed-projection cases) pass a point capsule
(radius 1e-6 m, `halfHeight` equal to it, so h = 0) and keep their margins.

**Wire.** The layout did not move, but two builds disagree on which swings hit, so the correction
version went 12 → 13 (`c13.r3.b3`).

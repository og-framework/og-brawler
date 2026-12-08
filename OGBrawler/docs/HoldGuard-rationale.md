<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `HoldGuard.h` — rationale

The law, the provenance and the derivations for the hold guard, the one guard kind today. The **prohibitions** are in
`HoldGuard-guards.md`; nothing here is a fence.

**Provenance.** og-brawler-feature-separation task A4 (2026-12-07) moved the two block predicates into this header
verbatim: `wouldGuardBlock` out of `DAttackRadialSimulation.h` and `projectileGuardBlocks` out of
`BrawlerProjectileHitDetection.h`. Task A5 (2026-12-07) put them in `brawlerGuard::hold`, gave the swing predicate a
lane, added the kind's arcs, ring and raised test, and gave the header this docs pair. §5 is
`BrawlerProjectileHitDetection-rationale.md` §1, re-homed verbatim after an R0 check (the corrections are listed at
its end). Blocks marked `<!-- BrawlerProjectileSimulation.h lines A-B at feee368 -->` are that file's comments as
og-brawler `feee368` shipped them; their "above" and "below" describe that file.

⚠ **This file is not the source of truth for any VALUE.** Where it quotes a number, the code and the tests win.

---

## 1. What the header holds

| name | what | read by |
|---|---|---|
| `brawlerGuard::SwingLane` | the side a swing comes from: `Centre`, `FromLeft`, `FromRight`, and `Unblockable`, which no lane test matches | `brawlerGuard::Swing`, the radial's lane map `dAttackRadialSimulation::swingLaneOf` |
| `brawlerGuard::GuardArcs`, `brawlerGuard::arcsOf` | the middle and outer half angles (§3) | the swing predicate, `brawlerGuard::respond` (the missile's half angle), both target visualizations |
| `brawlerGuard::ringRadiusOf` | the ring a blocked projectile's marker sits on (§3) | `brawlerProjectileSimulation::integrate` |
| `brawlerGuard::raised` | whether the guard is up: its query shapes are on (§2) | `dAttackGuardSimulation::integrate` |
| `brawlerGuard::hold::wouldGuardBlock` | the swing predicate (§4) | `brawlerGuard::respond` |
| `brawlerGuard::hold::projectileGuardBlocks` | the missile predicate (§5) | `brawlerGuard::respond` |

The attacks and the visualizations reach the predicates only through `brawlerGuard::respond` (`GuardSeam-rationale.md`).
Only `respond` and tests name `hold::`.

## 2. Why the arcs, the ring and `raised` live here, not in `GuardSeam.h`

The include order decides it:
* `GuardSeam.h` includes the guard simulation (`vizPoseOf` reads its `State`), which includes the attack machine, which
  includes the projectile simulation. The projectile simulation reads `ringRadiusOf` inside its `integrate`, so
  `ringRadiusOf` cannot be declared in `GuardSeam.h`: the projectile header would have to include it back. This header
  includes only glm and og-simulation.
* The swing predicate reads `arcsOf()` and takes a `SwingLane`, so both are declared ahead of the predicates here. The
  radial simulation includes this header for the lane type its lane map returns.
* `raised` is a function template over the machine-state enum: `raised(machineState)` is `machineState ==
  AttackMachineState::Idle`. `DAttackState` is defined in `DAttackMachineTypes.h`, which includes the projectile
  simulation, which includes this header, so this header cannot include the machine to name the enum. The guard
  simulation asks `brawlerGuard::raised(attackMachineSimulation.m_currentState)` where it compared with `DAttackState::Idle`;
  only `DAttackState::Idle` is raised (`GuardSeam.RaisedIsTheMachineIdle`, all four states).

`GuardSeam.h` includes this header, so a caller of the seam reaches these names through the seam's include.

## 3. The arcs and the ring

| value | bits | was |
|---|---|---|
| `arcsOf().middle` = `0.25f` | `0x3E800000` | the radial's `shieldAngle` literal; the projectile static data's half-angle field, constructed with `0.25f`; both target visualizations' copies |
| `arcsOf().outer` = `static_cast<float>(glm::pi<float>() * 0.5)` | `0x3FC90FDB` | the radial's `outerShieldAngle`, a double product narrowed on initialisation; both target visualizations' copies |
| `ringRadiusOf()` = `0.9f` | `0x3F666666` | the projectile static data's inner-circle radius field, fed the brawler attack circle's inner radius (`0.9f`, `SimulatableBrawlerTypes.h`) |

* **One spelling each.** Before A5 the middle arc was spelled in five places and the outer in three, and nothing checked
  that they agreed. `GuardSeam.ArcAndRingBitsArePinned` pins all three values' bits.
* **The outer arc's spelling.** `glm::half_pi<float>()` is the same float; `1.5707963f` is `0x3FC90FDA`, one ulp below,
  and fails the pin (A5's seen-failing arm).
* **The ring takes no argument, so no test can set it.** `BrawlerProjectile.BlockIndicatorAtInnerCircle` used to set
  1 m on its own static data and pin the marker at x = −1; since A5 it pins x = −0.9, the ring (the user accepted that
  re-pin on 2026-12-07). `GroundAlignedProjectileBlockTest.cpp` holds the ring as the literal `0.9f`, so a changed ring
  fails both.
* **`<` and `<=` are kept.** The swing tests `td < middle` and `td < outer`; the missile tests `angle <= middle` and has no
  outer gate. Whether to unify them is og-netcode-v2-field-defects task 22's question. The boundary cases
  (`GuardSeam.EachLaneAtTheMiddleArcBoundary`, `GuardSeam.EachLaneAtTheOuterArcBoundary`,
  `GuardSeam.TheMissileAtBothArcBoundaries`) use inputs whose angle, computed the way the predicates compute it, is
  each arc's float exactly (found by a survey in A5: an attacker at x = ±0.247403368, z = −0.96890825 of an identity
  guard is at `td` = 0.25f; one straight to the side is at `td` = `simTrig::acos(0)`, the outer arc's bits). At the
  middle arc the centre lane is not blocked and the side lanes are; at the outer arc no lane is blocked; a missile
  at the middle arc is blocked.

## 4. The swing predicate

`wouldGuardBlock` takes a `SwingLane` where it took the attack-sequence id. A5 changed it in three ways and no other:
the parameter; its three sequence tests (`== 4`, `== 0 || == 2`, `== 1 || == 3`) became lane tests (`Centre`,
`FromLeft`, `FromRight`), with each comparison in its place and form (`side < 0.f`, `side > 0.f`); and its two literals
became `arcsOf().middle` and `arcsOf().outer`, the same bits. Every other line, and its G-01 tag, is as A4 moved it.

The map from sequence to lane is the radial's (`dAttackRadialSimulation::swingLaneOf`, `GuardSeam-rationale.md` §4).
An id outside 0–4 maps to `Unblockable`, which matches none of the three lane tests, so the predicate runs the same
path for it as before A5 and returns `false`.

The predicate's derivation (the guard's plane, the projection, the retired flat rule, its callers) is still
`DAttackRadialSimulation-rationale.md` §7. A5 did not move that section: its re-homing budget was the three tags, and the
section carries none.

## 5. The block predicate, moved verbatim ∴D-01

`projectileGuardBlocks` is the classification `brawlerProjectileSimulation::integrate` ran,
statement for statement. Its operands:

<!-- BrawlerProjectileSimulation.h lines 498-499 at feee368 -->
```
            // T29 — classify guard hits inside the front cone as BLOCKS; everything
            // else (guard outside the cone, or a plain body hit) is a damage hit.
```
<!-- BrawlerProjectileSimulation.h lines 504-507 at feee368 -->
```
                // The guard sim rotates the guard body so its forward axis (the first
                // column of the rotation matrix) points along the target character's
                // aim direction (see DAttackGuardSimulation.h). The guard body sits at
                // the character root, so its translation IS the character position.
```
<!-- BrawlerProjectileSimulation.h lines 515-517 at feee368 -->
```
                // Direction the projectile is travelling INTO the guard is -spawnDir
                // (spawnDir is the unit launch/travel direction). A guard facing the
                // incoming projectile (forward ≈ -spawnDir) yields a near-zero angle.
```

⚠ **R0, 2026-09-24.** The guard transform claim was re-read from `dAttackGuardSimulation::integrate`:
it writes `rotate(aimAngle, aimRotationAxis)`, the rotation that takes the default forward to the
aim, with the root translation in column 3, on every tick. Column 0 is the aim only because the
default forward is the X axis; that value was not re-read here. *(og-ground-aligned-attacks task 6:
off flat ground the transform is no longer `rotate(aimAngle, aimRotationAxis)` alone. It is
`glm::mat4(surfaceFrame::tiltMatrix(ground.normal))` times it, G(n)·A(h), with the translation put in
after the product, so the forward column is the aim projected into the ground plane and the up column
is the ground normal n. On flat ground the product is not taken and the transform is the rotation
above. Task 8 reads that up column, §1 "The guard's plane".)* *(og-sim-metres-yup task 5a: the
forward is now read as `simFrame::forwardColumn(guardTransform)` (`SimulationFrame.h`), the column at
`kForward`'s index with `kForward`'s sign. In the Z-up frame it was routed in that was column 0, bit for bit, so the
classification was unchanged; in the Y-up frame (shipped since og-sim-metres-yup task 19) it is column 2 negated, where column 0 would be the
guard's right.)* "The front cone" is the MIDDLE
section since T31 (0.25 rad: the projectile static data's half-angle field until og-brawler-feature-separation
task A5, `brawlerGuard::arcsOf().middle` since, which `brawlerGuard::respond` passes), not the radial's outer
cone.

**Why it is not `wouldGuardBlock`.** The radial's predicate falls through on NaN and tests two
sections; this one length-guards the forward and clamps the dot product. User ruling R2 = (i):
move it unchanged, and unify the two in Backlog task 22 (`BrawlerProjectileHitDetection-guards.md` G-06). The pins are
`BrawlerProjectile.BlockOnGuardFront`, `DamageOnGuardBack`, `DamageOnGuardSide` and
`BlockIndicatorAtInnerCircle`, whose assertions did not change; only their helper now runs this
pass before `integrate`. (A5 then re-pinned one of them: `BlockIndicatorAtInnerCircle`'s marker x, −1 → −0.9, the
guard's ring, §3.) *(og-ground-aligned-attacks task 20b: `DamageOnGuardSide`'s shot was pitched pi/4
in the vertical plane, in the Z-up frame it was written in and in the Y-up one. Since OQ17 (b) below a
facing guard blocks a pitched shot, so the case now turns its shot pi/4 to the guard's side in the
horizontal plane; its assertions did not change.)*

**The guard's plane (og-ground-aligned-attacks task 8, design §3.3; every guard since task 20b, OQ17
(b)).** The angle is measured in the plane of the guard, whose up is
`surfaceFrame::surfaceUpOf(guardTransform)`, the pose's image of `simFrame::kUp` (the ground normal on
a slope, by the task 6 pose above). `incoming = -spawnDir` is projected onto that plane
(`incoming -= guardUp * dot(incoming, guardUp)`). A zero projection (a shot along the guard's up)
returns `false`: the shot lands. Otherwise the projection is normalized, and the clamp, `simTrig::acos` and
half-angle test run on it.
* **Why the plane.** Rotating a flat configuration by the ground tilt gives the same outcome on the slope
  (the conjugation identity, 2000 seeded shots). The 3-D angle does not: a shooter on flat ground firing
  head-on into a guard on the 30° plane meets it at 30°, outside the 0.25 rad middle section, and could
  never be blocked; in the guard's plane the angle is about 0 and it is blocked.
* **One branch since task 20b.** Task 8 kept a flat branch: a flat guard used `-spawnDir` and the 3-D
  angle, by the initiative's flat rule, so a pitched shot into a flat guard counted its pitch. No shot was
  pitched while the initiative's knob was off; since the flip (task 10) a shot launched along a slope is
  (task 5, `G·h_L`). So a shooter on the 30° plane firing down at a defender on the flat foot met a facing
  guard at 30° and could never be blocked head-on, the mirror of the case above (design §11 OQ17). The
  user ruled OQ17 (b) on 2026-11-01 ("yes go ahead with b"): the flat gate (`BrawlerProjectileHitDetection-guards.md` G-09, retired) is gone
  and the projection runs for every guard. A horizontal shot into a flat guard gets the same decision as
  before; its direction can move in the last bits (a unit vector is normalized again), which could flip a
  block only exactly at the 0.25 rad edge.
* **The zero projection.** Before task 20b only a tilted guard could reach it, and task 8 measured the
  explicit return inert there. Since task 20b a vertical shot onto a flat guard reaches it too, and the
  return is load-bearing (`HoldGuard-guards.md` G-02, until A5 the projectile's G-12): with it deleted, `projectileGuardBlocks(guard, ±guardUp, pi)`
  returned `true` in the test build.
* **The pins** (`GroundAlignedProjectileBlockTest.cpp`, task 20b): a shot pitched ±30° (an along-slope
  launch) into a facing flat guard blocks, 16 of 16, where the 3-D angle (at least 0.5235984 rad) never
  did; the same shots into a flat guard turned 0.3 rad away are hits, 32 of 32, and at 0.2 rad blocks; a
  shot along a flat guard's up is a hit with no marker, and the predicate says "not blocked" even with a
  half angle of pi. Task 8's flat grid is re-stated as `FlatGuardBlocksInItsPlaneAndKeepsTodaysMarkerBits`:
  its outcome oracle is today's predicate on the shot's horizontal direction, all 1260 shots block (the 504
  pitched ±0.3 rad ones only in the plane), and every block marker keeps today's bits.

`projectileGuardBlocks` has no product caller but `brawlerGuard::respond` (`GuardSeam.h`), which the projectile
pass calls with a `brawlerGuard::Missile` (og-brawler-feature-separation task A5; until then the pass called it
directly, its only caller by task 8's grep over `Source/` and `Plugins/`). One test calls it directly
(`GroundAlignedProjectileBlockTest.cpp`, with a half angle of pi).

**Re-homed (og-brawler-feature-separation task A5, 2026-12-07).** Until A5 this section was
`BrawlerProjectileHitDetection-rationale.md` §1, with this id. It moved here verbatim after an R0 check of every
sentence against the tree. Five were made false or ambiguous by the move and are corrected in place: the half-angle
field (gone; the arc is `brawlerGuard::arcsOf().middle`), the predicate's caller (now `brawlerGuard::respond`), and
three guard ids that named the projectile's guards doc (G-06, G-09) or moved with this one (G-12, now G-02). The rest
(the operands' comments, the task-6 and task-5a pose notes, the guard's plane, the pins) still reads true. The section's
last paragraph, on the block marker, stayed in the projectile's doc: it is about the pass, not the predicate.

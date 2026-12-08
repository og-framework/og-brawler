<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `ProjectileMachine.h` — rationale

The projectile's part of the attack state machine: its eight hooks in `brawlerProjectile`, the held and motion
triggers, `launchHadouken` and the commitment. The **prohibitions** are in `ProjectileMachine-guards.md`; nothing here
is a fence. The machine's narrative of the Hadouken (the trigger, the sentinel, the held trigger, the repeat) stays in
`DAttackMachineSimulation-rationale.md` §6, which describes the machine as one; this file holds what the header's
tags point at, and the hook contract.

**Provenance.** og-brawler-feature-separation task A13 (2026-12-07) moved the projectile's per-attack pieces out of
`DAttackMachineSimulation.h` verbatim (`kHadoukenCommitmentSeconds`, `wantsHeldProjectile`, `wantsProjectile`,
`launchHadouken`). Task A14 (2026-12-08) added the hooks, took the radial's initial conditions out of `launchHadouken`, gave
the header this docs pair and re-homed its two derivations (§2 and §3, the machine rationale's §8.1 and §15).

⚠ **This file is not the source of truth for any VALUE.** Where it quotes a number, the code and the tests win.

---

## 1. The hooks

| hook | what it does | it was (A13) |
|---|---|---|
| `wantsStart(playerInput)` | `wantsProjectile`: the matcher's action id, or the held trigger | the `Idle` case's test |
| `start(…)` | `launchHadouken`; returns `true` | the `Idle` case's launch |
| `onOtherStarted()` | nothing: the projectile keeps no per-swing state | — |
| `whileAttacking(…)` | the held repeat: its own id active, the commitment over, the held trigger; returns whether it relaunched | the repeat branch of the exit `if` |
| `isBusy(state)` | its own id active and the commitment not over | `inHadoukenCommitment` |
| `chain()` | `false`: a projectile queues nothing | — |
| `cancel()` | nothing: a cancelled commitment leaves the shot in flight | — |
| `ownsAttackId(id)` | `kAttackIds.contains(id)`, the one id `kHadoukenSequenceSentinel` | `== kHadoukenSequenceSentinel` |

**What moved out of `launchHadouken`.** It used to write `kHadoukenSequenceSentinel` into the radial's initial
conditions too. That write is the radial's (`brawlerRadial::onOtherStarted`), and the core makes it right after a
projectile start or relaunch, on the same tick. Its position among the launch's writes changed: it is now after the
machine `State`'s and the projectile's. The radial's initial conditions are a different object that `launchHadouken`
neither reads nor logs, so the order is not observable (the machine differential compares every field every tick).

**Access.** `start` and `whileAttacking` take the projectile's `InitialConditions&` directly (they write the spawn
request), not the whole `Dependencies&`; the machine's `State&` (written), and the bindings and ground sample by const
reference. Nothing of the radial's: this header includes nothing from `Attacks/Radial/`. The move-magnitude epsilon the
held trigger reads is the core's (`Attack/MoveMagnitude.h`).

---

## 2. The Hadouken entry: no `+ 1` ∴D-01

<!-- header lines 674-679 -->
> [movement-sim task 84] WRITE SITE 2 of 3, and it has NO `+ 1`. There is no radial
> here -- the sentinel makes the weapon early-return -- so there is no Invalid arriving
> a tick late. The machine gates ITSELF on `m_timeInCurrentState < kHadoukenCommitment
> Seconds`, accumulating `+= dt` from the 0 assigned on the line above with the same
> `<` predicate swingTickCount replicates, and exits on the first tick the sum reaches
> the window.

Derivation. The machine resets `m_timeInCurrentState` to 0 on the trigger tick T. It adds `dt` at the
top of every later tick, and it holds `Attacking` while the sum is `< kHadoukenCommitmentSeconds`. So
it leaves on the first tick where the sum reaches the window, which is
`T + swingTickCount(kHadoukenCommitmentSeconds, dt)`. The radial set `currenSequenceId` to invalid on
tick T already (§6.2), so nothing arrives a tick late and there is nothing to add.
`DAttack.Integrate3.AttackEndTickMatchesTheFirstIdleTick` pins it (18 ticks at 60 Hz).
⚠ Since og-attackstatetransition-cleanup tasks 4 and 6 that is 45 ticks (§3); the derivation does
not depend on the length, and the case asserts the relation, not a count.

⚠ **Since og-attackstatetransition-cleanup task 1** the tagged statement is in `launchHadouken`, and
the repeat (§6.5) is the third route to it, after the matcher's trigger and the held trigger. The
derivation holds for the repeat unchanged: the repeat resets `m_timeInCurrentState` to 0 on its own
shot tick T, and the radial was already invalid on T (the sentinel never left). So the next shot, or
the exit, is on T + `swingTickCount(kHadoukenCommitmentSeconds, dt)`: the value written.
`DAttack.AttackTransitions.HeldBackAndAttack2RefiresProjectile` pins the write on every shot, and
`DAttack.AttackTransitions.ReleaseStopsFire` pins the exit after a repeat.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this section was `DAttackMachineSimulation-rationale.md`
§8.1, with this id. It moved here verbatim after an R0 check of every sentence against the tree; the only
corrections are the heading and the address of the commitment section (§15 there, §3 here). Section numbers
named without a file (§6.2, §6.5) are the machine rationale's. The tagged statement is still in `launchHadouken`,
and its three routes are now: `brawlerProjectile::start` from `Idle` (the matcher's trigger or the held trigger,
one `wantsStart`) and `brawlerProjectile::whileAttacking`, the repeat. The radial is still idle on the shot tick:
since A14 the core hands it the sentinel through `brawlerRadial::onOtherStarted` right after the start, on the
same tick, before the radial integrates. Both named cases exist and pass.

---

## 3. The Hadouken commitment is the punish window (og-attackstatetransition-cleanup tasks 4 and 6) ∴D-02

**The rulings.** A blocked projectile must not recoil its shooter (§7.2; guards §R, G-04). Instead
every shot locks its shooter long enough for a blocker close by to punish it (user, 2026-10-03,
task 4). Task 4 set `kHadoukenCommitmentSeconds` to 0.875 s (53 ticks), sized for a block at the 3 m edge
of swing reach. The user then shortened it to `0.74167f`, 45 ticks (user, 2026-10-04, task 6), so the
guaranteed punish now reaches a block within about 2 m. The cost: the rapid-fire stream (§6.5) fires
one shot per 45 ticks, about 1.33 per second (it was one per 18 ticks before task 4).

**Derivation.** The lock must outlast, from the shot tick, the projectile's flight to the blocker, plus
the blocker's reaction, its input delay and its swing up to the hit:

`commitment ticks ≥ k + D_in + r + f` = 24 + 6 + 10 + 5 = 45

* **k = 24**, swing start to first hit on a target the blocker aims at. Hit detection registers a
  target only while the weapon is in the authored segment that holds the target's direction, so k is
  the start time of the segment holding the aim (local angle 0), counted with `swingTickCount`. For
  the side swings (sequences 0 and 1) that segment starts at keyframe time 0.4 s: k = 24. For the
  forward swing (sequence 4) it starts at 0.3 s: k = 18. The slower side swing binds. Distance
  decides whether the swing reaches at all (0.9 to 3 m), never when it hits.
* **D_in = 6**, the input delay. An input captured on tick c is applied on c plus the larger of the
  session floor and the connection tier's delay (`ConnectionTierTable.h`, `ServerInputDelayQueue.h`).
  The shipped floor is `RelayDelayFloorTicks=6` in `Config/DefaultEngine.ini`, so every player's
  press lands 6 ticks late. It is a config value, not a sim constant: the pin names it as an
  assumption and does not read the config.
* **r = 10**, the reaction budget: 167 ms from seeing the block to pressing.
* **f = 5**, the flight to the farthest block the lock guarantees. The shot spawns 0.6 m ahead of its
  shooter and moves 8 m/s, 0.1333 m per tick. Its sphere (radius 0.4) meets the blocker's guard
  sphere (radius 0.4, 0.3 m above the capsule centre) roughly 0.64 to 0.775 m before the blocker's
  centre. So a block f ticks after the shot happens with the blocker at about
  0.6 + 0.1333·f + (0.64 to 0.775) m: for f = 5, 1.9 to 2.0 m.

The numbers k, D_in and the flight formula come from og-attackstatetransition-cleanup task 3's
research (its §5 and §6). r is the user's choice (task 3's option B: 40 ticks from the block). The
total, 45, is the user's (task 6). f = 5 is the lead's split of it, keeping k, D_in and r; the user
may revise it.

**Beyond 2 m the reaction budget shrinks.** Each tick of flight past 5 comes out of r: a side-swing
punish needs r ≤ 15 − f ticks, a forward-swing punish r ≤ 21 − f. At the 3 m edge of swing reach
(f = 13) that leaves 2 ticks for a side swing and 8 for a forward swing: possible only when the
blocker presses before it sees the block. Beyond about 3 m a blocker standing still cannot reach the
shooter, whatever the lock.

**The literal is a half tick.** 45 ticks exactly would be 45/60 = 0.75 s. A literal on a tick
boundary can come out one tick off under float accumulation: 0.3 = 18/60 gives 18 only because the
float sum overshoots. `0.74167f` is 44.5/60 to within a few microseconds and sits half a tick from
both neighbours, so `swingTickCount` returns 45 at `dt` = `1.f / 60.f` and at the engine's fixed step
0.016667. `DAttack.AttackTransitions.CommitmentIs45Ticks` pins it: one shot holds `Attacking` for
exactly 45 ticks at both `dt` values, its end tick is shot tick + 45, and the rapid-fire period is 45.

**The pin.** `DAttack.AttackTransitions.CommitmentLeavesThePunishWindow` computes k from the shipped
`StaticData` with no physics: for sequences 0, 1 and 4, the segment that holds local angle 0
(`DAttackRadialSequence::getAttackSegment`), its start keyframe's time
(`DAttackRadialSequence::getAttackPointTime`), counted with `swingTickCount`. It takes the slowest k
and checks the commitment against k + 6 + 10 + 5 at both `dt` values. It measures k = 24, 24 and 18.
The sum is met exactly (45 ≥ 45), with no slack: a commitment one tick shorter (`0.725f`, 44 ticks)
fails it, and so does a side-swing wind-up one tick longer. Retuning a swing's keyframes, or this
constant, re-runs the sum.

**What else the length drives.** The same constant is the D-01 end tick (§2), so the movement lock
of a shot lasts 45 ticks; the rapid-fire period (§6.5); and the exit to `Idle` after a single shot.

**Independent of the projectile lifetime.** `brawlerProjectileSimulation::StaticData::maxLifetime` is
0.875 s (a slot lives 53 ticks). One is how long the shooter is locked, the other how far the shot
flies. They are different values, and neither may be derived from the other. With the lock shorter
than the lifetime, two of a stream's shots are in flight at once for 8 ticks (§6.5).

**Range.** Only blocks within about 2 m are guaranteed punishable ("Beyond 2 m" above). Task 3's
research found blocks happening out to about 8 m, and put the eight blocks in its PIE logs at an
estimated 3.1 to 4.6 m. A blocker beyond swing reach cannot close the gap in time, and no reach fix
is planned (user, 2026-10-03).

**No combo after a projectile hit (user, 2026-10-04).** A point-blank projectile HIT does not leave
its shooter time to land a side swing before the target's 0.65 s stun (`m_projectileHitReaction`,
hand-authored) ends. Brawler-movement-simulation task 87 chose the 0.65 s for that combo, when the
lock was 0.3 s. The swing connects 19 ticks after the shooter goes `Idle`: with the shot on tick 1
and a lock of L ticks, on tick L + 20. The stun is over on tick 41, so the combo needs L ≤ 20. With
the 45-tick lock the shooter is `Idle` on tick 46 and its swing connects on tick 65, 24 ticks late
(measured by task 6 with the retired rig; with 53 ticks it was tick 73, 32 late). The user dropped
the combo under task 4 and kept the 0.65 s stun. The case that pinned the combo,
HitRouting.ProjectilePointBlankFollowUpWindow, lost its follow-up half; its shot-only half is now
`HitRouting.ProjectilePointBlankHitStunsOnce`. No test asserts that the combo is impossible: the two
numbers that rule it out are pinned absolutely instead
(`DAttack.AttackTransitions.CommitmentIs45Ticks`, and the 0.65 line in
`HitRouting.ProjectileHitStunsInPlace`). Bringing the combo back means re-choosing one of them.

**Re-homed (og-brawler-feature-separation task A14, 2026-12-08).** Until A14 this section was `DAttackMachineSimulation-rationale.md`
§15, with id D-03. It moved here verbatim after an R0 check; the only corrections are the heading and the
address of the D-01 derivation (§8.1 there, §2 here). Section numbers and guard ids named without a file (§6.5,
§7.2, guards §R G-04) are the machine docs'. Checked on this tree: the literal is `0.74167f`; the three pins
(`DAttack.AttackTransitions.CommitmentIs45Ticks`, `DAttack.AttackTransitions.CommitmentLeavesThePunishWindow`,
`HitRouting.ProjectileHitStunsInPlace`) and `HitRouting.ProjectilePointBlankHitStunsOnce` exist and pass;
`RelayDelayFloorTicks=6` is in `Config/DefaultEngine.ini`. The authored projectile values (speed, lifetime,
spawn offset, radii) are constructor arguments of `brawlerProjectileSimulation::StaticData`, unchanged by A13
and A14 (the field oracle's record is byte-identical), so the flight arithmetic was not re-derived.

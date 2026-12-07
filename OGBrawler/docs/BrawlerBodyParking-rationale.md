<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerBodyParking — rationale

Source: `OGBrawler/Attack/BrawlerBodyParking.h`. This file has no guards document: nothing in the header carries a `⛔`
tag. The two values are pinned by og-brawler-tests' `BrawlerStdTraitsTest.cpp` (§4).

## 1. What it is for

The header holds the two lengths of body parking, in og-simulation lengths (metres):

| name | value | what |
|---|---|---|
| `brawlerBodyParking::kParkHeight` | −1000 | the height a parked body is moved to (§2) |
| `brawlerBodyParking::kParkSnap` | 500 | the presenter's park snap, `-0.5f * kParkHeight` (§3) |

A parked body is a pooled body whose slot is not in use. It stays in the physics world and is moved far below the
playfield, instead of being destroyed and created again.

They are core vocabulary, so a binding or a host reads them without naming a feature. Until og-brawler-feature-separation
task A2, `kParkHeight` was declared in `brawlerProjectileSimulation`, and Unreal's Jolt binding
(`BrawlerJoltBindingUImpl::kParkSnap`) and the Std traits (`brawlerStdTraits::kParkSnap`) each computed the snap from it,
so both included the projectile's header and named the projectile. Since A2 both read `brawlerBodyParking::kParkSnap`.
The header names no feature and includes nothing.

## 2. The park height

`kParkHeight` is the up component of a parked body's position: `simFrame::withHeight` writes it into a zero vector, so
the other two components are zero, and the body's linear velocity is set to zero with it.

The only parked bodies today are the projectile pool's. `brawlerProjectileSimulation::kParkHeight` reads this value, and
the projectile simulation parks a slot's body when the projectile expires, when an opposing projectile cancels it, and
after it hits or is blocked. A spawn moves the body back into the arena.

## 3. The park snap

`kParkSnap` is `-0.5f * kParkHeight`, half the park depth: 500. Both hosts hand it to the presenter as
`PresentControls::parkSnap`:

* Unreal, through `BrawlerJoltBindingUImpl::kParkSnap`, which `UESimulationSession.h` passes to the present every frame
  (`UEPresentControls::fromConsoleVariables`);
* a Std host, through `BrawlerStdGame`'s `kParkSnap`, which it inherits from `BrawlerStdTraits` (`StdSessionHost.h` sets
  `controls.parkSnap` from it).

`blendRenderPoses` (`RenderInterpolation.h`) snaps a body to its newer pose, instead of blending it, when its two
bracketing positions lie farther apart than the snap distance. A body parked or unparked between two snapshots moves
about `|kParkHeight|`, so it is snapped, and it is not drawn sweeping between the arena and the park position.

The factor one half is not derived from anything else. The snap only has to lie between the largest step-to-step move of
a body in play and the park distance, and half the park distance does.

## 4. The checks

* og-brawler-tests' `BrawlerStdTraitsTest.cpp` pins the snap at compile time, twice: `static_assert(Traits::kParkSnap ==
  500.f)` (`:75`) and `STATIC_REQUIRE(StdGame::kParkSnap == 500.f)` (`:817`).
* Seen failing in task A2: with `kParkHeight` set to `-999.f`, the snap is 499.5 and both lines fail to compile. Unreal's
  binding reads the same constant: a scratch `static_assert` in `BrawlerJoltBindingUImpl.cpp` saw 499.5 in the same run.
* Neither pin reads `kParkHeight` directly: they see it through the snap.

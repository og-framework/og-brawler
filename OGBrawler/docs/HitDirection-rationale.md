<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `HitDirection.h` — rationale

Source: `OGBrawler/Attack/HitDirection.h`. This file has no guards document: nothing in the header carries a `⛔` tag.

**Provenance.** og-brawler-feature-separation task A11 (2026-12-07), hit routing's move step. The design is that
initiative's Revision 3, "Routing: one core system that names no weapon", in its workspace outside this repository.

## 1. What it is

`brawlerAttack::normalisedXY(v, fallback)` takes the ground-plane coordinates of `v` with `simFrame::planar(v)` and
returns them scaled to unit length. When their squared length is not greater than zero it returns `fallback` instead.

Until A11 it was the routing system's private static `normalisedXY`. A11 moved it here as a free function. Its body is
the routing system's text, dedented, so every caller gets the bits it got before.

## 2. Why it is a core header

Both weapons call it, and neither weapon's header includes the other's:

| caller | header |
|---|---|
| `brawlerRadial::attackerAimXY` | `RadialHitReport.h` |
| `brawlerRadial::directionAwayFromAttacker` | `RadialHitReport.h` |
| `brawlerRadial::routeMeleeHits`, for the `hitDirectionXY` of a melee hit | `RadialHitReport.h` |
| `brawlerProjectile::routeProjectileHits`, for the `hitDirectionXY` of a projectile hit | `ProjectileHitReport.h` |

The fallbacks they pass:
- `attackerAimXY` and the projectile pass the chart's forward, `(1, 0)`;
- `directionAwayFromAttacker` passes the attacker's aim, `attackerAimXY`;
- the melee hit passes the direction away from the attacker, `directionAwayFromAttacker`.

Each of the two emit headers declares `using brawlerAttack::normalisedXY;` inside its own namespace, so the moved calls
are spelled as they were in the routing system. The routing system itself no longer calls it.

## 3. Where its reasoning is

The routing system's rationale still describes it, because A12 re-homes that text: `BrawlerHitRoutingSystem-rationale.md`
§4.3 (why a NaN reaches the fallback) and §9 (why the ground-plane pick goes through `simFrame::planar`).

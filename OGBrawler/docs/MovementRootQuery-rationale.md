<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `MovementRootQuery.h` — rationale

Source: `OGBrawler/Movement/MovementRootQuery.h`. This file has no guards document: nothing in the header carries a `⛔`
tag.

**Provenance.** og-brawler-feature-separation task A6 (2026-12-07), the movement queries.

## 1. What it is

`brawlerMovement::rootTransformOf(bindings, physics)` returns `physics.getBodyTransform(bindings.capsuleBodyId)`: the
transform of the character's root body, the capsule the movement simulation moves. The projectile's launch in
`dAttackMachineSimulation::launchHadouken` takes its parent position from the translation of that transform; until A6 it
made the same read itself. The value is the same read through the same adapter, so it is bit-exact.

It is one of the movement queries (`MovementQueries-rationale.md`), declared here instead of in `MovementQueries.h`
because the attack machine calls it and `BrawlerMovementSimulation.h` includes the machine (`MovementQueries-rationale.md`
§4). This header includes only glm, og-simulation's compiler control and the character bindings. `MovementQueries.h`
includes it, so a caller of the queries sees this one too.

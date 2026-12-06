<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerInputCollection.h` — guards

Prohibitions with a tagged site in og-brawler's `OGBrawler/InputMapping/BrawlerInputCollection.h`. Ids are opaque, stable,
and retired rather than reused. The reasoning lives in `BrawlerInputCollection-rationale.md`.

**If this file and the source disagree, the source is authoritative and this file is stale.**

Both entries moved here from comments in Unreal's `OGBrawlerInputCollectionComponent.cpp` with og-brawler-bevy task 17a
(2026-12-02), when `buildPlayerInput` and `buildLatestVisualizationInput` moved down. Each keeps its shipped text in a
`>` block; only the names changed (the component's `*this` and its accessors are now `SampleReads` over the sample and the
routing settings).

---

## G-01 — the sim path's continuous fields come only from the shared reader

**Site:** the `const simulatableBrawler::ContinuousInputFields continuous = ...readContinuousInputFields(...)` statement in
`buildPlayerInput`.

**Was, in source** (above the same statement in the component's `buildPlayerInput`):

> Continuous fields via the shared core reader — the ONE source of truth, also used by
> buildLatestVisualizationInput(). Do not re-read the accessors directly here.

⛔ **Do not build `aimDirection`, `moveStick` or `moveDirectionWorld` here any other way**: not field by field from the
sample, not through `routeRawSticks` or `dInput::stickRouting::aimDirection` directly, and not with a second
`RoutingSettings`. `readContinuousInputFields` over `SampleReads{ sample, settings }` is the one read, and
`buildLatestVisualizationInput` makes the same call over the live sample.

**Consequence.** The render echo and the simulated input stop being the same arithmetic: the local character's drawn aim
can differ from the aim the simulation and the server receive, with no error. og-brawler's `BrawlerInputPackaging-guards.md`
G-04 guards the reader itself.

**Checked (2026-12-02).** `buildLatestVisualizationInput` calls `readContinuousInputFields(SampleReads{ live, settings })`;
`BrawlerInputPackaging.h`'s `readContinuousInputFields` reads `buildAimDirection`, `getMoveStick` and
`buildMoveDirectionWorld` from its source. `BrawlerInputCollectionTest.cpp`'s table compares both paths' bytes with the
pre-move component's.

**What breaks if the tag moves.** Nothing mechanical; the table test fails on any byte the change alters.

---

## G-02 — the render echo leaves every discrete field neutral and never runs the matcher

**Site:** the `return simulatableBrawler::makeVisualizationPlayerInput(...)` statement in `buildLatestVisualizationInput`.

**Was, in source** (in the component's `buildLatestVisualizationInput`):

> Continuous read shared with buildPlayerInput; visualization packer leaves every discrete
> field neutral. The motion matcher is deliberately not reachable from here — there is no
> step, no componentId and no manager in scope to run it with.
> [movement-sim task 14] holdGuard joined that neutral set and is deliberately NOT read
> here, even though getHoldGuard() is in scope and cheap: it is a discrete button, so the
> discrete-field-neutral rule (see the three-sources block in the header) applies, and a
> render-rate echo of a guard press would be a discrete edge leaking onto a cosmetic path.

⛔ **Do not pack this with `makeSimPlayerInput`, and do not read the sample's `leftAttack`, `rightAttack` or `holdGuard`
here, or call `resolveTriggeredActionId`.** The echo runs at render rate: many render frames share one previous tick,
so the matcher would misfire, and an attack or guard read here is a discrete edge on a cosmetic path.

**Consequence.** The local character's visualization shows attacks, guard roots or motion inputs the simulation never
received, or shows them several times per tick. The "three sources" section of Unreal's
`OGBrawlerInputCollectionComponent-rationale.md` says which input feeds what.

**Checked (2026-12-02).** `makeVisualizationPlayerInput` (`BrawlerInputPackaging.h`) takes only the continuous fields.
The sample is passed in, so its discrete fields are in reach: the prohibition is not compile-time.

**What breaks if the tag moves.** Nothing mechanical; the table test's visualization rows are all-neutral in the
discrete fields and would fail.

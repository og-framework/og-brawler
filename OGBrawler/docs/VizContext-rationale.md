<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `VizContext.h` — rationale

Source: `OGBrawler/Presentation/VizContext.h`. This file has no guards document: nothing in the header carries a `⛔`
tag.

**Provenance.** og-brawler-feature-separation task A27 (2026-12-08), the grouped draws. The design is that initiative's
Revision 3, §5.7 "Static data, input, presentation and the glue", in its workspace outside this repository.

## 1. What it is

`brawlerPresentation::VizContext` carries the per-frame inputs of `brawlerPresentation::visualizeBrawler` that any
feature's draws may read, and only those:

| member | what it is |
|---|---|
| `movementScheme` | `dAttackMachineSimulation::g_movementScheme`, read once per pass (`BrawlerPresentation-rationale.md` §3) |
| `options` | the host's `PresentationOptions` |
| `loggingFunctor` | the pass's logger |
| `vizPlayerInput` | the visualization input (`BrawlerPresentation-rationale.md` §4); `std::nullopt` when there is none |
| `deltaTime` | the frame's length |
| `tmpAimInput` | the aim the swing and target passes draw toward (`BrawlerPresentation-rationale.md` §6) |
| `rendererFunctorImpl` | the pass's renderer |

The pass builds it once per frame, after the visualization input. Every member is a value or a `const` reference, and
each feature's function takes the context by `const&`, so no feature writes through it.

## 2. What it does not carry

* **The session's doors.** `editVizQuery()` and `getVizReader()` count their calls in the Jolt host's diagnostics
  (`BrawlerPresentation-rationale.md` §2). The pass calls them in the arguments of the feature call that uses them, where
  and as often as before; a member would resolve them once for the frame.
* **State and static data.** Each feature's function takes its own state slices and its own static data as separate
  parameters, so it sees only its own (`BrawlerPresentation-rationale.md` §3).
* **The display clock.** Only the projectile reads it, so it is that call's parameter.

## 3. Why it is its own core header

The radial's and the projectile's presentation headers take the context, and `BrawlerPresentation.h` includes both, so
they cannot get the type from `BrawlerPresentation.h` (`PresentationOptions-rationale.md` §2 has the same reason). The
header names the visualization input by its own type, `simulatableBrawler::SyncedPlayerInput`
(`BrawlerSyncedPlayerInput.h`; `simulatableBrawler::PlayerInput` is an alias of it), so that a feature's presentation
header does not include `SimulatableBrawlerTypes.h`.

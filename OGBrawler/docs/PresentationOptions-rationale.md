<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `PresentationOptions.h` — rationale

Source: `OGBrawler/Presentation/PresentationOptions.h`. This file has no guards document: nothing in the header carries a
`⛔` tag.

**Provenance.** og-brawler-feature-separation task A17 (2026-12-08), presentation's move step. The design is that
initiative's Revision 3, §5.7 "Static data, input, presentation and the glue", in its workspace outside this repository.

## 1. What it is

The host's switches for the per-frame visualization pass, `brawlerPresentation::visualizeBrawler`:

* `PresentationOptions::movementVisualization` turns the movement debug pass on (guard G-03 in
  `BrawlerPresentation-guards.md`).
* `PresentationOptions::legacyEnemyRangeArcs` is read by the target pass, `brawlerRadial::visualizeTargets`, from the
  viz context (`VizContext-rationale.md`).
* `PresentationOptions::facing` is the facing rule, a `FacingRule`. Its default is `kDefaultFacingRule`, which is
  `FacingRule::LegacyForward`.

Until A17 these three declarations sat at the top of `BrawlerPresentation.h`. A17 moved them here verbatim.

## 2. Why it is its own core header

`BrawlerPresentation.h` includes the radial's `RadialPresentation.h`, and the radial's functions there take the viz
context, which holds the options (`VizContext.h`, since og-brawler-feature-separation task A27). So the radial header
needs the type before `BrawlerPresentation.h` declares anything. It cannot include `BrawlerPresentation.h` back: that
header is still open when the radial header is read, so the second include is skipped and the type is not declared yet.
So the type is in this header, which `BrawlerPresentation.h` and `VizContext.h` include.

## 3. Where its reasoning is

The facing rule's reasoning stays with the pass that applies it, in `BrawlerPresentation-rationale.md` §6.

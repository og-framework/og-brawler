<!-- SPDX-License-Identifier: BUSL-1.1 -->
# VizPalette — rationale

Source: `OGBrawler/Presentation/VizPalette.h`. This file has no guards document: nothing in the header carries a `⛔`
tag. The rules a wrong edit could break are `static_assert`s in the header, and og-brawler-tests'
`PresentationPaletteTest.cpp` pins every value. **The header is the source of truth for every value**; the tables
below record where each value came from.

## 1. What it is for

The brawler's presentation colours, engine-free, so that every host draws the same ones (og-brawler-bevy task 33,
2026-12-01, the first step of moving the brawler's presentation into og-brawler). Two tables, each tagged by its
colour space:

* `kVizColors`: the 15 colours of the debug visualizations, as sRGB 8-bit values (`Srgb8Color`). A visualization
  names a colour by its index, its colour id (for example `dAttackVisualizationUtils::kAttackDirectionColorId`, 14).
* `kBrawlerPalette`: the 10 brawler tints, as linear floats (`LinearColor`). A brawler wears entry
  `tintIndexFor(id)` of it.

Until task 33 the first table was the `switch` of `idToColor` in Unreal's `DAttackCircularVisualizationUImpl.cpp`,
and the second was `kBrawlerPalette` in Unreal's `OGBrawlerUECharacter.cpp`, with paletteIndexFor (now
`tintIndexFor`) and the four `static_assert`s. Both moved without a value changing: Unreal's `idToColor` and
`AOGBrawlerUECharacter::GetBrawlerColor` now read these tables through `vizPaletteUImpl`
(`Source/OGBrawlerUnreal/VizPaletteUImpl.h`), and a low-level test compares them with the code they replaced (§6).

A third colour table, the HUD inks (`ScoreboardInk`, `ControlsHudInk`, the input-history bars), was already in
og-brawler and stays where it is.

## 2. The colour space is in the type

`Srgb8Color` and `LinearColor` are two types, and neither converts to the other. Each carries its space as
`kSpace` (`ColorSpace::Srgb`, `ColorSpace::Linear`), for a host that hands the values on (a C interface, for
example). The point is that a host converts each table once, with the conversion that matches its space:

* Unreal: an `Srgb8Color` becomes an `FColor` channel for channel, and a `LinearColor` becomes an `FLinearColor`
  channel for channel. Unreal's `FLinearColor(const FColor&)` constructor is **not** a channel copy: it treats the
  `FColor` as sRGB and converts it to linear (through the engine's sRGBToLinearTable), so routing a tint through `FColor` would change
  it.
* Another host reads the same two tables and converts them the same way: sRGB bytes as sRGB, linear floats as
  linear. The Bevy host is planned to (og-brawler-bevy task 16).

Measured on Unreal (task 33's screenshots): the scoreboard swatch of the first brawler, tint 0 (0.90, 0.20, 0.20),
reaches the screen as sRGB (243, 124, 124), which is that linear colour encoded as sRGB.

Alpha is not part of either table's meaning. Every entry is opaque (`a` 255 or 1.0); a visualization that draws
translucently passes its alpha per call (the renderer's `drawMesh` takes it), and Unreal's renderer replaces the
colour's alpha with it.

## 3. The 15 visualization colours

Each entry equals the Unreal `FColor` that `idToColor` returned for that id before task 33. The source lines are
Unreal Engine 5.6.1's Engine/Source/Runtime/Core/Private/Math/Color.cpp, and the colour-id column is the
pre-move `switch` in `Source/OGBrawlerUnreal/DAttackCircularVisualizationUImpl.cpp` at og-brawler-unreal
`b2e5272`.

| id | sRGB | Unreal before task 33 | defined at |
|---|---|---|---|
| 0 | 255, 0, 0 | `FColor::Red` | Color.cpp line 29 |
| 1 | 0, 255, 0 | `FColor::Green` | Color.cpp line 30 |
| 2 | 0, 0, 255 | `FColor::Blue` | Color.cpp line 31 |
| 3 | 255, 255, 0 | `FColor::Yellow` | Color.cpp line 32 |
| 4 | 0, 255, 255 | `FColor::Cyan` | Color.cpp line 33 |
| 5 | 255, 0, 255 | `FColor::Magenta` | Color.cpp line 34 |
| 6 | 243, 156, 18 | `FColor::Orange` | Color.cpp line 35 |
| 7 | 169, 7, 228 | `FColor::Purple` | Color.cpp line 36 |
| 8 | 26, 188, 156 | `FColor::Turquoise` | Color.cpp line 37 |
| 9 | 46, 204, 113 | `FColor::Emerald` | Color.cpp line 39 |
| 10 | 189, 195, 199 | `FColor::Silver` | Color.cpp line 38 |
| 11 | 189, 195, 199 | `FColor::Silver` | Color.cpp line 38 |
| 12 | 255, 255, 255 | `FColor::White` | Color.cpp line 26 |
| 13 | 0, 0, 0 | `FColor::Black` | Color.cpp line 27 |
| 14 | 249, 205, 9 | `FColor(249, 205, 9)`, amber | DAttackCircularVisualizationUImpl.cpp line 43 |
| 15 and up | 0, 0, 0 | the `default:` branch, `FColor::Black` | DAttackCircularVisualizationUImpl.cpp line 45 |

* Ids 10 and 11 are the same colour, and so are 13 and the fallback. That is how Unreal had them; the move keeps it.
* **Amber (14)** is the channel midpoint of Orange (243, 156, 18) and Yellow (255, 255, 0), rounded down:
  (243 + 255) / 2 = 249, (156 + 255) / 2 = 205.5 → 205, (18 + 0) / 2 = 9. It is the one hue for "an attack is going
  this way" (`dAttackVisualizationUtils::kAttackDirectionColorId`).
* **An id past the table** draws opaque black (`kVizColorFallback`), as Unreal's `default:` branch did.
* Which visualization uses which id is the visualizations' business, not this table's. The movement visualization
  alone allocates 13 of the 15 (the palette block of `BrawlerMovementVisualization.h`).

## 4. The 10 tints and `tintIndexFor`

The ten linear tints moved from `OGBrawlerUECharacter.cpp` unchanged, bit for bit (task 33's test compares the bits).
They are hand-picked; `Source/OGBrawlerUnreal/docs/ScoreboardDisplay-rationale.md` says why the board must not
transform them.

`tintIndexFor(id)` is `(toStorageKey(id) - 1) % kBrawlerPaletteCount`: sim id 1 wears entry 0, id 10 entry 9, and
id 11 wraps to entry 0. Every peer computes it from the replicated sim id (`OGBrawlerUECharacter-rationale.md` §5).
The four `static_assert`s moved with it, their messages unchanged:

* the palette has at least `brawlerScoreboardVisualization::kScoreboardMaxRows` entries, so two rows of the
  ring-out scoreboard never show the same swatch;
* ids 1, 10 and 11 map to entries 0, 9 and 0.

`tintIndexFor(SimCharacterId::None)` is 5: `0 - 1` wraps to the largest `unsigned int`, and that modulo 10 is 5, a
real colour. The table has no "no id" entry; a caller decides what an unassigned brawler wears. Unreal's
`vizPaletteUImpl::brawlerColor` returns white for `None` and never calls `tintIndexFor` with it.

## 5. Checked by the visualization lint

`tools/lint/visualization_hitbox_isolation.ps1` scans every `.h` and `.cpp` under `Presentation/`, whatever its
name, so this header and every presentation file tasks 34 and 35 add there are covered. Outside that folder it
goes by file name: task 33 added the globs `VizPalette*`, `*Presentation*`, `VizDrawList*` and
`HumanoidTessellation*`, and Unreal's `VizPaletteUImpl.h` is scanned because its name matches `VizPalette*`. None
of these files may include a hit-resolution header. See `VISUALIZATION_DISCIPLINE.md` §4.

## 6. Tests

og-brawler-tests `PresentationPaletteTest.cpp` (`[CharacterViz][VizPalette]`):

* `VizPalette.TheFifteenVizColorsAreUnrealsIdToColorConstants`: each entry against the table in §3.
* `VizPalette.AnIdPastTheTableDrawsOpaqueBlack`: ids 15, 16, 255, 1000 and the largest `unsigned int`.
* `VizPalette.TheTenTintsAreTheCharacterFilesPaletteBitForBit`: each tint's four channels, by their bits.
* `VizPalette.TintIndexForWrapsTheSimIdOverTheTenTints`: sim ids 1 to 25, and `None` → 5.
* `VizPalette.UnrealReturnsThePreMoveColorForEveryIdAndSimId` (Unreal builds only): `vizPaletteUImpl::vizColor`
  for colour ids 0 to 15 and `vizPaletteUImpl::brawlerColor` for sim ids 0 to 11, against a copy of the code they
  replaced, through Unreal's real `FColor` constants.

Seen failing (task 33): one channel of one colour off by one (Orange's green, 156 → 157) fails the first and the
last case at id 6; one tint two ulps off (entry 3's green, 0.75 → 0.7500001) fails the third case and the last at sim id 4.

<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: AHUD::GetTextSize -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
<!-- lint-external-ref: AHUD::DrawText -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
# `HudDrawList.h` — guards

Prohibitions with a tagged site in og-brawler's `OGBrawler/Presentation/HudDrawList.h`. Ids are opaque, stable, and
retired rather than reused. The reasoning lives in `HudDrawList-rationale.md`.

**If this file and the source disagree, the source is authoritative and this file is stale.**

Every entry moved here from Unreal with og-brawler-bevy task 37a (2026-12-03), when the code it guards moved. Unreal's
`Source/OGBrawlerUnreal/OGBrawlerUEHUD.cpp` is still in the old comment convention, so each entry's source is a comment,
quoted in its `>` block as shipped at pin point 17 (`8094d42`). The quote keeps Unreal's names: `this method` is now the
builder named under **Site**, `DrawText` / `DrawRect` are `list.text` / `list.rect`, `GetTextSize` is `measure.size`, and
`GetSmallFont()` is the font `kHudSmallFont` stands for. Nothing else changed.

---

## G-01 — the scoreboard is placed by the pure header, on the rows that exist

**Site:** the `placedScoreboardLayout(...)` call in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ THE BOARD IS FLUSH RIGHT AND VERTICALLY CENTRED ON ITS DRAWN HEIGHT, and none of
>   that is decided here -- `rowCount` is in the signature precisely because the
>   centring is on the rows that exist, not on the eight a full board reserves.

**Consequence.** Passing `kScoreboardMaxRows` (or a drawn count computed here) centres a short board on eight rows' height,
and placing it here forks the geometry from the pure header that og-brawler-tests pins.

**Checked (2026-12-03).** `placedScoreboardLayout` takes `rowCount`, centres on `scoreboardHeight(placed,
scoreboardDrawnRowCount(placed, rowCount))` and flushes right with `scoreboardRightFlushOriginX`;
`kScoreboardMaxRows = 8u` (`BrawlerScoreboardVisualization.h`).

## G-02 — a fully transparent scoreboard backdrop is not drawn

**Site:** the `if (backgroundAlpha > 0.f)` around the scoreboard's backdrop rect in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ A FULLY TRANSPARENT BACKDROP IS NOT DRAWN. Zero is the shipped default, and an
>   invisible rectangle is still a canvas call on every frame the board is up.

**Consequence.** Without the branch every frame gains one invisible rect, Unreal's HUD calls stop matching the recorded
ones (task 62's replay fails on every frame), and the draw-list hashes in og-brawler-tests change.

**Checked (2026-12-03).** `kScoreboardDefaultBackgroundAlpha = 0.0f` (`BrawlerScoreboardVisualization.h`).

## G-03 — the row ink is keyed on a bool, through the pure selector

**Site:** `scoreboardRowInk(row.isDead)` in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ KEYED ON A BOOL, and the selector is the pure header's. This method names no
>   colour of its own, which is what keeps the board outside
>   `palette_legend_lint.ps1`'s enum-keyed-palette scope.

**Checked (2026-12-03).** `scoreboardRowInk(bool isDead)` (`BrawlerScoreboardVisualization.h`). `HudDrawList.h` holds no
colour literal; every ink comes from a pure header. `palette_legend_lint.ps1` reads the three input-history headers it
names (`BrawlerInputHistoryVisualization*.h`) and not this file.

## G-04 — the scoreboard's text scale reaches every measure and every text

**Site:** the score's `measure.size(...)` in `appendScoreboard` (the first of the row's measures).

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ `layout.textScale` REACHES EVERY DrawText AND EVERY GetTextSize BELOW.
>   `GetSmallFont()` is fixed-size, so a scale that reached only the geometry would
>   give a bigger box holding the same tiny glyphs -- and a measure that omitted it
>   would place each right-aligned column further out of alignment the larger the
>   board got, which is invisible at the default scale most runs use.

**Checked (2026-12-03).** Both `measure.size` and both `list.text` calls in the row loop take `layout.textScale`. The
`TextMeasure` concept and `HudDrawList::text` both require the scale (no default), unlike `AHUD::GetTextSize` and
`AHUD::DrawText` (`Scale=1.f`, in UE 5.6's HUD.h), so it cannot be omitted, only passed wrong.

## G-05 — the swatch is the row's own colour, independent of `isDead`

**Site:** `scoreboardRowSwatch(row)` in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ THE COLOUR IS THE ROW'S OWN, THROUGH THE PURE SELECTOR, and the selector is
>   deliberately independent of `row.isDead`: a dead fighter's swatch is its full
>   tint, because a row is most in need of identifying while its owner is counting
>   down. Status is carried by the text ink above and by column three below -- two
>   cues, neither of them the identity channel. The argument is written out at
>   `scoreboardRowSwatch`.

**Checked (2026-12-03).** `scoreboardRowSwatch(const ScoreboardRow& row)` returns `row.swatch`
(`BrawlerScoreboardVisualization.h`).

## G-06 — the swatch rectangle's four numbers are the pure header's

**Site:** `scoreboardSwatchRect(layout, slot)` in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ EVERY ONE OF THESE FOUR NUMBERS IS THE PURE HEADER'S. This method computes no
>   geometry, here least of all: the swatch's height is derived from the row height
>   and the inset, and deriving it here would be the only arithmetic in the file.

**Checked (2026-12-03).** `scoreboardSwatchRect` sets `x`, `y`, `width` and `height = layout.rowHeight - 2.f *
layout.swatchInsetY` (`BrawlerScoreboardVisualization.h`). The builders' own arithmetic is the measured-text placement
listed in `HudDrawList-rationale.md` §3.

## G-07 — the countdown is gated on the level, through the pure predicate

**Site:** `if (scoreboardRowDrawsCountdown(row))` in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⛔ GATED ON THE LEVEL, THROUGH THE PURE PREDICATE, never on the countdown being
>   non-zero: `ticksUntilRespawn` is stale by construction for a living fighter.

**Consequence.** Seen in og-brawler-tests: gating on `row.ticksUntilRespawn != 0u` fails
`HudDrawList.TheScoreboardIsThePreMoveHudsCallSequence` (task 37a's poison "countdownOnTicks").

**Checked (2026-12-03).** `scoreboardRowDrawsCountdown(row)` returns `row.isDead` (`BrawlerScoreboardVisualization.h`).

## G-08 — the countdown's word is not decoration

**Site:** the `"OUT "` string in `appendScoreboard`.

**Moved from** `AOGBrawlerUEHUD::drawScoreboard`:

> ⚠ THE WORD IS NOT DECORATION. Columns two and three are both right-aligned
>   integers, so a bare number here would be indistinguishable from a score
>   that had simply moved right. `OUT` says which quantity this is.

## G-09 — a fully transparent controls backdrop is not drawn

**Site:** the `backdropColor` declaration in `appendControlsHud` (both backdrop rects, the indicator's and the legend's,
use it under `if (backgroundAlpha > 0.f)`).

**Moved from** `AOGBrawlerUEHUD::drawControlsHud`:

> ⛔ A FULLY TRANSPARENT BACKDROP IS NOT DRAWN, as on the scoreboard.

**Consequence.** As G-02. Seen in og-brawler-tests: drawing at alpha 0 too fails
`HudDrawList.TheControlsHudIsThePreMoveHudsCallSequence` (task 37a's poison "backdropAtZero").

**Checked (2026-12-03).** The controls HUD's shipped default is `kControlsHudDefaultBackgroundAlpha = 0.4f`
(`BrawlerControlsHud.h`), so the branch matters when a player sets `OGBrawler.ControlsHudAlpha` to 0.

## G-10 — the controls HUD's text scale reaches every measure and every text

**Site:** the `paddedRightEdge` lambda in `appendControlsHud` (every measure goes through it).

**Moved from** `AOGBrawlerUEHUD::drawControlsHud`:

> ⛔ `layout.textScale` REACHES EVERY DrawText AND EVERY GetTextSize BELOW -- the small
>   font is fixed-size, so a measure without it would size the backdrop for tiny text.

**Checked (2026-12-03).** The lambda and all four `list.text` calls in `appendControlsHud` take `layout.textScale`; see
G-04 for why the scale cannot be omitted.

## G-11 — the join screen's rectangles, inks and strings are the pure header's

**Site:** the `appendJoinScreen` template.

**Moved from** the comment on `AOGBrawlerUEHUD::drawJoinScreen` (which now carries a shortened copy in Unreal's old
convention):

> ⛔ EVERY RECTANGLE, INK AND STRING IS THE PURE HEADER'S. This method turns a placed
>   layout and the model's state into canvas calls, and decides no geometry of its own
>   beyond centring a label in the button and sizing the caret from the measured text.

**Checked (2026-12-03).** `appendJoinScreen` reads `placedJoinScreenLayout`, the model and the `kJoinScreen*` inks and
strings from `BrawlerJoinScreen.h`. Its own arithmetic is the button label's centring, the caret's offset and width (at
least 1 px), the focus bar's width (half the text inset) and the "This PC" label's join; `HudDrawList-rationale.md` §3.

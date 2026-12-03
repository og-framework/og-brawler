<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: AHUD::GetTextSize -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
<!-- lint-external-ref: AHUD::DrawText -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
<!-- lint-external-ref: AHUD::DrawRect -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
<!-- lint-external-ref: AHUD::DrawLine -- Unreal Engine 5.6 method (HUD.h), outside every scan root -->
# `HudDrawList.h` — rationale

og-brawler's `OGBrawler/Presentation/HudDrawList.h` lays out the match HUD (the scoreboard, the controls HUD, the
local-player notice, the local co-op hint) and the join screen as a list of draw commands, engine-free, so Unreal and
the Bevy client draw the same HUD from the same code. Prohibitions are in `HudDrawList-guards.md`.

Made by og-brawler-bevy task 37a (2026-12-03). Before it, the same layout code lived in Unreal's
`Source/OGBrawlerUnreal/OGBrawlerUEHUD.cpp`, as canvas calls; the builders here are that code transcribed, and Unreal
now draws from the list (§5). Unreal's HUD calls are the same before and after (§7).

---

## 1. The draw list

A `hudDrawList::HudDrawList` holds three kinds of command in one order:

| command | fields | Unreal draws it with |
|---|---|---|
| `HudRect` | `x`, `y`, `width`, `height`, `color` | `AHUD::DrawRect` |
| `HudLine` | `startX`, `startY`, `endX`, `endY`, `thickness`, `color` | `AHUD::DrawLine` |
| `HudText` | `x`, `y`, `scale`, `color`, `font`, and the text as an offset and a length into one byte buffer | `AHUD::DrawText` |

`commands()` is the draw order: each `HudCommand` is a kind and an index into `rects()`, `lines()` or `texts()`. The text
bytes are UTF-8, all in `textBytes()`; `textOf(text)` gives one run's bytes. Positions and sizes are canvas pixels, the
origin top-left, as Unreal's canvas uses them. A colour is a `HudColor`, four linear floats (16 bytes, asserted).

The list is plain data on purpose: the C ABI that task 37b adds can hand the four arrays and the byte buffer across
unchanged, and the hash (§6) can be computed on either side of it.

**Fonts.** A text run names its font by number. `kHudSmallFont` (0) is the only one used: it stands for Unreal's
`GetSmallFont()`, the engine's fixed-size small font. A host maps the number to its own font.

**Drawing it.** `drawCommand(list, index, draw)` calls `draw.rect(rect)`, `draw.line(line)` or `draw.text(text, bytes)`
for one command; `replay(list, draw)` does that for every command in order. `draw` is any type with those three member
functions.

Lines are part of the list because the in-world HUD panels use them, but no builder in this file appends one yet: the
input-history panel still draws itself (§8).

## 2. `TextMeasure`

The builders need text sizes: the scoreboard's numbers are right-aligned, the controls HUD's backdrop is as wide as its
widest line, the banners are centred, and the join screen's caret sits after the measured text. A measure is the host's,
because only the host knows its font.

`TextMeasure` is a concept, not a virtual interface: any type with a const member
`size(std::string_view text, std::uint32_t font, float scale)` returning a `glm::vec2` (width, height in canvas pixels).
The builders are templates on it, so there is no virtual call and no allocation, and the arguments are plain values a C
callback can take in task 37b (a text pointer and length, a font number, a float; two floats back).

The scale is a required argument, with no default. Unreal's `AHUD::GetTextSize` and `AHUD::DrawText` default it to 1,
and a missed scale there gave tiny text in a scaled box (`HudDrawList-guards.md` G-04, G-10).

**Unreal's model.** `AOGBrawlerUEHUD::HudTextMeasure` calls `AHUD::GetTextSize` with the text converted from UTF-8, the
small font and the scale, and returns the width and height. It is the call the old code made, with the same arguments,
so every measured width is the same.

**The test model.** og-brawler-tests uses a fixed-advance measure (7 px a byte, 13 px a line, both times the scale), so
the pinned hashes do not depend on any font.

## 3. The builders

Each builder appends one part of the HUD to a list, measuring through the `TextMeasure` it is given. They are the old
Unreal methods transcribed: the same measures, in the same order, the same commands, in the same order, with the same
arithmetic. The layouts, inks and strings come from the pure headers (`BrawlerScoreboardVisualization.h`,
`BrawlerControlsHud.h`, `BrawlerJoinScreen.h`).

The only arithmetic of their own is placing measured text: the scoreboard's right-aligned columns, the controls HUD's
backdrop widths, the banners' centring and padding, and on the join screen the button label's centring, the caret's
offset and width (at least 1 px), the focus bar's width (half the text inset) and the "This PC" row's label.

### 3.1 `appendScoreboard`

* **Placement is one call.** `placedScoreboardLayout` takes the scale and the row count together, so the scale cannot
  be applied after the placement: the layout arrives already scaled and already placed against this frame's canvas.
* **The backdrop** is drawn only when its alpha is above zero (`HudDrawList-guards.md` G-02).
* **Column 1, the swatch** (ringout task 10): the fighter's colour as a filled rect, where the raw id used to be drawn
  as text. Unlike columns two and three it needs no font and no measure.
* **The character id is not drawn**, but it has not left the row: it is still the key Unreal's gather joins the row on
  and the key the rows are ordered by, so two peers show the same player in the same row.
* **Column 2, the score**, is placed by its right edge (`scoreRightX` minus the measured width), so a column of two- and
  three-digit scores stays a column instead of jittering.
* **Column 3, the respawn countdown**, appears only while the fighter is out (`HudDrawList-guards.md` G-07), as
  `OUT <ticks>`, right-aligned the same way.

### 3.2 `appendControlsHud`

* The origin stays top-left; every length and the text scale arrive already scaled (`scaledControlsHudLayout`).
* **The indicator.** Every column is measured first, so the backdrop goes under the text. Collapsed (help closed, the
  default) the model leaves every label and state empty, so only the keys column is measured and drawn and the backdrop
  starts from the compact width; expanded, it starts from the full panel width (`indicatorPanelWidth`). The measured
  widths can only widen the backdrop, never move a column.
* **The legend** follows below the indicator, only while it is open (an empty list means closed). An empty line is the
  model's section break: it keeps its slot and draws nothing.
* The model's strings are 7-bit ASCII, pinned by og-brawler-tests' `BrawlerControlsHudTest.cpp` (`isSevenBitAscii`). Unreal used to
  convert them with `ANSI_TO_TCHAR`, and now with the UTF-8 conversion every list text goes through; for 7-bit ASCII the
  two are the same.

### 3.3 `appendJoinScreen`

The join screen from a `JoinScreenModel`: the panel, the title and build label, the recent-address list with a focus
bar at the focused row's left edge (so the focused row reads without colour alone), the address field with the caret
while the field has focus and accepts input, the Join button with its label centred, the status lines and the co-op
hint. The layout is `placedJoinScreenLayout`, for the entries that exist.

### 3.4 The banners: `appendLocalPlayerNotice` and `appendLocalCoopHint`

One text centred horizontally on a padded backdrop (`appendBanner`). The banner is sized like the join screen: the same
scale (Unreal's `OGBrawler.JoinScreenScale`) times the canvas height over the join screen's 720-pixel reference
(`kJoinScreenReferenceCanvasHeight`), with 8 px of padding at that scale (`kBannerPaddingPixels`).

* **The local-player notice** (the cap notice, or the full-session notice, from `BrawlerJoinScreen.h`'s texts): focus
  ink, its top at 0.12 of the canvas height. Unreal draws it while `localPlayerLimitNoticeVisible` holds (4 s after a
  refused join, `kLocalPlayerLimitNoticeSeconds`).
* **The co-op hint** (`localCoopHintText`): dim ink, its top at 0.88 of the canvas height. Unreal shows that text only
  on the join screen (§3.3); the in-match banner is for the Bevy client, and Unreal does not call it.

## 4. `MatchHud`: the whole match HUD in one call

`appendMatchHud(list, measure, hud)` appends whichever parts a `MatchHud` holds, in Unreal's order: the scoreboard, the
controls HUD, the local-player notice, the co-op hint. Each part is optional; the canvas size and the join-screen scale
are shared. The Bevy client builds one `MatchHud` a frame; og-brawler-tests pins its scripted states with it (§6).

Unreal does not call `appendMatchHud`: its four parts are drawn from four different places in `DrawHUD` (§5).

## 5. How Unreal draws from it

`AOGBrawlerUEHUD::drawScoreboard`, `drawControlsHud`, `drawJoinScreen` and `drawLocalPlayerLimitNotice` keep their
guards and their gathers. Each builds a list with one builder and draws it at once with `AOGBrawlerUEHUD::drawHudList`,
which turns each command into the `AHUD` call the old code made (`AOGBrawlerUEHUD::HudCanvasDraw`).

**The measure order.** The old code measured and drew interleaved (measure the score, draw it, measure the countdown,
draw it), and task 62's presentation recorder records the measures (`HM`) between the draws. To keep the recorded
sequence the same, `HudTextMeasure` notes, when recording, how many commands the list held when each measure was made,
and `drawHudList` writes those `HM` records just before drawing that command. The measures themselves are made while
the list is built, in the old order, so the HUD's calls into the engine are the same calls in the same order.

## 6. The hash and the pinned states

`hashOf(list)` is FNV-1a over 64 bits (`HudHash`) of a fixed serialization: the command count, then for each command its
kind and its fields in the order of §1, every float by its bit pattern, every integer little-endian, then the text's
length and bytes. Two lists hash the same only if every command is the same to the bit, in the same order.

og-brawler-tests' `HudDrawListTest.cpp` pins the command count, the list hash and a hash of the measure calls for five
scripted `MatchHud` states with the fixed-advance measure: one player, two local players (one out, with its countdown,
on the shared camera), four players with the cap notice, three players with the full-session notice, and a 1920×1080
canvas with the legend open and both panels scaled. Moving one rect by 1 px changes the hash.

A host that recomputes these hashes must compute the layout floats the same way. In particular, a compiler that fuses
`a * b + c` into one fused multiply-add rounds once instead of twice and can change a bit; compile the layout without
floating-point contraction (for clang, `-ffp-contract=off`).

## 7. Equivalence with the old Unreal code

* **In og-brawler-tests**, engine-free copies of the old Unreal methods (made from the code at pin point 17) and the new
  builders run over a matrix of states, canvases, scales and alphas; their measure and draw sequences are compared call
  by call, every float to the bit.
* **In Unreal**, task 62's presentation recorder and replay: sessions recorded with the new build replay at zero
  failures against the replay's own transcription of the old HUD code, `HM` records included, for all four parts: the
  scoreboard, the controls HUD and the notice from windowed match sessions, the join screen from front-end sessions
  (its section records the model's view, `PresentationRecordUImpl.h`'s `JoinScreenView`).

## 8. What is not here

* **The input-history panel** (`InputHistoryVisualizationUImpl`) still makes its own canvas calls. It draws per local
  player in the world, from Unreal-only state, and the Bevy client has no such panel yet.
* **Where the scores come from.** The builders take finished `ScoreboardRow`s. Unreal's gather
  (`scoreboardVisualizationUImpl::gatherScoreboardRows`) is unchanged. A host that reads the authority presentation
  slice fills the same rows.

<!-- SPDX-License-Identifier: BUSL-1.1 -->
# VizDrawList — rationale

Source: `OGBrawler/Presentation/VizDrawList.h`. This file has no guards document: nothing in the header carries a `⛔`
tag. The rules a wrong edit could break are pinned by og-brawler-tests' `PresentationDrawListTest.cpp` (each seen to
fail, §8) and by one `static_assert` (the arc's segment count).

## 1. What it is for

A host that is not Unreal cannot call `DrawDebugLine`. `VizDrawList` records a frame of the visualizations as data, in
the sim frame and metres, so such a host (the Bevy host first, og-brawler-bevy task 19) draws the same primitives Unreal
draws (og-brawler-bevy task 35, 2026-12-01; research R2 §4).

`DrawListRenderer` is one more functor over the seven-op seam the visualizations already draw through (Unreal's
`DAttackRendererFunctorUImpl`, the tests' recording renderers). So the six visualizations did not change: a host hands
`brawlerPresentation::visualizeBrawler` a `DrawListRenderer` where Unreal hands it its own functor. Unreal does not use
the list.

## 2. The records

A frame is a stream of `VizCommand`s in submission order: the op, the owner (the brawler's storage key) and an index into
the op's table.

| op | table | what it keeps |
|---|---|---|
| `VizOp::Line` | `lines()` | both ends, the thickness (metres), the colour id and the colour |
| `VizOp::CircleArc` | `arcs()`, and `kArcSegments` entries of `lines()` | the call's arguments, and the arc as lines (§3) |
| `VizOp::Triangle` | `batches()`, 3 `vertices()`, 3 `indices()` | the corners in call order, the colour id and the colour |
| `VizOp::Mesh` | `batches()`, `vertices()`, `indices()` | the vertices, the indices, the colour id and the colour with the call's alpha |
| `VizOp::Sphere` | `spheres()` | centre, radius, colour id, lifetime, colour |
| `VizOp::Point` | `points()` | the point |
| `VizOp::SolidBox` | `boxes()` | position, rotation, extents, colour id, colour |

* **Order is the command order.** The block-prediction wedge's layers rely on draw order for their blend; a backend
  that draws a peer's batches in command order (one index buffer in order does it) keeps it.
* **Indices are absolute** (into `vertices()`), so a backend can draw all batches from one vertex and one index buffer.
* **The colour is resolved** through `vizPalette` (task 33) and stored with the id. A triangle, line, arc, sphere or box
  carries the palette's alpha, 255, as Unreal's named `FColor`s do; a mesh carries the call's alpha (Unreal sets
  `color.A` to it). Every vertex of a batch carries the batch's colour.
* **A triangle keeps the call's corner order.** Unreal's functor submits 0, 2, 1 before its reflection swap, and its
  `drawMesh` keeps the caller's order, so Unreal itself draws the two with opposite windings. Unreal's debug mesh
  material is inferred to be two-sided (R2 §1.2, not verified in the engine), and R2 asks a portable backend to disable
  culling for these batches. The list keeps what the visualization called.
* **Points and boxes:** no visualization calls `drawPoint`, and `drawSolidBox` is called only from commented-out code. They
  are recorded so the list implements the whole seam.

## 3. Arcs become ten lines

Unreal's functor passes `DrawDebugCircleArc` 10 segments, and `dAttackVisualizationUtils::GroundFrameRenderer` already
sweeps an arc into `kArcSegments` (10) lines for the tilted indicators. The list does the same: `kArcSegments` lines from
`direction` turned by −`halfAngle` to +`halfAngle` about `simFrame::kTurnAxis`, in equal steps, each line from the previous
sample to the next. A `static_assert` ties `kArcSegments` to `GroundFrameRenderer`'s count.

The samples are `GroundFrameRenderer`'s rotation written out (the vector along, the turn axis crossed with it, and the axial
term), with `simTrig::sinCos` for the angle. `GroundFrameRenderer` uses `glm::rotate`, which takes its sine and cosine
from the platform's libm. og-brawler is a sim-trig root (`tools/lint/sim_trig_lint.ps1`), and the list's samples should
be the same on every platform the hosts run on; the two agree within 2.7 × 10⁻⁷ m over 15 arcs
(`AnArcIsGroundFrameRenderersSweep`).

Unreal's own arcs are sampled by the engine in Unreal's axes (the engine's FindBestAxisVectors), not by the list; the list's lines
are for other hosts.

## 4. Timed spheres

Two visualizations draw spheres that outlive the frame: the radial guard-hit sphere (0.333 s) and the projectile's block
sphere (its residual seconds). Unreal's line batcher keeps each one for its lifetime and accumulates a copy every frame
the visualization draws it again. A host without a line batcher uses `TimedPrimitives`:

* `collect(list)` takes this frame's spheres with a lifetime above zero (`isTimed`). A sphere already held with the same
  centre, radius and colour id is not added again; its remaining time becomes the larger of the two.
* `spheres()` is what to draw this frame, beside the list's spheres whose lifetime is zero or less (this frame only).
* `advance(dt)` at the end of the frame takes `dt` off each and drops those at or below `kTimedSphereExpirySeconds`
  (10⁻⁶ s).

So a sphere drawn once lasts ⌈lifetime / dt⌉ frames. The small expiry makes a lifetime that is an exact multiple of `dt`
last exactly that many frames, where repeated float subtraction could leave a few ulps above zero
(`ATimedSphereLastsCeilLifetimeOverDtFrames`, seven pairs). A sphere drawn on frames 0 … k lasts k + ⌈lifetime / dt⌉
frames, once (`TimedSpheresDeduplicateAcrossFrames`). The look is Unreal's: identical copies drawn over each other are
one sphere.

The list itself records every sphere with its lifetime, so it stays a transcription of the frame's calls.

## 5. Capacities and overflow

The list reserves its capacities at construction and never grows: `clear()` keeps the capacity, and an append that would
exceed any table's capacity is refused whole (no half arc, no mesh without its batch) and counted in `overflowCount()`,
which `clear()` resets per frame.

Measured by `CapacitiesHoldTheCasesAndAnEightBrawlerFrame` (the 117 scenarios of the transcription test, and a 120-frame
scripted swing, alone and as eight brawlers at once):

| | commands | vertices | indices | lines | arcs | batches | spheres | points | boxes |
|---|---|---|---|---|---|---|---|---|---|
| peak, one brawler | 133 | 94 | 210 | 123 | 7 | 12 | 2 | 0 | 0 |
| peak, eight brawlers | 856 | 517 | 1050 | 974 | 23 | 84 | 7 | 0 | 0 |
| `kPerBrawlerCapacity` | 272 | 192 | 424 | 248 | 16 | 24 | 8 | 2 | 2 |
| `kDefaultCapacity` (× `kCapacityBrawlers`, 8) | 2176 | 1536 | 3392 | 1984 | 128 | 192 | 64 | 16 | 16 |

`kPerBrawlerCapacity` is twice the one-brawler peak, rounded up to a multiple of eight, with a floor of two for the ops no
visualization calls today. The one-brawler peak came from a legacy-arcs case (94 vertices) and from the movement
debug pass (most of the commands); both are off by default in Unreal.

## 6. No allocation after construction

`BasicVizDrawList`, `BasicDrawListRenderer` and `BasicTimedPrimitives` take an allocator (`std::allocator<std::byte>` by
default, rebound per table), so a test can count what they allocate; replacing the global `operator new` is not possible
under Unreal, which already replaces it. `TheDrawListAllocatesNothingAfterWarmUp` counts over a 120-frame scripted swing
with guard hits, a projectile and block spheres: 10 allocations at construction (nine tables and the timed spheres), 0 in
frames 2 … 120.

The visualizations themselves still allocate (`drawSegmentSolid`'s two vectors, `GroundFrameRenderer::drawMesh`'s, the
block-prediction pass's hit list, and the query report the viz world hands back). Under Unreal the same test wraps the
engine allocator for the frames and reports them: 8650 allocations over frames 2 … 120, all outside the list. A later,
optional change to the seam can remove them; the transcription test would catch any change in output.

## 7. Replay and cost

`replay(list, renderer)` calls a seven-op functor with the frame's calls, in order, with the call's arguments (an arc as
one `drawCircleArc`, a mesh with its local indices and alpha). It is the test's check that the list holds the calls, and a
host with its own seven-op functor can draw a list with it. It allocates two scratch vectors per call; it is not on a
zero-allocation path.

Cost, eight brawlers, Development build of the tests (`PresentationDrawList.Timing`, a hidden case; median / p99 over
2000 frames, two runs): the pass with a do-nothing renderer 28.7 / 35.8 µs, with the list 51.5 / 60.0 µs, so the
encode adds 22.5 / 28.4 µs (22.7 / 28.8 µs in the second run); replaying the list into a do-nothing renderer 2.0 / 2.7 µs.
Unreal does not encode a list, so none of this is added to Unreal's frame.

## 8. The tests

`PresentationDrawListTest.cpp`, over 117 scenarios (the 55 flat cases of `GroundAlignedVisualizationTest.cpp`'s grid driven
through `visualizeBrawler`, the same 55 on a 30° slope, and seven render-rate echo states):

* `TheDrawListDecodesToTheSeamCallsBitForBit`: the list, decoded, equals the recorded calls word for word, with the colour
  each call is drawn in and each arc's ten lines. Seen failing: a triangle with the mesh alpha, a mesh with the default
  alpha, an arc with nine segments.
* `TheDrawListHashesAreTheRecordedOnes`: FNV-1a over every buffer of the list, per scenario, pinned in the printed-table
  pattern. A change of the list's layout or of any visualization's output moves a hash.
* `TheDrawListAllocatesNothingAfterWarmUp` (§6). Seen failing: `shrink_to_fit` in `clear()`.
* `ATimedSphereLastsCeilLifetimeOverDtFrames`, `TimedSpheresDeduplicateAcrossFrames` (§4). Seen failing: the
  de-duplication removed; the expiry compared at below zero.
* `CapacitiesHoldTheCasesAndAnEightBrawlerFrame`, `AFullListRefusesWholeCommandsAndCountsThem` (§5).

<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerModel — rationale

Source: `OGBrawler/Presentation/BrawlerModel.h`. This file has no guards document: nothing in the header carries a `⛔`
tag. The map's shape is a `static_assert` in the header; everything else a wrong edit could break (the map's signs, the
winding, the tangent sign, the counts) is checked by og-brawler-tests' `BrawlerModelTest.cpp`, against expectations the
test writes out by hand (§8).

## 1. What it is for

The brawler's body for a host that draws in the **sim frame** (og-brawler-bevy task 34, 2026-12-01): +Y up, −Z forward,
+X right, metres. `buildBrawlerModel(authored, capsuleHalfHeight, rideHeight, options)` tessellates the three parts of a
`HumanoidVisualization` with `humanoidTessellation::buildEllipsoidSection` (the same code Unreal draws,
`HumanoidTessellation-rationale.md`) and converts the result **once**, so a host builds one mesh at start and reuses it.
The Bevy host's C interface (task 16's `ogb_humanoid_model`) is planned to hand this model out.

`CharacterVisualizationData.h` stays authored in Unreal's axes and centimetres; Unreal draws it as it is. Only this
model converts.

## 2. The model

* `positions`, `normals` (`glm::vec3`), `uvs` (`glm::vec2`), `tangents` (`glm::vec4`, the sign in w, §5) and `indices`
  (`std::uint32_t`, one list for all sections, each index absolute into the vertex arrays).
* `sections`: three `brawlerModel::ModelSection` ranges (`firstVertex`, `vertexCount`, `firstIndex`, `indexCount`), in
  Unreal's section order: head, torso, legs. With the defaults each section has 221 vertices and 384 triangles.
* `rootToModelOffset` (§6).
* `appendAuthoredSection(authored, model)` converts and appends any one `humanoidTessellation::SectionGeometry`, so a
  hull or cylinder part converts the same way (the tests use it for both).

The defaults `kDefaultLatitudeSegments` (12) and `kDefaultLongitudeSegments` (16) are the values Unreal's
`AOGBrawlerUECharacter::RebuildHumanoidMesh` passes (`LatSegs`, `LonSegs` in `OGBrawlerUECharacter.cpp`). Nothing
checks that pair across the two files; the test pins 221 and 384.

## 3. The axis map, as verified (task 34)

The Backlog's map, Unreal → sim: X forward → −Z, Y right → +X, Z up → +Y, centimetres ÷ 100. Checked against
`UEFrameConversion.h` before use:

* `BasicUeFrame::toSim` (`UEFrameConversion.h:243-250`) writes Unreal's forward, right and up components to the indices
  and signs of `simFrame::kForward`, `simFrame::kRight` and `simFrame::kUp`; `SimulationFrame.h:101-104` declares those
  as (0, 0, −1), (1, 0, 0) and (0, 1, 0). So X → −Z, Y → +X, Z → +Y. A position also divides by `kUeCentimetresPerUnit`
  (`SimulationFrame.h:110`), 100.
* `BasicUeFrame::kReflects` (`UEFrameConversion.h:66`) is `dot(cross(kForward, kRight), kUp) < 0`: cross((0, 0, −1),
  (1, 0, 0)) = (0, −1, 0), so it is true. The map is a reflection (determinant −1).

**The facing yaw is baked in.** Unreal turns the body mesh so that its local **+Y** faces the aim
(`humanoidDefaultForward`, (0, 1, 0), turned about Unreal's +Z, in `AOGBrawlerUECharacter::Tick` in
`OGBrawlerUECharacter.cpp`), so the authored parts' "front" is +Y. The model turns that front to the sim's forward: after
the axis map, +Y is `kRight`, and the quarter turn about `kUp` that takes `kRight` to `kForward` takes `kForward` to
`kLeft`. So:

| authored (Unreal axes, cm) | model (sim frame, m) | header constant |
|---|---|---|
| +X (the mesh's own forward, which Unreal turns to its left) | −X (`simFrame::kLeft`) | `kAuthoredXToModel` |
| +Y (the mesh's front) | −Z (`simFrame::kForward`) | `kAuthoredYToModel` |
| +Z | +Y (`simFrame::kUp`) | `kAuthoredZToModel` |
| centimetres | ÷ 100 (`kAuthoredUnitsPerModelUnit`) | |

Overall a point (x, y, z) cm becomes (−x, z, −y) / 100 m. A host's instance rotation is then the brawler's facing:
the rotation about `kUp` that turns `kForward` to the facing direction. The map is still a reflection
(`kAuthoredToModelReflects`; the quarter turn has determinant +1).

Directions (normals, tangents) take the same signed permutation without the division. A point is permuted in float
(exact: each component is one authored component, possibly negated), then divided in double and rounded to float once,
as `ueFrame::vectorToSim` does.

The `static_assert` checks that the three constants are signed basis axes on three different indices, which is what
makes the permutation exact. Their signs and order are checked by `BrawlerModel.EveryVertexIsTheConvertedUnrealVertex`
and `BrawlerModel.AChiralHullKeepsItsHandednessThroughTheConversion` against the hand-written (−x, z, −y) / 100.

## 4. The winding: the index order is kept

The Backlog says "triangles flipped for the reflection". The model keeps Unreal's index order instead, because the
reflection already does that flip, and an index swap on top would turn every face inside out.

* Unreal's front faces have their edge cross product **against** the outward normal, in Unreal's numbers
  (`HumanoidTessellation-rationale.md` §4, with the engine's own procedural box as the reference).
* A reflection M turns a cross product into minus the reflected one: (Ma) × (Mb) = −M (a × b). So, with the indices
  kept, every triangle of the model has its cross product **along** its (reflected) outward normal.
* In the sim frame, which is right-handed, a cross product along the outward normal is a counter-clockwise front face
  seen from outside. That is what the model must hand out: R2's model mesh and C interface say "CCW front faces", and
  Bevy draws counter-clockwise faces as front faces by default, culling the back. R2 §6.2 item 5 says the same thing
  from the other side: a CCW front face in the sim frame becomes a CW front face after `ueFrame`'s reflection.
* The visual check gives the same answer: the map changes the frame's handedness, not the body. A point keeps its
  place (forward stays forward, up stays up), so each triangle keeps its turning sense as a viewer sees it, and both
  engines treat a counter-clockwise triangle on screen as its front.

The rule in the header is `kReverseWinding = !kAuthoredToModelReflects`: swap two indices only if a future map does
**not** reflect. For this map it is false. `BrawlerModel.FrontFacesAreCounterClockwiseInTheSimFrame` counts the
model's triangles: 352 per section along their normals, none against (the 32 pole triangles of near-zero area are
left out, `HumanoidTessellation-rationale.md` §4), and the same 352 against their normals in Unreal's numbers. On task
34's run, the Backlog's literal reading (swap exactly when the map reflects) failed that case and three others.

Not the same as the static-geometry importer: `UEStaticGeometryImporter.cpp` does swap under the reflection
(`ueFrame::reversesWinding`), because its input is Chaos's cooked collision triangles, which Chaos re-winds at cook time
to the other convention (cross product along the normal; Engine/Source/Runtime/Engine/Private/PhysicsEngine/
Experimental/ChaosCooking.cpp, lines 38-42). Collision triangles and render triangles differ in Unreal.

## 5. The tangent sign

Unreal builds the bitangent as cross(normal, tangent) times the tangent's sign (+1 here, `flipTangentY` false;
`HumanoidTessellation-rationale.md` §4); Bevy and glTF build it as cross(normal, tangent.xyz) · tangent.w. Under the
reflection, cross(Mn, Mt) = −M cross(n, t), so `modelTangentSign` gives w = −1: the model's bitangent is then the
reflected Unreal bitangent, the same physical direction on the body. This is a faithful conversion, not a statement
about either engine's normal-map convention. `BrawlerModel.TheTangentSignKeepsUnrealsBitangent` checks it per vertex.

## 6. Where the model sits: `rootToModelOffset`

Unreal attaches the mesh to the capsule at (0, 0, −(capsule half-height + ride height)) cm: the constructor's
`SetRelativeLocation` with `kRideHeightMirror` in `OGBrawlerUECharacter.cpp`. The model's feet are at its origin, so a
host places it at `root + rootToModelOffset`, where `rootToModelOffset` is `kUp` · −(capsuleHalfHeight + rideHeight).

The caller passes the two lengths from the brawler's movement static data (`capsuleHalfHeight` 0.96 m and `rideHeight`
0.1 m in `SimulatableBrawlerTypes.h`, giving (0, −1.06, 0) m). They are only summed, so passing them in the other order changes nothing. The head's
centre then sits at 1.70 − 1.06 = 0.64 m above the root, as `BrawlerModel.TheRootToModelOffsetDropsByHalfHeightPlusRideHeight`
checks.

## 7. What it does not do

* It builds the three ellipsoids of a `HumanoidVisualization`, nothing else; the hull and cylinder parts have no place
  in that struct today.
* It holds no colour: a host tints the whole body with `vizPalette`'s tint (`VizPalette-rationale.md`).
* It does not reach the sim's state: it is a pure function of the authored parts and two lengths, called once.

## 8. Tests

og-brawler-tests `Source/OGBrawlerTests/BrawlerModelTest.cpp` (`docs/BrawlerModelTest-rationale.md` there) has the cases
named above. Their expectations come from a hand-written map in the test, (−x, z, −y) / 100, not from this header's
constants, so a sign changed here is caught there.

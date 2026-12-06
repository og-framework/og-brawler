<!-- SPDX-License-Identifier: BUSL-1.1 -->
# HumanoidTessellation — rationale

Source: `OGBrawler/Presentation/HumanoidTessellation.h`. This file has no guards document: nothing in the header
carries a `⛔` tag. The one rule a wrong edit could break (the trigonometry and the arithmetic stay exactly as they are,
§3) is checked by og-brawler-tests' `BrawlerModelTest.cpp`, which fails on the edit that rule exists to stop.

## 1. What it is for

The brawler's body mesh, engine-free, so that every host draws the same body (og-brawler-bevy task 34, 2026-12-01,
the second step of moving the brawler's presentation into og-brawler). Three builders, each filling one
`humanoidTessellation::SectionGeometry` from one part of `CharacterVisualizationData.h`:

* `buildEllipsoidSection(part, latitudeSegments, longitudeSegments, out)`: a UV sphere scaled by the part's radii,
  rotated by its `localRotation` and moved by its `localOffset`. The brawler is three of them (head, torso, legs).
* `buildConvexHullSection(part, out)`: a flat-shaded triangle list from the part's corners and index triplets.
* `buildTaperedCylinderSection(part, out)`: a capped frustum along the part's local Z.

The output is in **Unreal's axes and centimetres**, the frame `CharacterVisualizationData.h` is authored in: X forward,
Y right, Z up. Unreal copies it into its procedural mesh unchanged (`Source/OGBrawlerUnreal/HumanoidMeshBuilder.cpp`).
A host in the sim frame reads `brawlerModel::buildBrawlerModel` instead (`Presentation/BrawlerModel.h`), which converts
it once.

Until task 34 the three builders were the bodies of Unreal's `Source/OGBrawlerUnreal/HumanoidMeshBuilder.cpp`, writing
straight into Unreal's arrays. They moved line for line (§7); only the spellings changed: `std::int32_t` for `int32`,
`std::vector` for `TArray`, `std::sin`, `std::cos` and `std::max` for the engine's math calls, glm for the engine's
vector types.

## 2. The output

`SectionGeometry` holds what Unreal's procedural mesh section takes, minus the vertex colours (the brawler has none;
Unreal's copier leaves its own colour array empty, as before):

* `vertices`, `normals`: `glm::vec3`, one per vertex;
* `uvs`: `glm::vec2`, one per vertex;
* `tangents`: `humanoidTessellation::Tangent`, the two fields of Unreal's procedural-mesh tangent: the tangent direction
  `tangentX` and the `flipTangentY` flag (always false here);
* `triangles`: `std::int32_t` index triplets into the vertex arrays.

Each builder clears its output first, so a `SectionGeometry` can be reused.

## 3. The trigonometry is the C library's, on purpose

The builders call `std::sin` and `std::cos` on floats. Before the move they called the engine's sine and cosine, which
in Unreal Engine 5.6 are the C library's `sinf` and `cosf` (Engine/Source/Runtime/Core/Public/GenericPlatform/
GenericPlatformMath.h, lines 520 and 529), and `std::sin(float)` is the same `sinf`. That is what keeps Unreal's three
sections bit-identical across the move: task 34 hashed them before and after, in Unreal's own build and in a one-off
harness (§8).

So the header does **not** use og-simulation's `simTrig`, the sim's platform-independent trigonometry. og-brawler is a
`sim_trig_lint.ps1` root, and this header is on that lint's allow list as presentation only: it reads no sim state and
writes none. The cost is that the last bits of a vertex follow the platform's C library, which a renderer does not see.

What catches the wrong edit: `HumanoidTessellation.TheEllipsoidIsUnrealsFormulaWithTheLibmSineBitForBit` restates the
ellipsoid formula with `std::sin` and `std::cos` and requires every position, normal, tangent and UV of the three
default sections to be equal bit for bit. On task 34's run, replacing the ellipsoid's four calls with `simTrig::sin`
and `simTrig::cos` failed it on 355 to 358 checks per field. Two other edits were tried and changed nothing, so the case
cannot see them (equivalent mutants on these inputs): the double sine rounded to float (UCRT's `sinf` is correctly
rounded at all 13 latitudes), and `u * (2.f * pi)` for `u * 2.f * pi` (a multiplication by 2 is exact).

## 4. The ellipsoid

Read from the code and checked by the task 34 harness (`[T34Claim]` lines) on the three default parts at 12 × 16:

* **The grid.** `latitudeSegments + 1` rings, poles included, and `longitudeSegments + 1` columns: (12 + 1) × (16 + 1) =
  221 vertices, 12 × 16 × 2 = 384 triangles per section.
* **The latitude** runs `lat = v · π` from 0 at ring 0 to π at the last ring. The direction's z is `cos(lat)`, so ring 0
  is the pole at +Z (the top of the part) and the last ring the pole at −Z.
* **The seam.** The last column repeats the first column's place with u = 1 instead of u = 0, so a texture wraps. The
  two positions are equal only up to float rounding: `sin(2π)` in float is not 0, so they differ by up to 3.2 × 10⁻⁶ cm
  (bit-equal only on the north-pole ring).
* **The poles.** Every column of ring 0 is the same position, bit for bit (`sin(0)` is 0). The last ring is not: in
  float, `sin(π)` is −8.7 × 10⁻⁸, so the south "pole" is a ring a few 10⁻⁶ cm across, mirrored through the axis
  (its radius is negative).
* **The normal** is `normalize(dir / radii)`, which equals `normalize(p / radii²)` for `p = dir · radii`: the gradient
  of the ellipsoid's implicit equation, so it is the true surface normal, not the sphere's.
* **The tangent** is the direction of increasing u (longitude): `(−sin(lon) · rx, cos(lon) · ry, 0)`, normalised. It
  does not carry the `sin(lat)` factor of the true derivative, so it does **not** vanish at the poles; its length is
  at least the smaller of the part's x and y radii, so the +X fallback (length ≤ 10⁻⁶) applies only to a part with a
  (near) zero radius. On the three default parts (radii 12 cm and more) it never applies. (The comment this replaced
  said the tangent vanishes at the poles and the fallback avoids NaNs there; that was wrong.)
* **The bitangent sign** (`flipTangentY` false). Unreal's local vertex factory builds the bitangent as
  cross(normal, tangent) times the sign (Engine/Shaders/Private/LocalVertexFactory.ush, line 842; the procedural mesh
  stores the flag as that sign, ProceduralMeshComponent.cpp line 88). At the equator, column 0, cross(normal, tangent)
  is +Z in Unreal's numbers, while V increases towards −Z (the next ring). So the bitangent points along **−V**. The
  comment this replaced said cross(N, T) "produces the +V direction already"; measured, it produces −V. Whether −V is
  what Unreal's normal-map convention expects, and whether the brawler's material (the engine's BasicShapeMaterial and
  the character's dynamic instance of it) samples a normal map at all, was not checked. It is recorded, not changed.
* **The winding.** Each quad is `i0 → i1 → i2` and `i1 → i3 → i2` (i0, i1 on one ring, i2, i3 on the next). Measured per
  section: on 352 of the 384 triangles the cross product of the edges (Unreal's numbers) points **against** the outward
  vertex normals; 16 (the first triangle of each quad on the first ring, two corners on the north pole) have zero
  area; 16 (the second triangle of each quad on the last ring, two corners on the south ring) are slivers a few
  10⁻⁶ cm wide whose cross product points along the normals, because the south ring is mirrored (the `sin(π)` above).
  The slivers are far below a pixel.
* **Why "against the normal" is Unreal's front face.** Unreal's own procedural box (GenerateBoxMesh and
  ConvertQuadToTriangles, Engine/Plugins/Runtime/ProceduralMeshComponent/Source/ProceduralMeshComponent/Private/
  KismetProceduralMeshLibrary.cpp, lines 23-32 and 148-206) winds its faces the same way: its top face's first triangle
  has cross product −Z under the normal +Z. In Unreal's left-handed frame that is a counter-clockwise triangle seen from
  outside, and Unreal draws counter-clockwise triangles as front faces (the D3D12 rasterizer state sets
  FrontCounterClockwise, D3D12State.cpp line 357, and the default cull mode CM_CW culls the back, line 34). The comment
  this replaced said "front face = clockwise when viewed along the normal"; that is the same statement read from
  inside, looking along the normal.

## 5. The convex hull

* **Flat shading:** every input triangle becomes three new vertices, so each face has its own normal; no index is
  shared. A hull of n triangles has 3n vertices and 3n indices.
* **The normal is the opposite of the input triangle's cross product** `(c1 − c0) × (c2 − c0)`, normalised; +Z if the
  triangle is degenerate (cross product length ≤ 10⁻⁶). The emitted indices keep the input order, so every face has the
  ellipsoid's convention (cross product against the normal). The builder does not check that this normal points out of
  the hull: it does exactly when the input triangle's cross product points into the hull. The test's chiral hull is
  wound that way (`BrawlerModelTest.cpp`).
* **The tangent** is the first edge `c1 − c0`, normalised; +X if it is degenerate.
* **The UVs** are (0, 0), (1, 0), (0, 1) on every triangle.

## 6. The tapered cylinder

* `segments` is clamped to at least 3. `topRadius` is the radius at +Z, `bottomRadius` at −Z, and the part spans
  `[−height / 2, +height / 2]` along its local Z before the offset.
* **The side** is two rings of `segments + 1` vertices (the seam repeated for the UVs), top ring first. The side normal
  at angle θ is `normalize(cos θ · height, sin θ · height, bottomRadius − topRadius)`: the outward normal of the
  frustum, since its radius changes by `(topRadius − bottomRadius) / height` per unit of z. θ turns from +X towards +Y.
* **The caps** are triangle fans with their own vertices (a centre and `segments + 1` rim vertices each), normal +Z on
  top and −Z below, cap UVs on a circle of radius 0.5 around (0.5, 0.5).
* **The winding** has the same convention as the ellipsoid: on every triangle of the harness's two cylinders (16 and 2
  segments, the second clamped to 3) the cross product points against the normals. The side uses `(t0, b1, b0)` and
  `(t0, t1, b1)`, the top cap `(centre, rim[i + 1], rim[i])`, the bottom cap `(centre, rim[i], rim[i + 1])`.
* Before the move a local ringCount (segments + 1) was declared and never read. It did not move.
* **Counts:** 2 (segments + 1) + 2 (segments + 2) vertices and 4 · segments triangles.

The hull and cylinder builders have no caller in Unreal or og-brawler today; task 34 moved them because the Backlog
does, and og-brawler-tests covers them (`HumanoidTessellation.TheBuildersKeepUnrealsCountsAndWinding` and the two
conversion cases in `BrawlerModelTest.cpp`).

## 7. The move (og-brawler-bevy task 34)

Moved lines: 252 of the old file's 263 code lines (95.8 %), counted by task 34's `moved_check.py` with whitespace and
the declared spellings normalised. The 11 that did not move unchanged: the three resets of Unreal's vertex-colour array
(now in Unreal's copier), the unread ringCount, and seven `.Num()` reads that became
`static_cast<std::int32_t>(....size())`.

## 8. Unreal's sections were bit-identical across the move

FNV-1a 64 over Unreal's three sections (positions, normals, UVs, tangents with the flip flag, indices, as Unreal stores
them), from a one-off harness that compiles Unreal's pre-move `HumanoidMeshBuilder.cpp` unmodified against `std::`
stand-ins for the engine types, and from a temporary probe in Unreal's own Editor build (server and client): head
`e19b23e30748b3e8`, torso `ff1a304902007eee`, legs `42c55bc7de05c9a9`, before and after. The records are task 34's
implementation notes; nothing in the tree pins these hashes, because they depend on the platform's `sinf` (§3).

<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerInputCollection.h` — rationale

og-brawler's `OGBrawler/InputMapping/BrawlerInputCollection.h` holds a local player's input collection: the live input
the devices write, the per-frame sample, its mailbox to the step's thread, and the two builds that turn a sample into a
`PlayerInput`. It was moved down from Unreal's `UOGBrawlerInputCollectionComponent` by og-brawler-bevy task 17a
(2026-12-02), so that every host calls the same code: Unreal's component, and the Bevy host's C++ (task 17b). The
prohibitions are in `BrawlerInputCollection-guards.md`.

## 1. What moved, and what stayed in Unreal

* **Moved (step (a) of the task moved it verbatim; 98.7 % of the code lines that left Unreal are equal here after the
  declared renames):** the sample, `BrawlerInputSample`; the routing reads (`routeRawSticks`, `directionSourcesOf`,
  the four reads now on `SampleReads`); `loadRoutingSettings`; `buildPlayerInput` and `buildLatestVisualizationInput`;
  the mouse-aim projection onto the ground plane (`mouseAimOnGround`); the cursor latch; the staging; the mailbox.
* **Moved in step (b), the adaptation:** the bodies of the Enhanced Input handlers that are not device reads (the
  gamepad latch rules after a move key, a stick or the cursor), as `noteMoveKeys`, `noteLeftStick`, `noteRightStick`
  and `noteCursor`; the block-look toggle; the button setters.
* **Stayed in Unreal (device plumbing):** the Enhanced Input bindings and the handlers' device reads, including each
  stick's Y convention; the D-pad query; the camera forward (the camera manager, task 48's director); the mouse
  deprojection to a ray, the cursor position and the primary-player test; the plane's point (the capsule centre) and
  ground (`vizGround`), in Unreal axes; `SetShowMouseCursor`; the latency stamp's clock; the development-only unit-aim
  `ensure`; and the `[ClientPrediction]` log line.

## 2. The sample

`BrawlerInputSample` is one frame's input, every value `buildPlayerInput` reads, copied in one piece: the bound flag
(`hasInputComponent`), the camera forward, the mouse aim, the move keys and both sticks (each with stick-up as −Y), the
attack, block-look and hold-guard buttons, the gamepad latch (`lastMoveInputWasGamepad`), the last aim (`lastAim`, §5)
and `sampledSeconds`.

* **Layout.** Plain data, default-constructed to the state before any input: unbound, the camera forward
  `simFrame::kForward`, every other vector zero, every button up, the latch on the mouse, no last aim, stamp 0. The
  defaults matter: before the first frame the render echo reads them (the table test's first row pins them).
* **`sampledSeconds` is a parameter.** The host passes the stamp to `stageSample`; og-brawler reads no clock. Unreal
  passes `FPlatformTime::Seconds()` while its latency probe is compiled in and 0 otherwise. It is the latency-budget
  hop H1's start (Unreal's `BrawlerSessionGameUImpl-rationale.md` §2). It travels with the sample, so the step reads the
  stamp of the sample it actually consumed.
* **The routing settings are not in the sample.** They come in as a `dInput::stickRouting::RoutingSettings` argument on
  every read. `loadRoutingSettings` is this header's one reader of the process-global tweakables
  (`DAttackMachineSimulationRuntimeTweakables.h`); a host calls it, og-brawler's builds never do. So each build sees one
  set of values: until this task the step loaded the globals separately for the continuous fields and again for the
  guard decision, so a change landing between the loads could make one tick's freeze and move disagree.

## 3. The live input and the staging

`BrawlerInputCollection` owns one local player's input. A host writes it from its device events and its frame:

* **`setBound`** — whether the player has an input component (Unreal: `setupBindings`'s component, non-null). An
  unbound collection's builds return the neutral input whatever the devices say.
* **`noteMoveKeys(keys, dpadHeld)`** — the move keys (WASD and the D-pad, summed, stick-up as −Y; no clamp, the routing
  clamps). For a pressed value it updates the gamepad latch through
  `dInput::stickRouting::lastInputWasGamepadAfterMoveKeys`: the D-pad latches the gamepad, keys alone clear it.
  `dpadHeld` is empty when the host cannot query the device (Unreal: no player controller); the latch is then left
  alone. A near-zero value (a release) never touches the latch, so it stays meaningful between bursts.
* **`noteLeftStick`, `noteRightStick`** — each stick, and the latch through `lastInputWasGamepadAfterStick`, past the
  move deadzone for the left stick and the aim deadzone for the right one. A resting pad drifts and its handler fires
  every frame; only a stick past its deadzone latches (og-attackstatetransition-cleanup task 13).
* **`noteCursor(cursor)`** — the primary local player's cursor position, through `lastInputWasGamepadAfterCursor`: a
  move of at least `kCursorLatchMinPixels` from where the gamepad took over clears the latch
  (`DAttackMachineSimulationRuntimeTweakables-rationale.md` §10). The host decides who owns the mouse.
* **`toggleBlockLook`, `setHoldGuard`, `setLeftAttack`, `setRightAttack`** — the buttons. Block-look is a toggle, one
  flip per press (og-attackstatetransition-cleanup task 12).
* **`setCamForward`, `setMouseAim`** — the frame's camera forward and mouse aim, both in og-simulation axes. A mouse aim
  of zero means none (no controller, look mode, no cursor ray, or a rejected projection).
* **`stageSample(sampledSeconds, settings)`** — once per frame, after the frame's writes: copies the live input into the
  staged sample with the stamp, then, if bound, sets the live last aim to the staged sample's `buildAimDirection`.

`liveSample()` is the live input as a sample (stamp 0). Unreal's game-thread accessors (`getAimStick`,
`buildAimDirection`, ...) run `SampleReads` over it, so the game thread and the step read with the same arithmetic.

## 4. The mailbox

`publishSample` copies the staged sample into an og-simulation `TripleBuffer` (`Mailbox.h`) and publishes it;
`acquireLatestSample` returns the latest published sample, or null before the first publish. One producer (the host's
frame thread, at the session's `sampleInput` hook) and one consumer (the step's thread, in `buildPlayerInput`): a publish
never waits on a step, and a step never reads a half-written sample.

* **One producer** is checked: the first `publishSample` records its thread, and an `OG_CHECK` fails on any other. Unreal
  also keeps its `checkf(IsInGameThread())`.
* **The buffer is on the heap**, so its slots' cache-line alignment (`alignas(64)`) does not over-align the object that
  holds the collection (Unreal: a `UObject`).
* **Lifetime.** The mailbox lives as long as its collection. Unreal holds one per input component, so one per local
  player for the pawn's life. A host with local co-op holds one collection per local entity, from its roster Add to its
  Remove (task 17's local co-op rule).

## 5. The last aim

`lastAim` is the aim the previous staged sample built, kept per collection, so per local player, on the frame thread.
`stageSample` copies it into the sample, then replaces it with that sample's aim when the collection is bound. The step
reads the published copy, and the game-thread reads use the live one, so the sim input and the render echo build the same
aim from the same inputs. The held aims that read it are `DAttackMachineSimulationRuntimeTweakables-rationale.md` §12
(AimRelativeSwapped) and §13 (AimRelative). Unreal's component survives a ring-out respawn, so the brawler respawns facing
the aim it had.

## 6. The two builds

* **`buildPlayerInput(sample, tick, localInputCache, settings)`** — the sim path, once per sim tick on the step's
  thread, over the latest published sample only (a free function: it cannot reach the live input). Neutral input before
  the first publish and for an unbound sample (`feedsSimulation`). Otherwise: the continuous fields through the shared
  reader (guard G-01); the attacks; the hold-guard bit as `guardFreezeRequested` resolves it (§7); the motion matcher
  (`resolveTriggeredActionId`) over the player's own raw capture history, `localInputCache`, whose newest tick is the one
  before `tick` (`BrawlerMotionMatching.h`); then `makeSimPlayerInput`. This is the only input that is simulated and sent.
* **`buildLatestVisualizationInput(live, settings)`** — the render echo, at render rate, over the live sample: the same
  continuous read, packed by `makeVisualizationPlayerInput` with every discrete field neutral, and no matcher (guard G-02).
  Cosmetic only.

## 7. The hold-guard bit

`makeSimPlayerInput` turns the resolved bool into `brawlerMovementSimulation::kInputFlagHoldGuard`, bit 0 of the input
flags byte, which rides every input on the wire; step 1's `frozen` gate in `brawlerMovementSimulation::integrate` is its
only reader (movement-sim tasks 14 and 15). *(Since og-brawler-feature-separation task A19 the reader is
`brawlerGuard::rootsCharacter`, which `SimulatableBrawler::integrate` asks once per tick; it hands the answer to that
gate as `rooted`.)* The bit is a client-resolved freeze request, not the raw button:
`dInput::stickRouting::guardFreezeRequested` keeps it only while the guard is held and either the scheme's own move (the
move `routeSticks` returns with the move-stick-feeds-aim fallback off) or the routed move is shorter than the move deadzone
(og-brawler-3rdControllerMode task 5). Guard plus a move walks; guard alone roots; in AimRelativeSwapped, guard plus the
left stick alone (the single-stick fallback, which routes the left stick to move) roots while the left stick still aims;
and a light back pull inside AimRelativeSwapped's stop zone routes to no move, so it roots too. The sim cannot tell a
fallback move from a real one, so this is decided here.

## 8. The mouse-aim projection

`mouseAimOnGround<AimFrame>(rayOrigin, rayDirection, planePoint, groundUp)` intersects the cursor ray with the character's
ground plane through `planePoint` and returns the unit aim from the plane point to the hit, or zero. The plane's normal is
the ground's up when `dInput::aimPlane::tiltedPlaneUp` accepts it (not flat, and facing up), so on a slope the aim lies in
the slope plane and the swing passes under the cursor (og-ground-aligned-attacks task 12); otherwise world up. The
arithmetic and its two rejects, a near-parallel ray and a zero aim, are `AimPlane.h`'s `unitAim` (`AimPlane-rationale.md`).

**A host calls `mouseAimFromCursorRay<AimFrame>(cursorRayFound, rayOrigin, rayDirection, planePoint, groundUp)`**, which
takes whether the host found a cursor ray at all (Unreal: the result of `DeprojectMousePositionToWorld`). Without one the
aim is zero, so `stickRouting::aimDirection` falls back to the camera's flat forward unless a stick or a held aim decides
it; with one it is `mouseAimOnGround` of the ray. The check is here so that a host cannot project a ray it does not have:
gate 18 (UE-EQ2) found Unreal ignoring the result and projecting two uninitialized locals, and an idle second local
player's aim then came from stack garbage, on the wire (og-brawler-bevy task 79, 2026-12-03). Zero is what Unreal's
reference build happened to give in that gate's runs; the task made it the defined behaviour, with no switch.

The frame policy keeps each host's arithmetic exact: `AimFrame::planeNormalOf(up)`, `AimFrame::worldUpPlaneNormal()`
and `AimFrame::aimOffsetToSim(offset)` give the plane normal and the offset's conversion in the host's axes. Unreal's
policy (in its component) works in Unreal axes and centimetres, converting through `ueFrame`, so its doubles are the
ones it always computed. `SimAimFrame` is the engine-free policy, in og-simulation axes, for Bevy and the tests. A
`static_assert` checks that the policy's conversion is a function `unitAim` can take.

## 9. Tests

`BrawlerInputCollectionTest.cpp` in og-brawler-tests: the table of 84 frames, 168 `PlayerInput` rows recorded from the
pre-move Unreal component (`BrawlerInputCollectionTest-rationale.md`), the projection on flat ground, on a 20° slope
and for a near-parallel ray, and `mouseAimFromCursorRay` with and without a cursor ray (task 79).

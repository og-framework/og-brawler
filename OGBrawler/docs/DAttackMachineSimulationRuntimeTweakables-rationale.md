<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: CommentExtractionRule_v2.md -- brawler-movement-simulation initiative archive; private working material, not distributed with this submodule -->
<!-- lint-external-ref: impl_notes_seam_16.md -- brawler-movement-simulation initiative archive; private working material, not distributed with this submodule -->
# `DAttackMachineSimulationRuntimeTweakables.h` — rationale

This is the narrative, the derivations and the provenance for the runtime tweakables and the
refused-name table: `MovementScheme`, the six `g_*` globals, `RefusedVariable`,
`refusedVariablesBegin`/`refusedVariablesEnd`, `refusedVariableReason` and `SetVariable`.
Under `CommentExtractionRule_v2.md` the header keeps **no prose at all**: a licence line, a
two-line pointer, code, and one `⛔G-nn` tag per guard. Every fence is in
`DAttackMachineSimulationRuntimeTweakables-guards.md`, each with a stable id, and **one of the
six is no longer text anywhere** — it became a `static_assert` in the header. This file carries
everything else.

**If this file and `DAttackMachineSimulationRuntimeTweakables.h` disagree, the header is
authoritative and this file is stale.** Fix this file; do not soften the header to match it.

⛔ **Do not put a fence in this file.** A prohibition belongs in
`DAttackMachineSimulationRuntimeTweakables-guards.md`, with an id and a `⛔G-nn` tag on the
declaration where the wrong line would be typed — or, better, in a `static_assert` so that it
cannot be skimmed past at all. `tools/lint/guard_tag_lint.ps1` is a hard gate on that join in
both directions; a fence filed here has no site and no lint row.

⛔ **This file is not the source of truth for any VALUE.** The refused names, their reason
strings and the shipped defaults of the six globals live in
`DAttackMachineSimulationRuntimeTweakables.cpp`; the console variables, their tombstones and the
stale-ini sweep live in `Source/OGBrawlerUnreal/MovementSchemeCVar.cpp`. Where a value appears
below it is there to make an argument readable.

**Read alongside:** `DAttackMachineSimulationRuntimeTweakables-guards.md` — the prohibitions, by
id. `Source/OGBrawlerUnreal/MovementSchemeCVar.cpp` — the UE half of the refused-name path, and
the file this header's claims are mostly claims *about*.
`RuntimeTweakablesRefusedNamesTest.cpp` (under `Source/OGBrawlerTests`) — what the table is
actually pinned to.

Origin: `brawler-movement-simulation` tasks 16 (the refused-name path), 56 and user ruling #28
(the obligation it discharges), 57 and ruling #29, 65 (the R0 audit and the must-never-move
list), and 77 (this conversion). The UE-side half of the path is demonstrated by the headless
run recorded in `impl_notes_seam_16.md`.

> ⚠ **Every task and ruling number in that Origin line is private working material from the
> initiative archive and is NOT distributed with this submodule.** They are named as provenance,
> deliberately unlinked; every claim this file *asserts* is anchored to a file in this
> repository and only to those.

---

## 1. What this header is

Six process-global tweakables and a table of names that are **refused**. The globals are
`std::atomic` because they are written from the UE game thread (a console-variable sink, or the
named-pipe `SetVariable` handler) and read from wherever the input collection runs; the
`OGBRAWLER_API` export is what lets the UE module see them at all.

Nothing here is simulation state. Every one of the six is read by the UE layer only, and the
sub-simulations take the values they need as **parameters** rather than reading a global —
`BrawlerInputHistoryVisualization.h` states that discipline at its own seam.

## 2. The movement schemes

`MovementScheme` is set from `OGBrawler.MovementScheme` (a console variable, in
`MovementSchemeCVar.cpp`), from the named-pipe `SetVariable` path, and from the debug keybinds
whose input actions are declared in `GameInputMapping.cpp` and handled in
`UOGBrawlerInputCollectionComponent`. The third enumerator is the one that needed explaining;
this is the text that stood on it:

> Movement direction is camera-relative (like CameraRelative). Aim direction is
> rotated relative to the current movement direction — aim-stick-up makes the aim
> direction equal the movement direction. With no movement input, aim falls back to
> camera-relative interpretation of the aim stick. UE-side only; sim doesn't read it.

The branch that implements it is in `dInput::stickRouting::aimDirection` (`InputMapping/StickRouting.h`), which
`UOGBrawlerInputCollectionComponent::buildAimDirection` calls (§12): the aim reference starts at the cached camera forward and is replaced by the move direction only
when there is one, which is the "falls back to camera-relative" half. Every reader of
`g_movementScheme` is in the UE layer, and so is every writer except `SetVariable` (this
header's named-pipe path); the simulation sees only the resulting directions.

The fourth enumerator, `AimRelativeSwapped`, is AimRelative with the two gamepad sticks
exchanged: the right stick is the move stick and the left stick is the aim stick. What each raw
source feeds is decided in one place, `dInput::stickRouting::routeSticks` in
`InputMapping/StickRouting.h`. It takes the scheme, the two stick toggles, the move deadzone and the back-stop
magnitude (§11) as parameters and reads no global. With the right stick at or inside the move deadzone and
`g_gamepadMoveStickFeedsAim` on, that function routes this scheme exactly as it routes
AimRelative with `g_swapMoveAndAimSticks` off, so the single-stick fallback is shared rather than reimplemented.
With the right stick outside the move deadzone and the left stick in the aim deadzone, or with both sticks at rest,
the aim holds its last direction instead of following the right stick or falling back (§12). AimRelative holds it
too, on the gamepad with both sticks released (§13).
`isAimRelativeFamily` is the test for "AimRelative or AimRelativeSwapped", for the call sites
that treat the two alike.

On the named-pipe path `SetVariable` takes the scheme by **name**. The legacy numerals it still
accepts are not the enum values: `"3"` means CameraRelative there, and `AimRelativeSwapped` is
reached only by its name. `StickRoutingTest.cpp` in og-brawler-tests pins both.

## 3. The stick deadzones

The prohibition — that every reader of the two deadzones is enumerated at the declaration — is
**G-01** in the guards doc. What is not a prohibition is the ownership note that stood with it:

> Sim layer does not read these; they are tweakables-by-convention living next to
> g_movementScheme so the named-pipe SetVariable path can tune them at runtime.

"Tweakables-by-convention" is the whole of their claim to live in this header: they are not part
of the movement scheme, they are simply tunable by the same two paths, and `SetVariable` clamps
both to `[0, 1]` through `parseClampedFloat`.

## 4. The two UE-side input toggles

Both are flags the simulation never sees. This is the text that stood on each.

**`g_swapMoveAndAimSticks`:**

> When true, the physical stick assignments are swapped: the right (aim) stick feeds
> the move direction and the left (move) stick feeds the aim direction. UE-side only;
> the sim sees the resulting (moveStick, aimDirection, moveDirectionWorld) tuple either
> way and does not read this flag.

It is implemented in `dInput::stickRouting::routeSticks` (rows 1 and 2 of its table), which
`UOGBrawlerInputCollectionComponent::getMoveStick` and `::getAimStick` call, with no sign flips.
The "left (move) stick" of the quote is the summed WASD + D-pad + left-stick input, so the swap
moves the keys onto aim too. `AimRelativeSwapped` ignores this flag.

**`g_gamepadMoveStickFeedsAim`:**

> Gamepad-only feature toggle: when true (default), if the aim stick is below its
> deadzone and the most recent move input came from the gamepad left stick, the move
> stick feeds BOTH the movement direction and the aim direction (both resolve to the
> same camera-relative move-stick vector). When false, the gamepad case falls through
> to mouse aim / camera forward like any other input source. Keyboard+mouse play is
> unaffected either way (the latch m_lastMoveInputWasGamepad gates this).

The quote's member is now the live input's `lastMoveInputWasGamepad` in og-brawler's
`brawlerInputCollection::BrawlerInputCollection` (one per local player; og-brawler-bevy task 17a moved it down from
`UOGBrawlerInputCollectionComponent`). It starts false. A gamepad stick past its
deadzone or a D-pad move sets it; a WASD move with no D-pad direction held, or the primary player's
mouse cursor travelling a few pixels, clears it. That is what makes the "keyboard+mouse is unaffected"
half true rather than merely intended. Until og-attackstatetransition-cleanup task 13 any non-zero
stick event set it, and a resting pad's drift broke that half (§10).

In `AimRelativeSwapped`, while the right stick moves and the left stick is at rest, the held aim replaces this
fallback, and with both sticks at rest it replaces the fall-through to the mouse aim or the camera forward (§12,
og-brawler-swapped-aim-hold task 1). In `AimRelative`, with both sticks at rest, it replaces the same fall-through
(§13, task 2). The toggle still gates both: off, the aim never holds.

Since og-brawler-3rdControllerMode task 5, both toggles also shape one bit the simulation does
see, still without the simulation reading either of them. `UOGBrawlerInputCollectionComponent::buildPlayerInput`
passes them, with `g_movementScheme`, `g_moveStickDeadzone` and `g_backStopMaxMagnitude`, to
`dInput::stickRouting::guardFreezeRequested`. That function decides whether a held guard raises
`brawlerMovementSimulation::kInputFlagHoldGuard`, and it raises the bit only when the scheme's
own move (routed with the fallback off, so `g_swapMoveAndAimSticks` picks which stick it is) or
the actual routed move (with the real `g_gamepadMoveStickFeedsAim`) is below the move deadzone.

## 5. The refused-name path — where the obligation came from

This is the provenance banner that opened the second half of the header:

> ⭐⭐ NAMES THIS PATH REFUSES, AND WHY — movement-sim TASK 16, 2026-09-08. The
> obligation was ROUTED HERE FROM TASK 56: ruling #28 removed `maxSnapSpeed`, and task 56 had
> no cvar/ini path to reject it against, so it left the breadcrumb in the hover-gains group
> banner in BrawlerMovementSimulation.h (immediately above `hoverFrequency`) and handed the
> work to this task.

⛔ **The location in that paragraph was FALSE as it shipped and was corrected before it moved
(R0).** It said the breadcrumb sat *"at `hoverMaxAccel`'s declaration"*. It does not: the
breadcrumb is in the group banner that opens with *"THE HOVER SERVO'S GAINS, IN FEEL UNITS"*,
whose first annotated declaration is `float hoverFrequency;`. `float hoverMaxAccel;` is declared
some thirty-five lines further down and its own comment is about the acceleration ceiling and
says nothing about `maxSnapSpeed`. Correct name, wrong owner.

⚠ **Two things outside this file are routed rather than fixed here.** The same false location is
repeated in `RuntimeTweakablesRefusedNamesTest.cpp`'s file banner; and the breadcrumb itself, in
`BrawlerMovementSimulation.h`, still reads *"there is no cvar/ini path in the tree yet (task 16
builds it)"* — task 16 has landed and this header is its output, so the breadcrumb should now
point at the refused table instead of promising a future path. Neither file is this task's to
edit.

**What the table actually drives** is in the guards doc under **G-03**, because it is a
prohibition: adding a `refusedOnCVarPath` row arms the named-pipe refusal and the raw-ini sweep
automatically, and obliges you to hand-write the console tombstone yourself.

## 6. `refusedOnCVarPath`, and the one row where the two paths disagree

> ⚠ `refusedOnCVarPath` is FALSE for a name that is dead on THIS path but alive as a cvar.
> `MoveSpeed` is exactly that: task 16 deleted the sim-side walk-speed global and made it a
> ONE-TIME read of the live `OGBrawler.MoveSpeed` cvar into the movement sub-simulation's
> StaticData, so the named-pipe name is dead while the cvar name must keep working.

It is the only `false` in the table, and it is deliberate: getting it backwards would tombstone
`OGBrawler.MoveSpeed` and break the very read task 16 added.
`RuntimeTweakablesRefusedNamesTest.cpp` gives that one row a case of its own for exactly that
reason.

## 7. The `reason` string

> Printed verbatim in the rejection. Says what happened to the constant and where the
> value lives now, because "unknown variable" is what made the old behaviour useless.

Both halves of the path print it unmodified — the named-pipe handler with `%s`, the console sink
with `%hs` — so the string is the operator-facing diagnostic and not an internal label. The
tests assert on its *content*, not merely that it is non-null: an empty or generic string would
pass a `!= nullptr` check while leaving the defect exactly where it was.

## 8. What this conversion did, and what it measured

The header went from 97 lines (the R0-corrected pre-conversion state) to a file whose only
English is the licence line, the two-line pointer, six one-line tags and one `static_assert`
message. Six fences were identified; **one** of them — the module-boundary constraint on the
half-open pointer pair — became a compile-time check and took no guard entry, and the other five
became tags. The R0 pass corrected **five false claims carrying six defects** before anything
moved, which on 88 lines is the worst defect density measured in this phase and is the reason
this file was singled out for conversion at all.

The honest reader test — *"if I were about to make the edit `G-nn` forbids, would this tag stop
me?"* — is answered per guard in the task's implementation notes, not here, because it is a
measurement of the method rather than a fact about this code.

## 9. The camera-look aim in AimRelative

User decision (og-attackstatetransition-cleanup task 11): in AimRelative, while BlockLook is held, the
look stick keeps turning the solo orbit camera, and the aim is the camera's forward, flattened.
`dInput::stickRouting::cameraLookAim` in `InputMapping/StickRouting.h` is that decision as a pure
function. It takes the scheme, the BlockLook button and a camera forward, and reads no global. It returns
the unit horizontal part of the forward when the scheme is AimRelative and BlockLook is held, and
`std::nullopt` otherwise. `dInput::stickRouting::aimDirection`, behind
`UOGBrawlerInputCollectionComponent::buildAimDirection` (§12), calls it first, ahead of the aim stick, the held aim,
the move-stick fallback and the mouse; on `std::nullopt` the scheme's usual aim applies.

**Since task 12, BlockLook is a toggle.** The 5 key or gamepad Y flips look mode once per press, and it
starts off for a new pawn. "Held" in this section therefore means "look mode is on", and the parameter
keeps its name `blockLookHeld`. The rule did not change: it reads the state, not the button.

**AimRelative only.** `isAimRelativeFamily` is deliberately not the test: AimRelativeSwapped is unchanged
until the user decides otherwise. There the look stick is `getAimStick`, which is the left stick while the
right stick is in use. With both sticks in use, the left stick turns the camera AND aims relative to the
camera forward, so the aim turns with the camera. With the left stick alone (the single-stick fallback)
the left stick is routed to move and to aim, and the camera does not turn.

**Which camera forward.** The caller, `brawlerInputCollection::SampleReads::buildAimDirection`, passes its sample's
`camForward`: on the game thread the live input's, which Unreal's `updateGameThreadCache` writes from the camera
manager's rotation at the start of the character's `Tick`; on the sim path the published sample's copy of it, staged at
the end of the same `updateGameThreadCache` (og-input-latency task P5-15; og-brawler-bevy task 17a moved the live value
and the staging into og-brawler's `BrawlerInputCollection.h`). That is the view on screen, one frame old, not the boom
this `Tick` is about to write. The reasons:

* It is "where the camera looks" as the player sees it, also during a view-target blend and under the
  shared iso camera, where the boom is not the view.
* It is the basis every other branch of `buildAimDirection` and `buildMoveDirectionWorld` already uses,
  so the movement while looking (below) is exactly the CameraRelative movement.
* It needs no new value handed from the game thread to the physics thread.
* The cost is one frame: at most one frame of the look stick's yaw rate.

**A camera with no horizontal forward.** Below `kMinCameraLookAimHorizontalLength` (1e-3) the function
returns `std::nullopt`. The orbit camera's steepest pitch, `dAttackCameraBehaviour::kHardPitchMaxDeg`
(89°), still leaves a horizontal part of about 0.017, and a test pins that it aims. Only a view looking
straight down has none.

**What else changes while AimRelative + BlockLook is held.**

* **Movement** rotates around the aim in AimRelative (`buildMoveDirectionWorld`), so it is
  camera-relative while looking. The gamepad branch that skips the aim (the move stick feeding the aim)
  is camera-relative through the same cache, so the two branches give the same direction.
* **The move stick no longer turns the aim.** With the aim stick at rest, the gamepad fallback that
  aimed along the move is skipped; the character faces the camera forward and strafes.
* **The projectile's "back"** (`kBackShortcutStep`, checked by `inputSequence::stickMatchesStep`
  against the aim) becomes a move opposite to the camera forward: the move stick pulled down.
* **The wire** is unchanged: the same unit `aimDirection` in `SyncedPlayerInput`.
* **The visualization** (the aim arcs and the mesh facing) reads `buildAimDirection`, so it shows the
  camera forward.
* **Under the shared iso camera** (two or more local players) the camera manager's view is the iso
  camera, so the aim is the iso camera's forward, the top of the screen, and the look stick does not aim
  while BlockLook is held. The keyboard-and-mouse path already behaved this way: BlockLook clears the
  mouse aim, and the last fallback of `buildAimDirection` is the flattened camera forward.
* **After look mode ends** with both sticks released, on the gamepad, the aim keeps the camera-look aim it had
  (the idle hold, §13) instead of falling back to the mouse aim or the camera forward.
* **Threads.** `buildAimDirection` also runs for the sim input, on the physics thread. Since og-input-latency
  task P5-15 it runs there on the input sample, so it reads the sample's copies of the block-look toggle
  (`blockLook`) and the camera forward, published once per frame, and not the live values the input handler
  writes on the game thread (since og-brawler-bevy task 17a, og-brawler's `BrawlerInputCollection` holds
  them). Until P5-15 it read the component's block-look member directly: the same unsynchronized member read
  the sticks and the attack buttons had.

`StickRoutingTest.cpp` in og-brawler-tests pins the function: the four cases tagged [CameraLookAim].

## 10. The gamepad latch

**The bug (user PIE, og-attackstatetransition-cleanup task 13).** After using a pad, keyboard and mouse
misbehaved: WASD set both the movement and the aim, WASD movement was not relative to where the mouse
pointed, and the aim followed the mouse only while the brawler stood still.

**The cause, confirmed in the code.** The latch gates the gamepad fallback (the move stick feeds the
aim) in `UOGBrawlerInputCollectionComponent::buildAimDirection` and the matching camera-relative branch
of `buildMoveDirectionWorld`. Before task 13, `onMoveStick` and `onAim` set it on any non-zero value.
Three engine facts make that value non-zero every frame while a pad rests with slight drift:

* the XInput device sends a stick value whenever it changes, not only outside its own deadzone
  (XInputInterface.cpp, the analog send around line 294), so the drift reaches the key state raw;
* the two 2D stick keys get no deadzone in Enhanced Input (§1.1 of the initiative's tpcamera research),
  and an action with no triggers is Triggered on any non-zero value (EnhancedPlayerInput.cpp:518);
* the bindings fire in the order they were bound (EnhancedPlayerInput.cpp:571), and `setupBindings`
  binds Move before MoveStick and Aim.

So every frame `onMove` cleared the latch for WASD, and the drift set it again straight after. While
moving, the fallback aimed along the move and, in AimRelative, the move was camera-relative instead of
relative to the aim. While standing still the move stick was below its deadzone, the fallback did not
apply, and the mouse aimed. That is exactly the reported symptom.

**The rule.** Three pure functions in `InputMapping/StickRouting.h` decide every write; the handlers
only call them. None reads a global.

* `lastInputWasGamepadAfterStick`: a stick sets the latch only past its deadzone, compared with `>`
  like the fallback's own gate. The caller passes `g_moveStickDeadzone` for the left stick and
  `g_aimStickDeadzone` for the right stick, per physical stick. A stick at or below its deadzone leaves
  the latch alone; it never clears it.
* `lastInputWasGamepadAfterMoveKeys`: a non-zero Move event (`moveKeysPressed`, the same 1e-4 per-axis
  tolerance as the engine's near-zero test the handler used before) sets the latch to "a D-pad
  direction is held". So WASD clears it and the D-pad sets it, as before. A release leaves it.
* `lastInputWasGamepadAfterCursor`: mouse movement clears it (below).

**The mouse signal: the cursor position, not the Look action.** The task offered both. The Look delta
reaches the game only while the viewport holds mouse capture (SceneViewport.cpp, the delta
accumulation around line 768). With the cursor shown, which is exactly when the mouse aims, the viewport
releases capture on every mouse-up (SceneViewport.cpp, around lines 669-714), so after the first click
the Look delta stops. The cursor position is updated on every mouse move whether or not the viewport has
capture, and it is the very value the mouse aim deprojects. The aim direction itself would be a bad
signal: it changes when the brawler or the camera moves under a still cursor.

**The threshold and the anchor.** `kCursorLatchMinPixels` is 8 viewport pixels. It is measured from an
anchor, not per frame, so a slow deliberate move still counts at any frame rate (1 pixel per frame
crosses it on the 8th frame), and a jitter of a few pixels never does. While the latch says keyboard and
mouse, the anchor follows the cursor; while the latch says gamepad, it stays put. The cursor must
therefore travel 8 pixels from where it was when the gamepad took over. The first sample only sets the
anchor. 8 pixels is far below any deliberate re-aim and above a few pixels of jitter; it is a
judgement, not a measurement.

**Who samples the cursor.** `UOGBrawlerInputCollectionComponent::updateGameThreadCache`, once per
character `Tick`, on the game thread like the handlers, and only:

* for the primary local player. Keyboard and mouse input go to that player only (the viewport sends a
  key event to one local player, chosen by input device), so a couch player on a pad is never cleared
  by another player's mouse;
* while look mode is off. In look mode the cursor is hidden and the mouse does not aim.

**Residual edges.** A frame that has both a stick past its deadzone and a mouse move ends with the
mouse, because the pawn's `Tick` runs after the controller's input. That is one frame, and only when
both devices are really in use. A cursor jump of 8 pixels or more with no hand on the mouse (a resize
or a cursor warp) clears the latch once; the next stick push past its deadzone sets it again.

**What it does not change.** The fallback and its two gates are unchanged, and so is the routing. A pad
whose drift is above the deadzone still steals the aim, as it would without this latch. The wire is
unchanged: the latch is UE-side only, and the simulation sees the resulting directions.

`StickRoutingTest.cpp` in og-brawler-tests pins the three functions: the cases tagged [GamepadLatch],
including the bug's frame order (WASD, then a drifting left stick, then a drifting right stick, every
frame) and a mouse move beside a drifting pad.

## 11. The back-stick stop zone in AimRelativeSwapped

Origin: og-ground-aligned-attacks task 40 (a user request and the user's rulings, 2026-11-10).

**The problem.** In `AimRelativeSwapped` the right stick moves the brawler. A light pull back on it
already counts as "holding back", so it reaches the back-stick attacks: the held projectile
(`dAttackMachineSimulation::wantsHeldProjectile`, which tests `kBackShortcutStep` on the live input),
the backpedal swing, and the back steps of the motion inputs in `brawlerAttack::gameMotions()`. The user wanted a light
back pull to stop the brawler instead, and a firm one to keep those attacks.

**The default.** 0.45, held once as `kDefaultBackStopMaxMagnitude` beside the global. The global's
initialiser, the console variable's initialiser and the tests reference it, and a `static_assert` in
`MovementSchemeCVar.cpp` ties the help text's "default 0.45" to it. The user first ruled 0.4 and, on
2026-11-10, after trying the console variable, raised it to 0.45.

**The rule.** `g_backStopMaxMagnitude` is set from the console variable
`OGBrawler.BackStopMaxMagnitude` (in `MovementSchemeCVar.cpp`, clamped to `[0, 1]` like the
deadzones) and from the named-pipe name `BackStopMaxMagnitude` (`SetVariable`, `parseClampedFloat`).
og-brawler's `brawlerInputCollection::loadRoutingSettings` loads it, with the other routing globals, into a
`RoutingSettings` (Unreal's `UOGBrawlerInputCollectionComponent` calls it at each read; og-brawler-bevy task 17a);
`routeRawSticks` and `buildPlayerInput` in `BrawlerInputCollection.h` pass that value to
`dInput::stickRouting::routeSticks` and `guardFreezeRequested` as `backStopMaxMagnitude`. Like the deadzones, neither
function reads the global.

In `routeSticks`, `AimRelativeSwapped`'s main branch (the right stick moves: `rightStickNeutral &&
feedsAim` is false) computes `m = clampUnit(moveKeys + rightStick)` as before, and
`inBackStopZone(m, moveDeadzone, backStopMaxMagnitude)` decides whether the routed move becomes
`(0, 0)`. The zone is:

* strictly between the two magnitudes: `moveDeadzone < |m| < backStopMaxMagnitude`. At exactly the
  stop magnitude the brawler moves; at or below the deadzone nothing changes. A stop magnitude at or
  below the move deadzone (0 included) therefore disables the zone;
* within `kBackShortcutStep`'s window of straight back. The angle test **is**
  `inputSequence::stickMatchesStep` with `kBackShortcutStep`, applied in stick space: the move is
  `simFrame::fromForwardRight(m, 0)`, and the aim is stick-up, `(0, -1)` in the shared
  "stick-up = -Y" storage convention, which is the stick that `cameraRelativeDirection` turns onto the
  aim. So the window, the tolerance and `angle::Back` are those of the projectile shortcut by
  construction, and no tolerance is copied. `StickRoutingTest.cpp` checks the equivalence through the
  real move direction: each stopped stick, turned onto five aims by `cameraRelativeDirection`, satisfies
  `stickMatchesStep(world, aim, kBackShortcutStep, kMoveMagnitudeEpsilon)`, and a one-degree sweep at
  magnitude 0.3 agrees with `inBackStopZone` away from the window's edges.

**What follows from the zero move, with no other change.** `buildMoveDirectionWorld` already returns
zero below the move deadzone, so `moveStick` and `moveDirectionWorld` are both zero on the wire, and
the attacks see a standing brawler. `guardFreezeRequested` routes the scheme's own move with the
fallback off, which for this scheme is the main branch, so guard plus a stop-zone stick requests the
freeze. Keys alone are at full deflection and never fall in the zone.

**What it does not change.** The fallback branch (the right stick at or inside the move deadzone with
`g_gamepadMoveStickFeedsAim` on, so the left stick moves), every other scheme and the legacy swap route
exactly as before; their code paths are untouched. The simulation, the wire format and both goldens
are unchanged, because the zone acts only on the client's input shaping.

**A side effect in one sub-case.** With the left stick released and the gamepad latch set,
`buildAimDirection` derives the aim from the move stick, so a light back pull used to turn the brawler
and walk it toward the camera, and it never matched the back step (the move was along the aim). Inside
the zone that pull now reads as centred too: the brawler stands. Until og-brawler-swapped-aim-hold task 1 the
aim then fell back to the mouse or the camera forward; it now holds its last direction (§12).

`StickRoutingTest.cpp` (the cases tagged [BackStop]) and `GuardFreezeRequestTest.cpp` in
og-brawler-tests pin the rule.

## 12. The held aim in AimRelativeSwapped

Origin: og-brawler-swapped-aim-hold task 1 (a user request and the user's decisions, 2026-11-28).

**The user's rule, in their words.** "the right stick only turns the aim if the left stick is in deadzone. But even
when the left stick is in deadzone the right stick should only control the movement direction." The decisions that
came with it: while the left stick is in its deadzone and the right stick moves, the aim keeps its last direction,
where it last pointed before the right stick took over; the movement direction does not change from what it was; and
the left stick alone, with the right stick released, still moves and aims.

**The user's second ruling, "Hold aim through idle too"** (2026-11-28, on the first version's idle behaviour). In
this scheme, on the gamepad, the aim changes only when the player aims, with the left stick or the mouse. Releasing
both sticks keeps the last aim instead of falling back to the camera's forward direction, so aiming with the left
stick, releasing it, waiting, then moving with the right stick keeps where the left stick pointed. Before any aim
exists, the aim is the old fallback.

**Why the hold exists.** Before this task the aim changed without the player aiming in three places, all with the
left stick at rest:

* the gamepad fallback (§4): with the aim stick below `g_aimStickDeadzone`, `g_gamepadMoveStickFeedsAim` on and the
  gamepad latch set (§10), the aim was the routed move stick turned relative to the camera. In this scheme's main
  branch the routed move stick is the movement keys plus the right stick, so the right stick turned the aim;
* the back-stop zone (§11): a light pull back routes to a zero move, so the fallback did not apply and the aim fell
  through to the mouse aim or the flattened camera forward. The pull turned the aim away from where it pointed;
* both sticks at rest (the second ruling): no stick aimed and the fallback did not apply, so the aim fell through to
  the mouse aim or the flattened camera forward.

The hold replaces exactly those three paths: the aim keeps the direction it already had.

**The decision.** `dInput::stickRouting::holdsLastAim` in `InputMapping/StickRouting.h` decides it as a pure function
of the stick sources, the scheme, the fallback toggle, the gamepad latch, the two deadzones and the back-stop
magnitude, which it needs only to route the sticks through `routeSticks`; it reads no global. It is true when all of
these hold:

* the scheme is `AimRelativeSwapped`;
* `feedsAim` and `lastInputWasGamepad` are both true. They are the two gates of the fallback the hold replaces. With
  either off the fallback never applied and the right stick never reached the aim, so the aim stays the mouse aim or
  the camera forward, as before. Keyboard and mouse are therefore untouched, and `g_gamepadMoveStickFeedsAim` off
  means what it meant;
* the routed aim stick is at rest: its length is at most `aimDeadzone`, the complement of the aim stick's `>` test.
  In row 3 the routed aim stick is the left stick; in row 4 it is the right stick;
* and either the right stick drives the move, or the player is idle:
  * the right stick drives the move when `rightStickNeutral(rightStick, moveDeadzone)` is false. `routeSticks` uses
    the same function for its own row 3 / row 4 split, so the two cannot disagree on where the right stick takes
    over. The back-stop zone lies inside row 3, so the hold applies there too;
  * the player is idle when the routed move (in row 4, the movement keys plus the left stick) is not past the move
    deadzone, so the move-stick fallback does not apply. With the left stick moving in row 4 the fallback still aims
    along it, so the left stick alone still moves and aims. A D-pad move sets the latch and is part of the routed
    move, so it aims along itself in row 4 as before.

`routeSticks` ignores the legacy swap in this scheme, so the decision routes with `false` for it, named
`legacySwapIgnoredBySwappedScheme`.

**What the aim is.** `dInput::stickRouting::aimDirection` takes, in order: the camera-look aim (§9); the routed aim
stick past its deadzone; then, while `holdsLastAim` (or, in AimRelative, `aimRelativeIdleHoldsLastAim`, §13) is
true, `DirectionSources::lastAim` if there is one; otherwise
the move-stick fallback, which is skipped while the hold applies; then the mouse aim, when its length is above
`kMinMouseAimLength` (0.2); then the flattened camera forward. Before any aim exists, the hold therefore gives the old
fallback without the move-stick path: the mouse aim if present, else the camera forward.

**What counts as the mouse aiming.** The signal the tree already uses for active mouse input: the cursor latch
(§10). Moving the cursor `kCursorLatchMinPixels` (8) from its anchor clears the gamepad latch, and with the latch
clear the hold is off and the mouse aims as before. The mouse aim itself is not the signal: the cursor is deprojected
onto the ground every frame whether or not the mouse moved, so a test on the mouse aim would let a plugged-in,
untouched mouse override the hold forever. The cursor latch samples only the primary local player and only while
look mode is off (§10). The next stick push past its deadzone sets the latch again, and the hold then keeps the
mouse's last aim.

**The last aim.** It is the aim the previous sample built. og-brawler's `brawlerInputCollection::BrawlerInputCollection`
keeps it in its live input's `lastAim`, one per collection and so one per local player, on the frame thread only (until
og-brawler-bevy task 17a, Unreal's `UOGBrawlerInputCollectionComponent` kept it as a member). `stageSample`, which
Unreal's `updateGameThreadCache` calls once per frame, stages the frame's sample, whose `lastAim` is copied from the live
one, and then sets the live one to that sample's `buildAimDirection()`, when the sample has an input component. The step
reads the published copy of the sample, and the game-thread accessors read the live input, so the sim input and the
render echo build the same aim from the same inputs.

Because the idle frames hold too, the aim survives any number of frames with both sticks released. The first version
of this task held only while the right stick moved, so an idle frame handed the hold the mouse aim or the camera
forward; the second ruling replaced that.

**The movement is unchanged.** `moveDirectionWorld` turns the routed move relative to the aim only outside the gamepad
fallback, `feedsAim && !aimStickActive && lastInputWasGamepad`. Whenever `holdsLastAim` is true that condition is true
as well: the same toggle and latch, and the routed aim stick at rest by the same `length(routed.aim) > aimDeadzone`
test. So the move stays camera-relative, exactly as before, and never turns around the held aim. In the idle case the
routed move is at most the move deadzone, so `moveDirectionWorld` returns zero, or, at exactly the deadzone, a
camera-relative move by the same argument. Turning it around the held aim would make
the move follow an aim the right stick no longer changes; the movement test below fails on that edit.

**Why the two direction builds moved into this header.** Until this task they were the bodies of
`BrawlerInputSample::buildAimDirection` and `BrawlerInputSample::buildMoveDirectionWorld` (with a private helper,
buildMoveDirectionWorldFor) in the Unreal module, which og-brawler-tests cannot link. The task's movement criterion
needed the real move direction under test, so the bodies moved into `aimDirection` and `moveDirectionWorld`, over two
plain structs: `DirectionSources` (the sample's copies and the last aim) and `RoutingSettings` (the routing globals,
loaded by the caller). The callers are now og-brawler's `brawlerInputCollection::SampleReads::buildAimDirection` and
`::buildMoveDirectionWorld` (`InputMapping/BrawlerInputCollection.h`; og-brawler-bevy task 17a moved the wrappers, the
sample and `loadRoutingSettings` down from the Unreal module), and Unreal's component keeps its development-only
unit-length `ensure` on the aims it hands out. Elsewhere in this file, `buildAimDirection` and `buildMoveDirectionWorld`
name those reads; the branches they describe are in `aimDirection` and `moveDirectionWorld`.

Two literals moved with the code. `kMinMoveReferenceLength` (1e-4) is the `KINDA_SMALL_NUMBER` of the MoveRelativeAim
reference test; a `static_assert` in `OGBrawlerInputCollectionComponent.cpp` keeps the two equal.
`kMinMouseAimLength` is the mouse aim's 0.2 test.

What differs from the old bodies, and why it does not change a result:

* each call loads every routing global once; the old bodies loaded them at each use, and `getAimStick` and
  `getMoveStick` each routed separately. With no global changed between the loads, the values are the same, and the
  movement test compares them bit for bit;
* the `ensure` checks the aim the wrapper returns. The aim `moveDirectionWorld` builds for itself is not checked a
  second time; it is the same value the outer call checks.

**The comments that stood on the old bodies.** They were checked before they moved (R0), and two were corrected.

> Gamepad-only fallback: aim stick below deadzone AND move stick above its deadzone AND the most recent stick/move
> input came from the gamepad (not WASD) AND the feature is enabled. Derives aim from the move stick (camera-relative
> rotation). Paired with the matching fallback in buildMoveDirectionWorld so aim and move resolve to the same
> camera-relative move-stick direction. Skipped for WASD-driven moves so mouse+kbd players keep their mouse aim while
> moving.

"The most recent stick/move input came from the gamepad" is the latch, which mouse movement also clears (§10). Since
this task the fallback is also skipped while the hold applies.

> Below the move-stick deadzone there is no meaningful direction — return zero so callers (sim PlayerInput, CMC Move)
> do not normalize a near-zero vector into NaN. Sim consumers already handle a zero moveDirectionWorld via the existing
> length-of-moveDirection safety check in integrate3.

Two parts of this were stale. The "CMC Move" caller was deleted with the legacy movement path (movement-sim task 15).
The length test that guards the movement's normalise is in `brawlerMovementSimulation::integrate`
(`stickDeflection > 0.f`), not in `integrate3`.

> Rotate around aim except in the gamepad-fallback case where aim was derived from the move stick (aim stick below
> deadzone, last input was gamepad). In that one case rotating around it would be a self-reference, so fall through to
> camera-relative — matching buildAimDirection's gamepad fallback so the move direction lines up with the
> (move-stick-derived) aim direction.

True for the fallback. While the hold applies, the same branch is taken, but the aim is the held one, not derived
from the move stick, and the move stays camera-relative (above).

The two other comments, on the camera-look aim and on MoveRelativeAim's reference, are §9 and the quote in §2.

**The tests.** `StickRoutingTest.cpp` in og-brawler-tests, the cases tagged [AimHold]:

* the decision: scheme 3 holds with the right stick moving (also in the back-stop zone and just past the move
  deadzone) and the left stick at rest, up to exactly the aim deadzone; there is no hold with the left stick active,
  with a neutral right stick and the left stick moving (row 4, as before), in schemes 0 and 2 (scheme 1's own idle
  hold is §13), or with the fallback off or the latch on keyboard and mouse; before any aim the hold gives the mouse aim or the camera forward;
* frame sequences in the component's order, where each frame's `lastAim` is the previous frame's aim: the left stick
  aiming and then released while the right stick moves keeps the aim bit for bit; releasing the right stick and then
  using the left stick alone aims as before;
* the idle hold: aim with the left stick, release both sticks for 1, 2, 30 or 600 frames (with and without a mouse
  aim, the left stick resting at zero, inside the deadzone or exactly on it), then push the right stick and pull it
  into the back-stop zone: every frame keeps the left stick's aim. Clearing the latch (the mouse moving) gives the
  mouse aim, as before, and the next stick push keeps it. Idle before any aim is the old fallback;
* the movement: a transcription of cdff6e1's `routeSticks`, `buildAimDirection` and `buildMoveDirectionWorld` bodies,
  with each global replaced by its `RoutingSettings` field, compared bit for bit with `routeSticks` and
  `moveDirectionWorld` over 193,536 combinations (the four schemes, both toggles, the latch, look mode, four key
  states, six left sticks, seven right sticks, two cameras, three mouse aims and three last aims). The aim is compared
  too, wherever the hold does not apply. Three counters require the grid to reach the hold while moving, the hold
  while idle (288 combinations, all with the move unchanged) and the aim-relative move. A fourth counts scheme 1's
  idle hold (§13).

Seen failing (task 1 and its rework): with `holdsLastAim` always false (the fallback restored), the six cases that
need the hold fail and the movement grid passes; with the move turned around the held aim, the movement grid (2,016
combinations) and the frame-sequence cases fail; with the idle clause dropped (idle falls back to the mouse aim or the
camera forward), the four cases that need the idle hold fail, the new idle case among them, and the grid passes. `BrawlerControlsHudTextsTest.cpp` pins the scheme's help text
(`ControlModeTexts-rationale.md` §5).

## 13. The idle hold in AimRelative

Origin: og-brawler-swapped-aim-hold task 2 (a user request, 2026-11-29).

**The user's request, in their words.** "Could we make it so that mode 8 also keeps the last aim direction instead
of snapping back to the camera direction?" Mode 8 is the key bound to `SetSchemeAimRelative`, which selects
`MovementScheme::AimRelative`. The request was scoped to the idle case on the gamepad; everything else in this
scheme is unchanged.

**What changed.** Before this task, with both sticks released in AimRelative no stick aimed and the move-stick
fallback (§4) did not apply, so the aim fell through to the mouse aim, when the deprojected cursor gave one, or the
flattened camera forward. The aim snapped away from where the player had last aimed. Now, on the gamepad, it keeps
the aim of the previous sample instead. It is the third replaced path of §12, the idle one, applied to this scheme.
The other two stay as they were: here the fallback aims along the left stick, which is this scheme's "the left
stick moves and aims", and the back-stop zone (§11) exists only in AimRelativeSwapped.

**The decision.** `dInput::stickRouting::aimRelativeIdleHoldsLastAim` in `InputMapping/StickRouting.h`, a sibling
of §12's `holdsLastAim`, so that the swapped scheme's decision and its tests stay exactly as they were. It is a pure
function of the stick sources, the scheme, the legacy swap, the fallback toggle, the gamepad latch, the two
deadzones and the back-stop magnitude; it reads no global. It is true when all of these hold:

* the scheme is `AimRelative`;
* `feedsAim` and `lastInputWasGamepad` are both true, the same two gates as §12's decision;
* the sticks are routed with `routeSticks`, and the routed aim stick is not past `aimDeadzone` and the routed move
  is not past `moveDeadzone`. It takes the legacy swap because this scheme honours it: with it off the routed move
  is the movement keys plus the left stick and the routed aim is the right stick, and with it on the two are
  exchanged (§4). "Both sticks released" therefore means both routed sticks, each against its own deadzone. A held
  D-pad direction is part of the routed move, so it is not idle and the fallback aims along it, as before.

`aimDirection` asks it beside `holdsLastAim`, at the same place in its order (§12): after the camera-look aim and the
aim stick, ahead of the fallback, the mouse aim and the camera forward. With no last aim yet, the idle aim is the
old fallback: the fallback cannot apply with the routed move at rest, so it is the mouse aim if present, else the
camera forward.

**What is unchanged, and why.**

* **The right stick aims.** It is the routed aim stick, and the aim-stick branch comes before the hold. A right stick
  past its deadzone makes the decision false as well.
* **With the right stick released, the left stick moves and aims.** A left stick past the move deadzone makes the
  routed move active, so the decision is false and the fallback aims along it. When it is released, the hold keeps
  the direction it last aimed.
* **Look mode aims where the camera faces (§9).** `cameraLookAim` comes first in `aimDirection`. The hold does not
  change that branch, so the aim while look mode is on is the same as before. When look mode ends with both sticks
  released, the last aim is that camera-look aim, so the hold keeps it.
* **Keyboard and mouse with the latch off.** The decision is false without the latch, so the mouse aims as before.
  As in §12, moving the cursor 8 pixels (`kCursorLatchMinPixels`) from its anchor clears the latch and ends the
  hold; the next stick push past its deadzone sets it again.
* **The movement direction and speed.** The decision implies the gamepad fallback of `moveDirectionWorld`: the same
  toggle and latch, and the routed aim stick not past the aim deadzone, by the same `length(routed.aim) >
  aimDeadzone` test on the same routed vector. So while the hold applies the move is camera-relative, never turned
  around the held aim, as in §12. The routed move is at most the move deadzone, so the move is zero, or, at exactly
  the deadzone, the same camera-relative move as before.
  * This is why the decision requires `feedsAim`. Without that gate, with the fallback off and the left stick
    exactly on the move deadzone, the move would turn around the held aim instead of the old one.
* **Schemes 0, 2 and 3.** The decision is false outside AimRelative; scheme 3 still decides through `holdsLastAim`
  alone.

**The last aim** is the same one as §12's: the live `lastAim` of og-brawler's `BrawlerInputCollection` (Unreal's
component member until og-brawler-bevy task 17a), set from every staged sample with an input component, whatever the
scheme. This task needed no change to it. One consequence: switching into AimRelative with both sticks released keeps the
previous scheme's last aim. As in §12, Unreal's input component, and the collection it holds, survives a ring-out
respawn, so the brawler respawns facing the aim it had before.

**The tests.** `StickRoutingTest.cpp` in og-brawler-tests, six cases tagged [AimHold] and named "scheme 1":

* the decision: true with both routed sticks at rest, up to exactly each deadzone, with and without the legacy swap
  and with and without a mouse aim, where the aim is the held one and the old aim is not; false with either routed
  stick active, with a D-pad direction held, with the fallback off, with the latch on keyboard and mouse, and in the
  other three schemes;
* frame sequences in the component's order: aim with the right stick, release both sticks for 1, 30 or 600 frames
  (the sticks resting at zero, inside their deadzones, or the left stick exactly on the move deadzone): every frame
  keeps the right stick's aim; move with the left stick and release it: the idle frames keep its last direction;
* the right stick aims, and the left stick alone moves and aims, as before;
* look mode aims where the camera faces, as before, and the idle frames after it keep that aim;
* with the latch off the mouse aims, as before; idle before any aim is the old fallback; with the fallback off the
  aim is as before.

Every frame-sequence case also compares the move with the cdff6e1 transcription of §12, frame by frame. The
193,536-case grid of §12 excludes this hold from its aim comparison only where a last aim exists, and counts it: 204
combinations (scheme 1, the fallback on, the latch set, look mode off, the idle routed sticks of the grid, two
cameras, three mouse aims and the two present last aims). The move is unchanged in all of them.

Seen failing (task 2): with `aimRelativeIdleHoldsLastAim` always false (idle falls back to the mouse aim or the camera
forward), the six scheme 1 cases fail and the grid passes. `BrawlerControlsHudTest.cpp` pins the scheme's help text
(`ControlModeTexts-rationale.md` §5).

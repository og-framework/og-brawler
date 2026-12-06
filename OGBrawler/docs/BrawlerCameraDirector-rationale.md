<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: TQuat::Inverse -- Unreal Engine 5.6 method (Math/Quat.h), outside every scan root -->
<!-- lint-external-ref: TQuat::RotateVector -- Unreal Engine 5.6 method (Math/Quat.h), outside every scan root -->
<!-- lint-external-ref: TBox -- Unreal Engine 5.6 type (Math/Box.h), outside every scan root -->
<!-- lint-external-ref: FRotator::Quaternion -- Unreal Engine 5.6 method (Math/Rotator.h, Private/Math/UnrealMath.cpp), outside every scan root -->
<!-- lint-external-ref: VectorSinCos -- Unreal Engine 5.6 SIMD function (Math/UnrealMathSSE.h), outside every scan root -->
<!-- lint-external-ref: FRotator3d::Quaternion -- Unreal Engine 5.6 method (Private/Math/UnrealMath.cpp), outside every scan root -->
<!-- lint-external-ref: FRotator::Equals -- Unreal Engine 5.6 method (Math/Rotator.h), outside every scan root -->
<!-- lint-external-ref: APlayerCameraManager::UpdateCamera -- Unreal Engine 5.6 method (PlayerCameraManager.cpp), outside every scan root -->
<!-- lint-external-ref: BlendViewInfo -- Unreal Engine 5.6 FMinimalViewInfo method (CameraTypes.h), outside every scan root -->
<!-- lint-external-ref: bLockOutgoing -- Unreal Engine 5.6 FViewTargetTransitionParams field (PlayerCameraManager.h), outside every scan root -->
<!-- lint-external-ref: OgbCamera.h -- og-brawler-bevy file, another repository, outside every scan root -->
# `BrawlerCameraDirector.h` — rationale

og-brawler's `OGBrawler/Presentation/BrawlerCameraDirector.h` holds the camera decisions both engines make: which view
the screen shows, when the solo camera is re-seeded, the solo camera's input and boom values, the shared camera's lens
and its group framing and follow. It was moved down from Unreal by og-brawler-bevy task 48 (2026-12-02); the
prohibitions are in `BrawlerCameraDirector-guards.md`.

## 1. Two layers

* **Free functions (moved from Unreal).** `viewFor`, `reseedsSoloCamera`, `soloSeed`, `soloCameraInput`, `soloBoom`,
  `sharedLens` and `frameGroup<Math>`. Each is a block that sat in an Unreal tick function, moved with its arithmetic
  and its order unchanged (step (a) of the task moved them verbatim; ≥ 95 % of the lines that left Unreal are equal
  here after the declared renames). Unreal calls them from the same places as before: the controller's
  `computeDesiredViewTarget` and `refreshViewTarget`, the character's `seedCameraBoomAtIsoRotation`, `Tick` and
  `applyCameraStateToBoom`, and `ASharedIsometricCameraActor::Tick`. No call moved to another tick, so the frame
  placement task 62's order check pins is unchanged (the B4 latency guard).
* **`Director<Math>` (for an engine with no camera framework).** One object that owns what Unreal's actors and its
  camera manager own: one solo rig per local brawler, the shared camera, and the view-target blend. Bevy (task 57)
  calls `step` once per frame. Unreal does not use it: it keeps its spring arm, its camera actor and
  `SetViewTargetWithBlend`.

## 2. The view policy

`viewFor(n)`: no local brawler, no view; one, Solo; two or more, Shared (`brawlerControlsHud::CameraView`, the enum the
HUD already uses). Unreal's controller counts the locally controlled `AOGBrawlerUECharacter`s and maps Solo to the first
one found and Shared to the shared camera actor.

`reseedsSoloCamera` is the co-op §6.7 leave case: Shared→Solo puts the remaining brawler's camera back at the iso angle,
once (G-02). A join gives Solo→Shared on the frame the second brawler is first listed, and a refused join never lists a
second brawler, so the view stays Solo.

## 3. The math policy

`frameGroup` is a template on a math policy, because its arithmetic is Unreal's own: an `FBox` over the brawler
positions, its eight corners rotated into camera space by the inverse camera quaternion, and the box centre moved back
along the camera forward. To stay exact on Unreal, Unreal instantiates it with its own kernels
(`cameraMathUImpl::UnrealCameraMath` in root `Source/OGBrawlerUnreal/CameraMathUImpl.h`: `FVector`, `FQuat`, `FBox`,
`TArray<FVector>`): the same calls in the same order as the block it replaced.

`GlmCameraMath` is the engine-free policy, in double. Each member transcribes UE 5.6's scalar code:
`TQuat::Inverse` (`(-X, -Y, -Z, W)`), `TQuat::RotateVector` (`T = 2 (Q × V)`, `V + W T + Q × T`, in that order),
`GetForwardVector` (`RotateVector((1, 0, 0))`), `TBox`'s point constructor and `operator+=` (`FMath::Min`/`Max` as
`<=`/`>=` selects), `GetVertices` (the same corner order), `GetCenter` (`(Min + Max) * 0.5`) and `GetExtent`
(`0.5 * (Max − Min)`). `BrawlerCameraDirector.TheGlmPolicyFramesAGroupBitForBitAsUnrealsKernels` runs both policies on
the same inputs in the Unreal test target and compares every output bit for bit.

**The quaternion is an input.** `frameGroup` takes the camera quaternion and its forward vector instead of building them
from a rotator: on Windows `FRotator::Quaternion` uses the SIMD `VectorSinCos`, which no glm code reproduces bit for
bit. Unreal passes `GetActorQuat()` and `GetActorForwardVector()`, which is what its block read. `GlmCameraMath::quatOfRotator`
is UE's scalar `FRotator3d::Quaternion` (`FMath::Fmod`, then `FMath::SinCos`, which for doubles is `sin` and `cos`); it
agrees with Unreal's to 1e-15 at the tested rotators, which is all the `Director` needs.

**No `VInterpTo` in the policy.** The follow step was already engine-free: `dAttackCameraBehaviour::followStep` is
`FMath::VInterpTo` transcribed in `glm::dvec3` (`DAttackCameraFollowTest.cpp` pins it against the engine), so both
policies call it.

## 4. The settings

`Settings` is every `og.cam.*` / `og.iso.*` value as one struct. Unreal does not read it: it keeps its console variables
and actor properties and resolves them as before (an og.iso console variable of 0 means "use the actor property"); the
struct's defaults are what that resolution gives with every console variable at its default.

| Field | Default | Source |
|---|---|---|
| `orbit` | `dAttackCameraBehaviour::OrbitCameraSettings{}` | the `og.cam.*` console variables' defaults, which are the same `k` constants (`AOGBrawlerUECharacter::orbitCameraSettingsFromCVars`) |
| `invertMouseX` | `kInvertMouseX` (false) | og.cam.invertMouseX's default (not an `OrbitCameraSettings` field; the input assembly reads it) |
| `iso.pitchDeg`, `iso.yawDeg` | −60, 0 | `ASharedIsometricCameraActor::m_pitchDegrees` / `m_yawDegrees` (og.iso.pitch / og.iso.yaw 0) |
| `iso.framing.fovDeg` | 11.33 | `m_fovDegrees` (og.iso.fov 0) |
| `iso.framing.fovAxis` | `dAttackCameraBehaviour::kFovAxis` | og.iso.fovAxis's default |
| `iso.framing.marginH`, `marginV` | 400, 300 cm | `m_marginHCm`, `m_marginVCm` |
| `iso.framing.minDist`, `maxDist` | 2000, 25000 cm | `m_minDistanceCm`, `m_maxDistanceCm` |
| `iso.matchSolo` | true | og.iso.matchSolo's default (1) |
| `iso.follow` | deadzone 100, stop 10 cm, lerp 6 | `m_positionDeadzoneCm`, `m_positionStopCm`, `m_positionLerpSpeed` |
| `viewBlendSeconds` | 0.25 | `AOGBrawlerPlayerController::m_viewTargetBlendSeconds` |

The actor's and the controller's property defaults are these constants (`kIso*`, `kViewBlendSeconds`), so the two
cannot drift. `BrawlerCameraDirector.TheSettingsDefaultsAreTheShippedValuesAndTheSightReadout` pins the values and the
`[Camera.sight]` readout of a default PIE session at 16:9 (boom 25 m, solo FOV 65.810° × 40.000°, horizon FOV 89.160°,
matched iso FOV 65.810°, margins 16.176 m × 9.099 m).

## 5. The `Director`

`step(frame)` runs Unreal's frame in Unreal's order:

1. **The view policy** (Unreal: the controller's `refreshViewTarget`). The desired target is the first listed brawler's
   rig for Solo and the shared camera for Shared; the shared camera is created the first time it is wanted and is kept.
   A re-seed (G-02) happens here, before the rigs step. Then `setViewTarget` applies the desired target with
   `SetViewTarget`'s decision table (Unreal: `SetViewTargetWithBlend` at the end of `refreshViewTarget`): the pending
   target again does nothing, the committed target again aborts the pending blend, a new target with a blend time
   starts a blend.
2. **The solo rigs** (Unreal: every local character's `Tick`). A brawler listed for the first time is seeded; every
   listed brawler's rig is stepped every frame, in either view, as Unreal's characters are; a rig whose brawler is no
   longer listed is dropped.
3. **The shared camera** (Unreal: `ASharedIsometricCameraActor::Tick`, which ticks every frame once spawned). It starts
   where Unreal spawns it: at the world origin, at the iso rotation and with the 16:9 FOV its constructor sets. Its FOV is written only
   when it differs by more than `FMath::IsNearlyEqual`'s 1e-8, its rotation only when it differs by more than
   `FRotator::Equals`'s 0.01°, and it frames all listed brawlers.
4. **The camera manager** (Unreal: `APlayerCameraManager::UpdateCamera`), in `updateCamera`: the blend that step 1
   started. While a blend runs, the time left drops by the frame time first; while it
   is above zero the view is `BlendViewInfo` of the outgoing and the incoming view at weight
   `(blendTime − left) / blendTime` (`VTBlend_Linear`): the location lerped, the rotator moved by the weight times the
   normalized rotator difference, the FOV lerped. The outgoing target keeps updating during the blend
   (`bLockOutgoing` is false). When the time runs out the incoming target is committed.

**The output** is in the sim frame and metres: the eye, the rotation, the horizontal FOV (Unreal renders FieldOfView as
the horizontal FOV, `AspectRatio_MaintainXFOV`), the vertical FOV at the frame's aspect, the solo boom length (0 for the
shared view), and whether a blend or a re-seed happened this frame. The solo eye is the spring arm's end:
`orbitCameraView::eyePose` of the boom rotator and arm length (`OrbitCameraView-rationale.md`).

**What differs from Unreal, on purpose.**
* **The first target** is assigned without a blend. Unreal's first view target comes from the controller's possession
  path with its own blend and camera-manager start; there is nothing on screen before it to blend from.
* **No collision sweep** on the spring arm. Unreal's `CameraBoom` probes for collision; the `Director` gives the
  unswept arm end. A Bevy caller that wants the sweep shortens `boomLengthMetres` itself (note for task 57: og-brawler-bevy's
  `OgbCamera.h` rig sweeps today).
* **Every frame.** Unreal asks the view policy only on possession, join and leave events; the `Director` asks every
  frame. With the same roster the answer is the same, so the targets are the same.
* **The solo target is the first listed brawler**, and it is treated as the viewer's own pawn
  (`desiredIsOwnBrawler` true): one screen, one camera.
* **A vanished target.** If the committed or pending target's rig is gone, the frame shows the other one (or no view);
  Unreal would reset a destroyed target to the controller.

## 6. Tests

`og-brawler-tests` `BrawlerCameraDirectorTest.cpp` (`[CharacterViz][CameraDirector]`, rationale in its docs): the
settings defaults, the view policy, the re-seed truth table, five golden scripts pinned by hash (Solo, and Solo with
`invertMouseX`; Shared with two and with four brawlers; Solo→Shared→Solo), with look held, mouse and aim-stick input and
an unsupported-ground window so `soloCameraInput` and `soloBoom` are exercised, each also run with one setting one float
step off to show the hash moves, the
co-op join, leave and refused-join cases, the solo eye against `orbitCameraView::eyePose`, the spring arm at four
corners, and the two policies against each other. `PresentationReplayTest.cpp` replays Unreal's recorded camera inputs
through these functions at 0 ulp.

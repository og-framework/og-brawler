<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: APlayerCameraManager::GetViewTarget -- Unreal Engine 5.6 method (PlayerCameraManager.cpp), outside every scan root -->
# `BrawlerCameraDirector.h` — guards

Prohibitions with a tagged site in og-brawler's `OGBrawler/Presentation/BrawlerCameraDirector.h`. Ids are opaque, stable, and
retired rather than reused. The reasoning lives in `BrawlerCameraDirector-rationale.md`.

**If this file and the source disagree, the source is authoritative and this file is stale.**

Both entries moved here from Unreal with og-brawler-bevy task 48 (2026-12-02), when the code they guard moved: G-01 was
root `Source/OGBrawlerUnreal/docs/OGBrawlerUECharacter-guards.md` G-19, and G-02 was
`Source/OGBrawlerUnreal/docs/OGBrawlerPlayerController-guards.md` G-09. Each keeps its shipped text; only the site and
the names of the values changed. Both old ids are retired in their files.

---

## G-01 — the orbit camera's input: the mouse sum goes in as-is, and the aim stick's Y is negated

**Site:** the `return dAttackCameraBehaviour::OrbitCameraInput{ ... }` statement in `soloCameraInput`.

**Moved from** Unreal `OGBrawlerUECharacter-guards.md` G-19 (new guard, og-attackstatetransition-cleanup task 9,
2026-10-04; it replaced no comment, so it has no `>` block). Its text, with the names as they are here
(`controls.lookUnits` is Unreal's `consumeLookStick()`, `controls.aimStick` its `getAimStick()`):

⛔ **DO NOT MULTIPLY THE MOUSE VALUE BY THE FRAME TIME, NORMALIZE IT OR THRESHOLD IT, AND DO NOT PASS THE AIM STICK
WITHOUT NEGATING ITS Y.**

* **The mouse.** Unreal's `consumeLookStick` returns the Look action values summed since the previous `Tick`: a
  displacement, already scaled by the engine's mouse sensitivity. `dAttackCameraBehaviour::integrate` turns it into
  degrees with no time step (`DAttackCamera-guards.md` G-01). A frame time here makes mouse look depend on the frame
  rate again, and a normalize or a threshold brings back the dead zone that made slow mouse movement do nothing. The
  only change allowed here is the sign of x (`invertMouseX`, Unreal's og.cam.invertMouseX).
* **The stick.** Unreal's input component stores every stick with up as −Y (`onMoveStick`, `onAim`, and §3 of
  `OGBrawlerInputCollectionComponent-rationale.md`, which holds that statement since og-brawler-bevy task 17a). The orbit
  camera takes y up. Without the minus, stick
  up looks DOWN with the default settings, and og.cam.invertStickY does the opposite of its name.

**Consequence.** No error and no log: the camera turns the wrong way, or at a frame-rate-dependent speed.

**Checked (2026-12-02).** `consumeLookStick` returns and clears `m_lookStick`, the sum (`OGBrawlerInputCollectionComponent.h`);
`onAim` stores (X, Y) as it arrives and `onMoveStick` stores (X, −Y), so both yield stick-up = −Y in storage
(`OGBrawlerInputCollectionComponent.cpp`; corrected 2026-12-02 by og-brawler-bevy task 17a, which read "both store
(X, −Y)"); `DAttackCamera-guards.md` G-01 is the
mouse term's guard. A caller passes the raw values: Unreal's `AOGBrawlerUECharacter::Tick` does, under its own guard
(`OGBrawlerUECharacter-guards.md` G-23). A Bevy caller passes its aim stick with up as −Y, as Unreal stores it, and the
mouse as a displacement; a caller that negates the stick itself turns the camera the wrong way.

**What breaks if the tag moves.** `DAttackOrbitCamera.SignPins` pins the og-brawler side of both conventions.
`PresentationReplay.TheRecordingsInTheReplayDirReplayAtZeroUlp` replays Unreal's recorded raw values through this
function and compares the input Unreal built, bit for bit; it runs only with a recording directory set.

---

## G-02 — the solo camera is re-seeded only on the iso-to-solo transition

**Site:** the `return desiredIsOwnBrawler && viewingShared && !blendToDesiredPending;` expression in `reseedsSoloCamera`.

**Moved from** Unreal `OGBrawlerPlayerController-guards.md` G-09 (og-brawler-bevy task 59). **Was, in source** (the
comment G-09 replaced):

> Iso -> solo: re-seed the solo camera at the iso angle (user decision, og-attackstatetransition-cleanup
> task 9). Only on the transition itself: the shared camera is the current view target and no blend to the
> pawn is already pending, so a refresh of an already-solo view keeps the player's angle. Rationale:
> Source/OGBrawlerUnreal/docs/OGBrawlerUECharacter-rationale.md section 14.

**The prohibition.** ⛔ Do not drop either the shared-camera condition or the pending-blend condition.

**The consequence.** Unreal's `refreshViewTarget` runs on every possession change of every local controller (the
fan-out). Without the conditions, every such refresh of an already-solo view would snap the player's orbit camera back
to the iso angle. The `Director` asks every frame, so there a dropped condition re-seeds on every frame.

**Checked (2026-12-02).** Unreal tests `desired == GetPawn()` first and asks `reseedsSoloCamera` only when it holds
(passing `true`), so `GetViewTarget()` runs under the same condition as before task 48; it then passes whether
`GetViewTarget()` is the shared camera and whether the camera manager's pending target is the desired one
(`AOGBrawlerPlayerController::refreshViewTarget`);
`APlayerCameraManager::GetViewTarget` returns the pending target while a blend runs (UE 5.6), so "viewing shared" is true
during a blend toward the shared camera. The `Director` passes the same three facts from its own targets.

**What breaks if the tag moves.** `BrawlerCameraDirector.TheSoloCameraReseedsOnlyWhenLeavingTheSharedViewWithNoBlendToItPending`
pins the truth table, and `BrawlerCameraDirector.ALeaveSwitchesToSoloAndReseedsTheSoloCamera` counts one re-seed in the
Solo→Shared→Solo script.

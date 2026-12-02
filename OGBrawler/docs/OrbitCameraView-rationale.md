<!-- SPDX-License-Identifier: BUSL-1.1 -->
<!-- lint-external-ref: cpp/capi/OrbitCameraView.h -- og-brawler-bevy file, another repository, outside every scan root -->
<!-- lint-external-ref: docs/OgbCamera-rationale.md -- og-brawler-bevy file, another repository, outside every scan root -->
<!-- lint-external-ref: OgbCamera.TheEyeIsUnrealsSpringArmEndAtFourCorners -- og-brawler-bevy Catch2 case (cpp/capi/tests/OgbCameraTest.cpp), another repository -->
# `OrbitCameraView.h` — rationale

og-brawler's `OGBrawler/Presentation/OrbitCameraView.h` (namespace `orbitCameraView`) does the spring arm's job for an
engine that has none: from the solo camera's view pitch and yaw, its boom length in Unreal centimetres and the pivot in
the sim frame, `eyePose` gives the eye, the camera rotation and its forward, in the sim frame and metres. It has no
prohibitions, so it has no guards file.

## 1. Where it came from

og-brawler-bevy wrote it as `cpp/capi/OrbitCameraView.h` (task 16) and og-brawler-bevy task 48 lifted it here unchanged,
so the `BrawlerCameraDirector` can place the solo eye. The differences from the og-brawler-bevy file: the docs pointer
line (`docs/OgbCamera-rationale.md` became this file) and CRLF line endings (every og-brawler Presentation header is
CRLF). Task 57 switches og-brawler-bevy from its copy to this one.

## 2. What it computes

* `ueRotatorAxes(pitch, yaw)` is the X, Y and Z axes of `FRotator(pitch, yaw, 0)` in Unreal axes (forward
  `(cp cy, cp sy, sp)`, right `(−sy, cy, 0)`, up `(−cy sp, −sy sp, cp)`), in double with `std::sin`/`std::cos`.
* `eyePose(viewPitchDeg, viewYawDeg, boomLengthCm, pivot)` uses the boom rotator Unreal's character writes,
  `FRotator(−viewPitchDeg, viewYawDeg, 0)`, and puts the eye at the arm's end, `pivot − forward × boom / 100` metres: an
  unswept `USpringArmComponent` with no offsets and no lag. The rotation maps the camera's right, up and back
  (−forward) to the sim frame, so the camera looks down its −Z as a glm/Bevy camera does.
* `simDirectionOfUe` and `ueDirectionOfSim` change axes with `simFrame::kForward`, `kRight` and `kUp`; the scale is
  `simFrame::kUeCentimetresPerUnit`.

## 3. Tests

`BrawlerCameraDirector.OrbitCameraViewIsUnrealsSpringArmEndAtFourCorners` (og-brawler-tests) checks `eyePose` against a
hand-computed spring arm at four pitch/yaw corners (10°/0°, 80°/90°, 45°/−135°, 60°/200°): the eye to 1e-4 m, the forward to
1e-6, the rotated axes to 1e-5, and the arm length to 0.05 cm. It is og-brawler-bevy's
`OgbCamera.TheEyeIsUnrealsSpringArmEndAtFourCorners`, which stays in og-brawler-bevy.

<!-- SPDX-License-Identifier: BUSL-1.1 -->
# BrawlerPresentation — rationale

Source: `OGBrawler/Presentation/BrawlerPresentation.h`. Guards: `BrawlerPresentation-guards.md` (G-01 … G-03). Tests:
og-brawler-tests' `PresentationDrawListTest.cpp` (the pass, against a copy of the pass's sequence and through the draw
list; with `RadialDrawPinsTest.cpp` and `ProjectileDrawPinsTest.cpp`, each group's calls, §3), `PresentationConceptTest.cpp` (the concept the pass reads the session through, the facing rule, `poseFrameOf`) and
`PresentationRegistrationTest.cpp` (`registerVizVolumes`, and the pose's active attack sequence).

## 1. What it is for

The brawler's per-frame visualization pass, engine-free, so that every host draws the same calls from one function
(og-brawler-bevy task 35, 2026-12-01; research R2 §4 and §8.2 P3). Until task 35 the pass was the body of Unreal's
`UOGBrawlerSimulatableComponent::TickComponent` (`OGBrawlerSimulatableComponent.cpp`, lines 289-424 at commit
e125dc6). It moved with its order, its gates and its early returns; the Unreal lookups became parameters:

| Unreal, before | `visualizeBrawler`'s parameter |
|---|---|
| `vizManager->session()` (the session `AOGBrawlerSimulationManager::instanceFor` found) | `session` (`SessionT&`, §2) |
| `toStorageKey(simCharacterId())` | `ownKey` |
| `m_ownerInputCollection` | `localInput` (`const LocalInputT*`, may be null) |
| `*m_staticData` | `staticData` |
| the five visualization states the component owned | `vizStates` (`BrawlerVizStates`) |
| `DAttackRendererFunctorUImpl rendererFunctorImpl(GetWorld())` | `rendererFunctorImpl` (any functor with the seven-op seam) |
| `LoggingFunctorUImpl loggingFunctor(...loggingEnabled)` | `loggingFunctor` |
| the cvars `OGBrawler.Viz.Movement` and `DAttackTargetVisualization.legacyEnemyRangeArcsEnabled` | `options` (`PresentationOptions`) |
| `DeltaTime` | `deltaTime` |

`dAttackMachineSimulation::g_movementScheme` is read inside the pass, as before, once per pass into the viz context
(§3): it is og-brawler's own global, not an Unreal lookup, and every host shares it.

Unreal keeps the manager lookup above the pass and the input-history poll below it. The poll feeds the screen-space
input-history display, an Unreal HUD that R2 §6.4 leaves in Unreal until a screen-space draw list exists (its P5). The
poll needs three things the pass computed, so the pass returns them as `VisualizedFrame`: the display state it drew
(`state`, null when it drew nothing), the visualization input it selected (`vizPlayerInput`) and the snapshot's tick
(`predictionTick`). A null `state` is the pass's early return, and Unreal returns there too, as before.

`registerVizVolumes` builds the visualization states that need a query volume, over a volume a host's registrar
registers (called by Unreal's `initializeWithManager`; inlined there before A18). It is idempotent: once the
states hold the volume's id, a further call registers nothing, and a failed registration leaves them empty for the
host's retry.

**Measured share** (`impl/tasks/35/moved_check.py`, in the initiative workspace): of the 117 code lines of the pre-move
block, 110 are in `visualizeBrawler` verbatim after whitespace and the table's spellings are normalised (94.0 %). Three
of the other seven did not leave Unreal: the `ownKey` line and the two functor constructions are still in `TickComponent`,
as the call's arguments. Of the 114 lines that left, 110 moved verbatim (96.5 %). The four that changed: the block's
opening brace (the function body now), the two unread locals `moveStick` and `moveDirectionWorld` (deleted; the dead
reads had no side effect, §3), and the `tmpAimInput` line, which now asks the facing rule (§6).

## 2. The session concept, and why it is a template

og-brawler is tier 2 of the module tiers (`tools/lint/module_tiers.psd1`); og-sim-session, where the session's runtime and
display snapshot live, is tier 3, and the tier lint forbids the include. So the pass names no session type: it reads the
session through template parameters, and the dependent names compile without the include. What the pass calls:

* `session.hasGameThreadVizWorld()` — the first gate. False on a peer with no game-thread viz world (in Unreal: an
  authority, which steps on the runner since og-session-runtime task 14). Moved from `TickComponent`, where it was the
  gate og-input-latency task P5-20 added.
* `session.runtime().findDisplayVizState(ownKey)` — the character's display state (`const simulatableBrawler::AllState*`,
  null when the character has no entry); the second gate.
* `session.runtime().getDisplaySnapshot()->clock` — `predictionTick` and `stepDeltaSeconds`, for the projectile pass.
  The pass reads only those two members, so a host's clock type needs only those (`DisplayClockReading` is
  og-sim-session's, and the pass spells it `auto`).
* `session.runtime().getLastRelayedInput(ownKey)` — the remote source (§4).
* `session.editVizQuery()` and `session.getVizReader()` — the viz world's query adapter and body reader, for the target
  and block-prediction passes.

The pass calls each door where Unreal's `TickComponent` called it, and as often: `editVizQuery` once for the target pass
and once more for the block-prediction pass, `getVizReader` once for the block-prediction pass, and those two only when
there is a visualization input. This is not style. Og-simulation-jolt's `JoltTickWorldHost::editVizQuery` and
`getVizReader` count their calls into the shadow-world diagnostics window when diagnostics are compiled in, so resolving a
door once and passing the reference down would change Unreal's diagnostics. `PresentationConceptTest.cpp` pins the call
counts with a counting fake session.

`LocalInputT` needs `hasInputComponent()`, `buildAimDirection()` and `buildLatestVisualizationInput()`, all `const`;
Unreal passes its `UOGBrawlerInputCollectionComponent`. The renderer is any functor with the seven-op seam
(`DAttackRendererFunctorUImpl`'s ops); a functor needs only the ops the visualizations call, and the pass holds it by
value, as every visualization does. The logger needs `logVec3` and `logInt`.

## 3. The pass, in order

1. The viz-world gate, then the display-state gate; either returns `VisualizedFrame{}` with nothing drawn and no other
   door asked (pinned).
2. `buildAimDirection()` when there is an input collection. It is called even when its value is not used (a remote
   character's collection), because Unreal did, and Unreal's development builds check the aim's length in it.
3. `tmpAimInput`: the live aim for a character with live input, else the remote facing (§6).
4. The movement scheme, `dAttackMachineSimulation::g_movementScheme`, read once. Before og-brawler-feature-separation task
   A27 the radial pass read it here, before the visualization input, and Unreal's live input build reads the same global
   (`loadRoutingSettings` in `InputMapping/BrawlerInputCollection.h`), so the read stays before the input.
5. The visualization input (§4).
6. The viz context, `VizContext` (`VizContext-rationale.md`): the scheme, the options, the logger, the visualization
   input, the frame's length, `tmpAimInput` and the renderer, all read-only.
7. **The radial's group** (`brawlerRadial`, `Attacks/Radial/RadialPresentation.h`):
   1. the swing, `visualize2` in an aim-relative movement scheme and `visualize` otherwise;
   2. the aim circle, when there is a visualization input;
   3. the targets, with `options.legacyEnemyRangeArcs`;
   4. the block prediction, when there is a visualization input.
8. **The projectile's group** (`brawlerProjectile::visualize`, `Attacks/Projectile/ProjectilePresentation.h`), on the
   snapshot's tick and step length.
9. **The core's group:**
   1. the aim arrow, when there is a visualization input (`aimArrowVisualization::visualize`, below);
   2. the movement debug pass, when `options.movementVisualization` (guard G-03).

The two unread locals Unreal computed after the aim, the move stick and the world move direction (with `simFrame::kRight`
as the fallback), were dead: nothing read them, and their getters only compute. They were deleted rather than moved.

**Why the draws are grouped.** The user's ruling R1 in og-brawler-feature-separation (the design's Revision 3, §5.7, in
that initiative's workspace outside this repository): each feature's draws are drawn together, one run of the list per
feature, so that each run can be pinned on its own. Task A27 made the change, the one deliberate change of draw order in
that initiative's first stage. Before it the order was the swing, the aim, the projectile, the movement, the targets and
the block prediction. Within each group the calls, their order and their arguments are the ones from before, and the list
holds the same calls.

**The aim's split** (the design's OQ5). Two of the aim indicator's draws show only the input, the aim line and the
move-direction line, so they are the core's (`OGBrawler/Presentation/AimArrowVisualization.h`); the indicator's arcs, its
marker and its weapon are the radial's. The arrow is drawn in the radial's indicator frame with the radial's radii. The
core gets those from `brawlerRadial::aimArrowFrame`, which computes them as `dAttackAimVisualization::visualize` does; the
core reads no radial state itself. `dAttackAimVisualization::visualizeCircle` draws the radial's part, and
`dAttackAimVisualization::visualize` still draws the whole indicator for the tests that call it directly.

**The doors.** Block prediction's `if (vizPlayerInput.has_value())` stays in the core, around the radial's call, so the
session's two doors are asked on the same frames and as often as before (§2). The pass calls them in the arguments of
the feature call that uses them.

**What a feature's function gets.** The context, by `const&`; its own static data (`brawlerRadial::StaticDataSet` or
`brawlerProjectile::StaticDataSet`); the state slices its draws read, each `const`, which the core takes with `get<>` at
the call; the session's doors it uses; and its own visualization state, the only thing it writes. None gets the session,
the whole `BrawlerVizStates`, `simulatableBrawler::StaticData` or `AllState`, and neither feature names the other.

og-brawler-tests pins the order. `PresentationDrawListTest.cpp`'s `VisualizeBrawlerMakesThePreMoveCallSequence` runs a
copy of the pass's sequence, in the grouped order, and the pass over the same 117 scenarios, and requires bit-identical
call streams. Against the list recorded from the code before A27, `RadialDrawPinsTest.cpp`,
`ProjectileDrawPinsTest.cpp` and `PresentationDrawListTest.cpp`'s `TheCoreGroupIsA18sCoreCalls` require each group's
calls bit for bit, and `TheGroupedListDrawsEveryA18CallOnce` requires the same calls overall.

## 4. The render-side input echo

*Moved from Unreal's `OGBrawlerSimulatableComponent-rationale.md` §10, and re-checked.*

**One input source, resolved once per frame.** `vizPlayerInput` is computed once and shared by the aim circle, the
block-prediction pass and the aim arrow, so they can never draw two different samples of the same frame.

**`hasInputComponent()` is the local-versus-remote discriminator** (guard G-01). In Unreal it is true for a locally
controlled character: the bindings it reports are installed by `setupBindings`, which is reached only from
`AOGBrawlerUECharacter::SetupPlayerInputComponent`, which the engine calls only for a locally controlled pawn.

- **Local character:** `buildLatestVisualizationInput()`, sampled live at the frame's rate.
- **Remote character:** the display snapshot's last-known relayed input (guard G-02), the same character's input as the
  authority relayed it and the source the simulation's own prediction of that character resolves from. It is deliberately
  not the per-tick scheduled read: the visualization wants "what is this player doing", not "which input does tick N run
  on", and the scheduled read lags by the schedule.
- Nothing relayed yet answers `std::nullopt`, and the aim circle, the block-prediction pass and the aim arrow are skipped
  for that frame.

`simulatableBrawler::selectVisualizationInput` (`BrawlerVisualizationInputSource.h`) states the rule and samples the live
input only on the local path, lazily. The live sample carries continuous fields only: Unreal builds it with
`simulatableBrawler::makeVisualizationPlayerInput`, which pins both attack buttons off, the input sequence to no match and
the flags to zero, so an attack cannot render-echo. The echo is cosmetic: it reaches the visualizations only. No
connection-tier consult is wired here.

**The authority case.** On an authority the relayed input answers nothing (the relay store exists but is never written
there), so a character with live input on an authority depends on the local path. Since og-session-runtime task 14 no
Unreal authority draws, so in Unreal this case does not arise today; G-01 keeps the rule for a host where it does.

## 5. The display snapshot

The pass draws the display snapshot's copy of the character's state: in Unreal, the end of the last step batch, with the
rendered poses overlaid on every non-root body (`UESimulationSession-rationale.md` §17, OGSimulationUnreal's docs). The
State and DerivedState halves come from the same copy, so the movement pass's probe reading and body pose describe one
tick; the root (movement) body is not overlaid, so the movement pass's outline is the simulation's own belief of that
tick (Unreal's `OGBrawlerSimulatableComponent-rationale.md` §23). The projectile pass takes the snapshot's `predictionTick` and `stepDeltaSeconds`, the clock the session filled from
the simulation's own steps, so its residual-lifetime arithmetic lines up with the simulation's pruning.

## 6. The facing rule (research R2, question Q-R1)

A remote brawler has no live aim on this peer. Unreal has always drawn it as if it aimed at `simFrame::kForward`: its
humanoid faces world forward (`AOGBrawlerUECharacter::Tick`), and the pass hands the radial and target passes the same
`kForward` as `tmpAimInput`. Q-R1 calls this a known bug, and the user ruled that a visible fix ships behind a switch that
stays off until he has looked.

`FacingRule` is that switch, for the presentation layer:

* `FacingRule::LegacyForward`, the default (`kDefaultFacingRule`): `remoteFacingOf` answers `simFrame::kForward`, so the
  pass is equivalent to Unreal's. Unreal passes the default.
* `FacingRule::GuardBody`: the guard body's forward, flattened to the ground plane (`horizontalFacingOf`; `kForward` when
  the flattened length is below `kMinFacingHorizontalLength`, Unreal's humanoid threshold). The guard is posed from the
  character's aim every tick, so this is the remote's last simulated aim.

The rule decides the remote's `tmpAimInput` in the pass and the facing in `poseFrameOf`. A character with live input
always uses its live aim. The target pass uses the aim to filter which defenders' arcs it draws, so the rule is visible
there with the legacy arcs on (pinned).

Unreal's humanoid facing is `OGBrawlerUECharacter.cpp`'s own code and does not read this rule; moving it onto
`poseFrameOf` is a later task's change.

## 7. `poseFrameOf` and `BrawlerPoseFrame`

One per brawler per frame, for a host that draws the body itself (task 16's Bevy host first): the sim id, the tint index
(`vizPalette::tintIndexFor`), flags (`kPoseFlagLocal`, `kPoseFlagSupported`, `kPoseFlagFrozen`, from the movement state's
flags as Unreal's `vizGround` reads them), the root position the host's presenter placed, the facing, the guard body's up,
the machine state and the machine's active attack sequence. Without a display state, or for `SimCharacterId::None`, it answers
`std::nullopt`.

The facing is the rotation about `simFrame::kTurnAxis` that takes `simFrame::kForward` to the horizontal facing. It is
built from a dot and a cross product (the half-angle quaternion, normalised), not from an angle: og-brawler is a sim-trig
root (`tools/lint/sim_trig_lint.ps1`), and the quaternion needs no trigonometry. A facing within
`kOppositeFacingCosineMargin` of straight back is a half turn about the turn axis. The model's own −90° yaw is baked into
`brawlerModel::buildBrawlerModel` (task 34), so a host applies this rotation to the model as it is.

The anim fields R2's sketch lists for host art (timers, sequence ticks, velocities) are not in the frame yet; the first
host that needs one adds it.

## 8. The optimize pair

The header opens `OGSIM_OPTIMIZE_OFF` after its includes and closes `OGSIM_OPTIMIZE_ON` at the end, like the visualization
headers it calls. Unreal's pass compiled unoptimised (the component's file is off to its end, rationale §2 there), and the
pair keeps the moved code the same. The glue does no arithmetic of its own on the drawn values; the arithmetic is in the
visualizations, whose own pairs did not change.

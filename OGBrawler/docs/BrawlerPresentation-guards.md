<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerPresentation.h` — guards

Every prohibition in `OGBrawler/Presentation/BrawlerPresentation.h`. Each entry has an **opaque, stable id**; in the header a
single line `// ⛔G-nn  docs/BrawlerPresentation-guards.md` sits directly above the statement where the forbidden edit
would be typed.

**If this file and the header disagree, the header is authoritative and this file is stale.**

⛔ **An id is never reused.** A guard that is deleted, or that becomes a compile-time check, moves to §R and its number
is spent forever. A retired id may be **named** in prose; it may never again appear as a `⛔G-nn` tag.

⚠ **The id space is per document.** Unreal's `OGBrawlerSimulatableComponent-guards.md` has its own G-01 … G-39; never
cite a bare `G-nn` without saying which document it belongs to.

⭐ The join is machine-checked in both directions by the repository's guard-tag lint. ⚠ It checks that an entry EXISTS,
never that its text is TRUE.

⛔ **Nothing in this file is a rationale.** The narrative lives in `BrawlerPresentation-rationale.md`.

**Provenance.** G-01 and G-02 moved here from Unreal's `OGBrawlerSimulatableComponent-guards.md` (its G-24 and G-25) with
the visualization pass, og-brawler-bevy task 35 (2026-12-01). G-03 is the gate half of that file's G-26, which stays
there for the per-frame read of the switch. Each claim was re-checked against the tree before it moved; the corrections
are under **Correction**.

---

## G-01 — `hasInputComponent()` is the render echo's local-versus-remote discriminator

**Site:** `const bool hasLiveLocalInput = localInput != nullptr && localInput->hasInputComponent();` in
`visualizeBrawler`.

**As shipped (in Unreal's `TickComponent`, before the move):**
> ⛔ hasInputComponent() IS THE LOCAL-vs-REMOTE DISCRIMINATOR -- the host's own pawn is LOCAL.
>
> ⛔ NOT the registration-time ROLE_AutonomousProxy test: that one excludes the host. §10

**The prohibition.** Do not replace this test with a network-role test (Unreal: the registration-time
`ROLE_AutonomousProxy` test in `resolveRegistrationKey`), or with any other "is this the owning client" test.

**Consequence.** A role test is false for a character whose live input sits on an authority (a listen-server host's own
pawn), so that character would draw the relayed input, which nobody relays on an authority, and its aim and
block-prediction passes would be skipped every frame.

**Correction.** The shipped text calls the host's pawn the case this exists for. Since og-session-runtime task 14 no
Unreal authority draws (a listen server starts no session, and a dedicated server has no game-thread viz world), so in
Unreal today the two tests agree on every peer that draws. The prohibition stands for any host whose authority draws a
character with live input, and for the rule's own consistency with `poseFrameOf`, which uses the same test.

---

## G-02 — a remote brawler's echo reads the LAST-KNOWN relayed input, not the scheduled read

**Site:** `const std::optional<simulatableBrawler::PlayerInput> vizPlayerInput = simulatableBrawler::selectVisualizationInput(...);`
in `visualizeBrawler`.

**As shipped (in Unreal's `TickComponent`, before the move):**
> REMOTE proxy: the relay store's LAST-KNOWN input, NOT the per-tick scheduled read. §10

**The prohibition.** The remote source is `session.runtime().getLastRelayedInput(ownKey)`, the display snapshot's
last-known relayed input. Do not swap in the scheduled read (the input a given tick runs on).

**Consequence.** The visualization wants "what is this player doing"; the scheduled read answers "which input does tick
N run on" and lags by the schedule (`BrawlerPresentation-rationale.md` §4).

---

## G-03 — the movement debug draw's gate is a plain early-out on the option, never a conjunct

**Site:** `if (options.movementVisualization)` in `visualizeBrawler`.

**As shipped (in Unreal's `TickComponent`, before the move):**
> ⛔ THE MASTER READ, ALONE, FIRST: with the cvar off this costs one bool read and nothing else.

**The prohibition.** Keep the option the only condition of this `if`. Do not fold it into a condition that first fetches a
slice, walks a list or builds an input.

**Consequence.** The movement draw is the pass's largest: about 80 draw calls per character per frame in og-brawler-tests'
`PresentationDrawListTest.cpp` (a standing brawler records 100 calls with it on and 18 with it off). With the option off it
must cost one bool read; a conjunct behind a fetch makes "off" cost the fetch on every frame for every character.

**Correction.** "First" no longer holds literally: the gate sits last, after the radial's and the projectile's groups
and the aim arrow (the grouped draws, `BrawlerPresentation-rationale.md` §3; the shipped code had it after the radial, aim
and projectile passes), and the host reads the switch into `PresentationOptions` before the pass. What the shipped rule
protects, the price of "off", is unchanged. The per-frame read of the switch is the host's: Unreal's
`OGBrawlerSimulatableComponent-guards.md` G-26.

---

## §R — Retired ids

None yet.

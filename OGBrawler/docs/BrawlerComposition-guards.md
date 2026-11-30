<!-- SPDX-License-Identifier: BUSL-1.1 -->
# `BrawlerComposition.h` — guards

Prohibitions with a tagged site in og-brawler's `OGBrawler/BrawlerComposition.h`. Ids are opaque, stable, and retired rather than
reused. The reasoning lives in `BrawlerComposition-rationale.md`.

**If this file and the source disagree, the source is authoritative and this file is stale.**

Two rules of this header are compile-time checks and need no entry: detection fires before routing (the `firesBefore`
`static_assert` under `SystemsExec`), and Unreal's instantiation keeps its pre-move types and system order (the three
`static_assert`s in root `Source/OGBrawlerUnreal/BrawlerCompositionUImpl.h`). Rationale §3.

---

## G-01 — the composition aliases live inside the struct, and `Simulatables` is their single source of truth

**Tag site:** `BrawlerComposition.h`, directly above `using Simulatables = SimulatableList<SimulatableBrawler>;`, first of the alias
chain inside `template <typename EngineTraitsT> struct BrawlerComposition`.

**The prohibition.** ⛔ Do not hoist the aliases out of `struct BrawlerComposition` to file scope, and do not spell the simulatable
pack anywhere but `Simulatables`: every other alias here derives from it.

**What breaks if the edit is made.**
* **File scope.** og-simulation's core lives in the global namespace, and so would the hoisted names: `Storage`, `NetSync`,
  `InputResolution`, `Reconciliation` and `RenderSnapshot` are far more generic than a brawler-prefixed name. Six of the aliases name
  no engine type (`Simulatables` and those five), so they are the ones a hoist can move without a template parameter. Every file
  that includes this header would then see them at global scope: in og-brawler-unreal that is every includer of
  `BrawlerCompositionUImpl.h` (`BrawlerSessionTraitsUImpl.h` and `OGBrawlerSimulationManager.h` include it), and any engine
  adapter's host that includes it. Only the struct template's name is meant to reach file scope.
* **A second spelling of the pack.** Widen `Simulatables` and the storage, the three peers, the integration executor, the systems
  executor and the manager all follow. An alias that names `SimulatableBrawler` itself does not follow, and the composition then
  disagrees with itself about which simulatables exist.

**Why this is still a tag.** The second half has no compile-time form that is not a restatement of the alias it checks: a
`static_assert` that `Storage` is `apply_t<SimulationObjectStorage, Simulatables>` repeats the alias's own definition and fails on
no edit that keeps the two in step. Unreal's order fence pins today's pack (`SimulatableBrawler` alone) at the Unreal site, so a
widened pack fails it there, but it cannot tell a second spelling from a deliberate widening. No fence was built for the first
half: the form considered, a translation unit that declares the same generic names at file scope after including this header,
would also forbid og-simulation from ever declaring them.

*Moved from `BrawlerCompositionUImpl-guards.md` G-01 (root `Source/OGBrawlerUnreal/docs/`, retired there) by og-brawler-bevy task 1,
with the alias chain. Its predecessor before that was `OGBrawlerSimulationManager-guards.md` G-18. R0 on the tree: the tag sits on
the first alias; `Simulatables` is `SimulatableList<SimulatableBrawler>`; `Storage`, `NetSync`, `InputResolution` and
`Reconciliation` are `apply_t` of it, `IntegrationExec` is `apply_t<IntegrationExecFor, Simulatables>` and `SystemsExec` is built
from it through `SystemsExecFor`; the six aliases `Simulatables`, `Storage`, `NetSync`, `InputResolution`, `Reconciliation` and
`RenderSnapshot` name no `EngineTraitsT` member;
`BrawlerSessionTraitsUImpl.h` and `OGBrawlerSimulationManager.h` include `BrawlerCompositionUImpl.h`, which includes this header.*

---

## §R — Retired ids

None.

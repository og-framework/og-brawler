#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileVisualization.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerProjectile
{

template <typename RendererT, typename ClockT>
void visualize(const RendererT& rendererFunctorImpl, const simulatableBrawler::StaticData& staticData,
    const ClockT& displayClock, const simulatableBrawler::AllState& attackSimAllState,
    brawlerProjectileVisualization::State& projectile)
{
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());
    brawlerProjectileVisualization::Input projectileVisualizationInput(
        rendererFunctorImpl,
        staticData.m_projectileStaticData,
        displayClock.predictionTick,
        displayClock.stepDeltaSeconds);
    brawlerProjectileVisualization::visualize(projectileVisualizationInput,
        (*attackSimState).get<brawlerProjectileSimulation::State>(),
        attackSimAllState.getDerivedState().get<brawlerProjectileSimulation::DerivedState>(),
        projectile);
}

} // namespace brawlerProjectile

OGSIM_OPTIMIZE_ON

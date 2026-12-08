#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileVisualization.h"
#include "OGBrawler/Attacks/Projectile/ProjectileStaticData.h"
#include "OGBrawler/Presentation/VizContext.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerProjectile
{

template <typename RendererT, typename LoggerT, typename ClockT>
void visualize(const brawlerPresentation::VizContext<RendererT, LoggerT>& context, const ClockT& displayClock,
    const brawlerProjectileSimulation::State& projectileState,
    const brawlerProjectileSimulation::DerivedState& projectileDerivedState,
    const brawlerProjectile::StaticDataSet& staticData, brawlerProjectileVisualization::State& projectile)
{
    brawlerProjectileVisualization::Input projectileVisualizationInput(
        context.rendererFunctorImpl,
        staticData.m_projectileStaticData,
        displayClock.predictionTick,
        displayClock.stepDeltaSeconds);
    brawlerProjectileVisualization::visualize(projectileVisualizationInput,
        projectileState,
        projectileDerivedState,
        projectile);
}

} // namespace brawlerProjectile

OGSIM_OPTIMIZE_ON

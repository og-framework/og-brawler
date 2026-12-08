#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attack/DAttackMachineTypes.h"
#include "OGBrawler/Attacks/Radial/DAttackAimVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackBlockPredictionVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackTargetVisualizationTwo.h"
#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"
#include "OGBrawler/Attacks/Radial/RadialStaticData.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Presentation/AimArrowVisualization.h"
#include "OGBrawler/Presentation/VizContext.h"
#include "OGSimulation/QueryGeometry.h"

#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/mat4x4.hpp"
#include "glm/vec3.hpp"

#include <concepts>
#include <optional>
#include <type_traits>
#include <vector>

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerRadial
{

template <typename RendererT, typename LoggerT>
void visualizeSwing(const brawlerPresentation::VizContext<RendererT, LoggerT>& context,
    const dAttackRadialSimulation::State& radialState,
    const dAttackRadialSimulation::InitialConditions& radialInitialConditions,
    const dAttackRadialSimulation::DerivedState& radialDerivedState, const brawlerRadial::StaticDataSet& staticData,
    dAttackRadialVisualization::State& radial)
{
    dAttackRadialVisualization::Input attackCircularVisualizationInput(context.deltaTime,
        context.tmpAimInput,
        context.rendererFunctorImpl,
        context.loggingFunctor);
    if (dAttackMachineSimulation::isAimRelativeFamily(context.movementScheme))
    {
        dAttackRadialVisualization::visualize2(attackCircularVisualizationInput,
            radialState,
            radialInitialConditions,
            radialDerivedState,
            staticData.m_attackSimulationStaticData,
            radial);
    }
    else
    {
        dAttackRadialVisualization::visualize(attackCircularVisualizationInput,
            radialState,
            radialInitialConditions,
            radialDerivedState,
            staticData.m_attackSimulationStaticData,
            radial);
    }
}

template <typename RendererT, typename LoggerT>
void visualizeAim(const brawlerPresentation::VizContext<RendererT, LoggerT>& context,
    const dAttackRadialSimulation::State& radialState,
    const dAttackRadialSimulation::InitialConditions& radialInitialConditions,
    const dAttackRadialSimulation::DerivedState& radialDerivedState, const dAttackGuardSimulation::State& guardState,
    const brawlerRadial::StaticDataSet& staticData, std::optional<dAttackAimVisualization::State>& aim)
{
    if (context.vizPlayerInput.has_value())
    {
        dAttackAimVisualization::Input aimInput(context.deltaTime,
            context.vizPlayerInput->aimDirection,
            context.rendererFunctorImpl,
            context.loggingFunctor,
            context.vizPlayerInput->moveStick,
            context.vizPlayerInput->moveDirectionWorld);

        dAttackAimVisualization::visualizeCircle(aimInput,
            radialState,
            radialInitialConditions,
            radialDerivedState,
            staticData.m_attackSimulationStaticData,
            guardState,
            aim.value());
    }
}

template <typename QueryT, typename RendererT, typename LoggerT>
void visualizeTargets(const brawlerPresentation::VizContext<RendererT, LoggerT>& context, QueryT& vizQuery,
    const dAttackMachineSimulation::State& machineState, const dAttackRadialSimulation::State& radialState,
    const dAttackGuardSimulation::State& guardState, const brawlerRadial::StaticDataSet& staticData,
    std::optional<dAttackTargetVisualizationTwo::State>& target)
{
    dAttackTargetVisualizationTwo::Input attackTargetVisualizationInput(context.deltaTime,
        context.tmpAimInput,
        vizQuery,
        context.rendererFunctorImpl,
        context.options.legacyEnemyRangeArcs);
    dAttackTargetVisualizationTwo::visualize(attackTargetVisualizationInput,
        target.value(),
        staticData.m_attackSimulationStaticData,
        machineState,
        radialState,
        guardState);
}

template <typename ReaderT, typename QueryT, typename RendererT, typename LoggerT>
void visualizeBlockPrediction(const brawlerPresentation::VizContext<RendererT, LoggerT>& context, const ReaderT& vizReader,
    QueryT& vizQuery, const dAttackRadialSimulation::State& radialState, const dAttackGuardSimulation::State& guardState,
    const brawlerRadial::StaticDataSet& staticData,
    std::optional<dAttackBlockPredictionVisualization::State>& blockPrediction)
{
    dAttackBlockPredictionVisualization::Input blockPredInput(context.deltaTime,
        context.vizPlayerInput->aimDirection,
        context.vizPlayerInput->moveStick,
        context.vizPlayerInput->moveDirectionWorld,
        vizReader,
        vizQuery,
        context.rendererFunctorImpl);
    dAttackBlockPredictionVisualization::visualize(blockPredInput,
        blockPrediction.value(),
        staticData.m_attackSimulationStaticData,
        radialState,
        guardState);
}

inline aimArrowVisualization::Frame aimArrowFrame(const dAttackRadialSimulation::State& radialState,
    const dAttackRadialSimulation::InitialConditions& radialInitialConditions,
    const dAttackGuardSimulation::State& guardState, const brawlerRadial::StaticDataSet& staticData)
{
    const glm::mat4 rootTransform = glm::translate(glm::mat4(1.f), radialState.bodyState.position)
                                   * glm::mat4_cast(radialState.bodyState.rotation);
    const DAttackCircle& circle = staticData.m_attackSimulationStaticData.getAttackCircle();
    return aimArrowVisualization::Frame{glm::vec3(rootTransform[3]),
        dAttackVisualizationUtils::aimIndicatorUp(radialInitialConditions, guardState), circle.getOuterRadius(),
        circle.getInnerRadius()};
}

template <typename RegistrarT>
    requires std::same_as<std::invoke_result_t<RegistrarT&, const QueryVolumeDescriptor&>, std::optional<QueryVolumeId>>
bool registerVizVolumes(std::optional<dAttackTargetVisualizationTwo::State>& target,
    std::optional<dAttackAimVisualization::State>& aim,
    std::optional<dAttackBlockPredictionVisualization::State>& blockPrediction,
    const brawlerRadial::StaticDataSet& staticData, RegistrarT&& registrar)
{
    if (target.has_value())
        return true;

    QueryVolumeDescriptor targetVisDescriptor{
        SphereGeometry{staticData.m_attackCircle.getOuterRadius() * 2.f},
        collisionCategory::bodyAndGuard,
        glm::mat4(1.f),
        collisionCategory::queryRouting};

    const std::optional<QueryVolumeId> targetVolume = registrar(targetVisDescriptor);
    if (!targetVolume.has_value())
        return false;
    const std::vector<QueryVolumeId> targetVisualizationVolumeIds{*targetVolume};
    target.emplace(targetVisualizationVolumeIds);
    aim.emplace();
    blockPrediction.emplace(targetVisualizationVolumeIds);
    return true;
}

} // namespace brawlerRadial

OGSIM_OPTIMIZE_ON

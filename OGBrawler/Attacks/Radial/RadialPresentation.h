#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attack/DAttackMachineTypes.h"
#include "OGBrawler/Attacks/Radial/DAttackAimVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackBlockPredictionVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackTargetVisualizationTwo.h"
#include "OGBrawler/Attacks/Radial/RadialStaticData.h"
#include "OGBrawler/CollisionCategoryConstants.h"
#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Presentation/PresentationOptions.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/QueryGeometry.h"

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
void visualizeSwing(float deltaTime, const glm::vec3& tmpAimInput, const RendererT& rendererFunctorImpl,
    const LoggerT& loggingFunctor, const simulatableBrawler::StaticData& staticData,
    const simulatableBrawler::AllState& attackSimAllState, dAttackRadialVisualization::State& radial)
{
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());
    dAttackRadialVisualization::Input attackCircularVisualizationInput(deltaTime,
        tmpAimInput,
        rendererFunctorImpl,
        loggingFunctor);
    if (dAttackMachineSimulation::isAimRelativeFamily(dAttackMachineSimulation::g_movementScheme.load()))
    {
        dAttackRadialVisualization::visualize2(attackCircularVisualizationInput,
            (*attackSimState).get<dAttackRadialSimulation::State>(),
            (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
            attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
            staticData.m_attackSimulationStaticData,
            radial);
    }
    else
    {
        dAttackRadialVisualization::visualize(attackCircularVisualizationInput,
            (*attackSimState).get<dAttackRadialSimulation::State>(),
            (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
            attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
            staticData.m_attackSimulationStaticData,
            radial);
    }
}

template <typename RendererT, typename LoggerT>
void visualizeAim(float deltaTime, const std::optional<simulatableBrawler::PlayerInput>& vizPlayerInput,
    const RendererT& rendererFunctorImpl, const LoggerT& loggingFunctor,
    const simulatableBrawler::StaticData& staticData, const simulatableBrawler::AllState& attackSimAllState,
    std::optional<dAttackAimVisualization::State>& aim)
{
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());
    if (vizPlayerInput.has_value())
    {
        dAttackAimVisualization::Input aimInput(deltaTime,
            vizPlayerInput->aimDirection,
            rendererFunctorImpl,
            loggingFunctor,
            vizPlayerInput->moveStick,
            vizPlayerInput->moveDirectionWorld);

        dAttackAimVisualization::visualize(aimInput,
            (*attackSimState).get<dAttackRadialSimulation::State>(),
            (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
            attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
            staticData.m_attackSimulationStaticData,
            (*attackSimState).get<dAttackGuardSimulation::State>(),
            aim.value());
    }
}

template <typename QueryT, typename RendererT>
void visualizeTargets(float deltaTime, const glm::vec3& tmpAimInput, QueryT& vizQuery,
    const RendererT& rendererFunctorImpl, const brawlerPresentation::PresentationOptions& options,
    const simulatableBrawler::StaticData& staticData, const simulatableBrawler::AllState& attackSimAllState,
    std::optional<dAttackTargetVisualizationTwo::State>& target)
{
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());
    dAttackTargetVisualizationTwo::Input attackTargetVisualizationInput(deltaTime,
        tmpAimInput,
        vizQuery,
        rendererFunctorImpl,
        options.legacyEnemyRangeArcs);
    dAttackTargetVisualizationTwo::visualize(attackTargetVisualizationInput,
        target.value(),
        staticData.m_attackSimulationStaticData,
        (*attackSimState).get<dAttackMachineSimulation::State>(),
        (*attackSimState).get<dAttackRadialSimulation::State>(),
        (*attackSimState).get<dAttackGuardSimulation::State>());
}

template <typename ReaderT, typename QueryT, typename RendererT>
void visualizeBlockPrediction(float deltaTime, const std::optional<simulatableBrawler::PlayerInput>& vizPlayerInput,
    const ReaderT& vizReader, QueryT& vizQuery, const RendererT& rendererFunctorImpl,
    const simulatableBrawler::StaticData& staticData, const simulatableBrawler::AllState& attackSimAllState,
    std::optional<dAttackBlockPredictionVisualization::State>& blockPrediction)
{
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());
    dAttackBlockPredictionVisualization::Input blockPredInput(deltaTime,
        vizPlayerInput->aimDirection,
        vizPlayerInput->moveStick,
        vizPlayerInput->moveDirectionWorld,
        vizReader,
        vizQuery,
        rendererFunctorImpl);
    dAttackBlockPredictionVisualization::visualize(blockPredInput,
        blockPrediction.value(),
        staticData.m_attackSimulationStaticData,
        (*attackSimState).get<dAttackRadialSimulation::State>(),
        (*attackSimState).get<dAttackGuardSimulation::State>());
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

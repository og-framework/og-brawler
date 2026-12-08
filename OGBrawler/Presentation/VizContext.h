#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/VizContext-rationale.md

#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/Presentation/PresentationOptions.h"

#include "glm/vec3.hpp"

#include <optional>

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerPresentation
{

template <typename RendererT, typename LoggerT>
struct VizContext
{
    dAttackMachineSimulation::MovementScheme movementScheme;
    const PresentationOptions& options;
    const LoggerT& loggingFunctor;
    const std::optional<simulatableBrawler::SyncedPlayerInput>& vizPlayerInput;
    float deltaTime;
    const glm::vec3& tmpAimInput;
    const RendererT& rendererFunctorImpl;
};

} // namespace brawlerPresentation

OGSIM_OPTIMIZE_ON

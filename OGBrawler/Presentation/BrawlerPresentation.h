#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerPresentation-rationale.md · docs/BrawlerPresentation-guards.md

#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/BrawlerMovementVisualization.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileVisualization.h"
#include "OGBrawler/BrawlerVisualizationInputSource.h"
#include "OGBrawler/Attacks/Radial/DAttackAimVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackBlockPredictionVisualization.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/DAttackMachineSimulationRuntimeTweakables.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialVisualization.h"
#include "OGBrawler/Attacks/Radial/DAttackTargetVisualizationTwo.h"
#include "OGBrawler/Attacks/Radial/DAttackVisualizationUtils.h"
#include "OGBrawler/Presentation/AimArrowVisualization.h"
#include "OGBrawler/Presentation/VizPalette.h"
#include "OGBrawler/Presentation/PresentationOptions.h"
#include "OGBrawler/Presentation/VizContext.h"
#include "OGBrawler/Attacks/Projectile/ProjectilePresentation.h"
#include "OGBrawler/Attacks/Radial/RadialPresentation.h"
#include "OGBrawler/SimCharacterId.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"
#include "OGSimulation/SimulationFrame.h"

#include "glm/geometric.hpp"
#include "glm/gtc/quaternion.hpp"
#include "glm/vec3.hpp"

#include <cstdint>
#include <optional>
#include <utility>

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerPresentation
{

inline constexpr float kMinFacingHorizontalLength = 1e-3f;
inline constexpr float kOppositeFacingCosineMargin = 1e-6f;

struct BrawlerVizStates
{
    dAttackRadialVisualization::State radial;
    brawlerProjectileVisualization::State projectile;
    std::optional<dAttackTargetVisualizationTwo::State> target;
    std::optional<dAttackAimVisualization::State> aim;
    std::optional<dAttackBlockPredictionVisualization::State> blockPrediction;
};

template <typename RegistrarT>
bool registerVizVolumes(BrawlerVizStates& states, const simulatableBrawler::StaticData& staticData, RegistrarT&& registrar)
{
    return brawlerRadial::registerVizVolumes(states.target, states.aim, states.blockPrediction, staticData.m_radial,
        std::forward<RegistrarT>(registrar));
}

struct VisualizedFrame
{
    const simulatableBrawler::AllState* state = nullptr;
    std::optional<simulatableBrawler::PlayerInput> vizPlayerInput;
    unsigned int predictionTick = 0u;
};

inline glm::vec3 horizontalFacingOf(const glm::vec3& direction)
{
    const glm::vec3 horizontal = simFrame::flatten(direction);
    const float horizontalLength = glm::length(horizontal);
    return horizontalLength > kMinFacingHorizontalLength ? horizontal / horizontalLength : simFrame::kForward;
}

inline glm::vec3 remoteFacingOf(FacingRule rule, const dAttackGuardSimulation::State& guard)
{
    switch (rule)
    {
    case FacingRule::GuardBody:
        return horizontalFacingOf(guard.bodyState.rotation * simFrame::kForward);
    case FacingRule::LegacyForward:
        break;
    }
    return simFrame::kForward;
}

inline glm::quat facingRotationOf(const glm::vec3& horizontalFacing)
{
    constexpr glm::vec3 forward = simFrame::kForward;
    constexpr glm::vec3 turnAxis = simFrame::kTurnAxis;
    const float cosine = glm::dot(forward, horizontalFacing);
    if (cosine < -1.f + kOppositeFacingCosineMargin)
        return glm::quat(0.f, turnAxis.x, turnAxis.y, turnAxis.z);
    const glm::vec3 sine = glm::cross(forward, horizontalFacing);
    return glm::normalize(glm::quat(1.f + cosine, sine.x, sine.y, sine.z));
}

template <typename SessionT, typename LocalInputT, typename RendererT, typename LoggerT>
VisualizedFrame visualizeBrawler(SessionT& session, unsigned int ownKey, const LocalInputT* localInput,
    const simulatableBrawler::StaticData& staticData, BrawlerVizStates& vizStates, RendererT rendererFunctorImpl,
    LoggerT loggingFunctor, const PresentationOptions& options, float deltaTime)
{
    if (!session.hasGameThreadVizWorld())
        return {};

    const simulatableBrawler::AllState* const displayVizState = session.runtime().findDisplayVizState(ownKey);
    if (displayVizState == nullptr)
        return {};
    const auto& displayClock = session.runtime().getDisplaySnapshot()->clock;

    const glm::vec3 aimDirection = (localInput != nullptr) ? localInput->buildAimDirection() : simFrame::kForward;

    const simulatableBrawler::AllState& attackSimAllState = *displayVizState;
    const simulatableBrawler::State* attackSimState = &(attackSimAllState.getState());

    glm::vec3 tmpAimInput = remoteFacingOf(options.facing, (*attackSimState).get<dAttackGuardSimulation::State>());
    if (localInput != nullptr && localInput->hasInputComponent())
        tmpAimInput = aimDirection;

    const dAttackMachineSimulation::MovementScheme movementScheme = dAttackMachineSimulation::g_movementScheme.load();

    // ⛔G-01  docs/BrawlerPresentation-guards.md
    const bool hasLiveLocalInput =
        localInput != nullptr && localInput->hasInputComponent();

    // ⛔G-02  docs/BrawlerPresentation-guards.md
    const std::optional<simulatableBrawler::PlayerInput> vizPlayerInput =
        simulatableBrawler::selectVisualizationInput(
            hasLiveLocalInput,
            [localInput]() { return localInput->buildLatestVisualizationInput(); },
            session.runtime().getLastRelayedInput(ownKey));

    const VizContext<RendererT, LoggerT> context{movementScheme, options, loggingFunctor, vizPlayerInput, deltaTime,
        tmpAimInput, rendererFunctorImpl};

    brawlerRadial::visualizeSwing(context, (*attackSimState).get<dAttackRadialSimulation::State>(),
        (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
        attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(), staticData.m_radial,
        vizStates.radial);

    brawlerRadial::visualizeAim(context, (*attackSimState).get<dAttackRadialSimulation::State>(),
        (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
        attackSimAllState.getDerivedState().get<dAttackRadialSimulation::DerivedState>(),
        (*attackSimState).get<dAttackGuardSimulation::State>(), staticData.m_radial, vizStates.aim);

    brawlerRadial::visualizeTargets(context, session.editVizQuery(), (*attackSimState).get<dAttackMachineSimulation::State>(),
        (*attackSimState).get<dAttackRadialSimulation::State>(), (*attackSimState).get<dAttackGuardSimulation::State>(),
        staticData.m_radial, vizStates.target);

    {
        if (vizPlayerInput.has_value())
        {
            brawlerRadial::visualizeBlockPrediction(context, session.getVizReader(), session.editVizQuery(),
                (*attackSimState).get<dAttackRadialSimulation::State>(), (*attackSimState).get<dAttackGuardSimulation::State>(),
                staticData.m_radial, vizStates.blockPrediction);
        }
    }

    brawlerProjectile::visualize(context, displayClock, (*attackSimState).get<brawlerProjectileSimulation::State>(),
        attackSimAllState.getDerivedState().get<brawlerProjectileSimulation::DerivedState>(), staticData.m_projectile,
        vizStates.projectile);

    if (vizPlayerInput.has_value())
    {
        aimArrowVisualization::visualize(rendererFunctorImpl, vizPlayerInput->aimDirection, vizPlayerInput->moveStick,
            vizPlayerInput->moveDirectionWorld,
            brawlerRadial::aimArrowFrame((*attackSimState).get<dAttackRadialSimulation::State>(),
                (*attackSimState).get<dAttackRadialSimulation::InitialConditions>(),
                (*attackSimState).get<dAttackGuardSimulation::State>(), staticData.m_radial));
    }

    // ⛔G-03  docs/BrawlerPresentation-guards.md
    if (options.movementVisualization)
    {
        brawlerMovementVisualization::Input<RendererT> movementVisualizationInput(
            rendererFunctorImpl);
        brawlerMovementVisualization::visualize(movementVisualizationInput,
            (*attackSimState).get<brawlerMovementSimulation::State>(),
            attackSimAllState.getDerivedState().get<brawlerMovementSimulation::DerivedState>(),
            staticData.m_movementStaticData);
    }

    return VisualizedFrame{displayVizState, vizPlayerInput, displayClock.predictionTick};
}

inline constexpr std::uint32_t kPoseFlagLocal = 1u << 0;
inline constexpr std::uint32_t kPoseFlagSupported = 1u << 1;
inline constexpr std::uint32_t kPoseFlagFrozen = 1u << 2;

struct BrawlerPoseFrame
{
    SimCharacterId simId = SimCharacterId::None;
    std::int32_t tintIndex = 0;
    std::uint32_t flags = 0u;
    glm::vec3 rootPosition{0.f};
    glm::quat facing{1.f, 0.f, 0.f, 0.f};
    glm::vec3 guardUp = simFrame::kUp;
    DAttackState machineState = DAttackState::Idle;
    unsigned int activeAttackSequence = InvalidAttackSequenceId;
};

template <typename RuntimeT, typename LocalInputT>
std::optional<BrawlerPoseFrame> poseFrameOf(const RuntimeT& runtime, SimCharacterId simId, const glm::vec3& presentedRoot,
    const LocalInputT* localInput, FacingRule facingRule = kDefaultFacingRule)
{
    if (simId == SimCharacterId::None)
        return std::nullopt;
    const simulatableBrawler::AllState* const displayVizState = runtime.findDisplayVizState(toStorageKey(simId));
    if (displayVizState == nullptr)
        return std::nullopt;

    const simulatableBrawler::State& state = displayVizState->getState();
    const dAttackGuardSimulation::State& guard = state.get<dAttackGuardSimulation::State>();
    const brawlerMovementSimulation::State& movement = state.get<brawlerMovementSimulation::State>();
    const bool hasLiveLocalInput = localInput != nullptr && localInput->hasInputComponent();
    const glm::vec3 aim = hasLiveLocalInput ? localInput->buildAimDirection() : remoteFacingOf(facingRule, guard);
    const std::uint8_t supportBits = static_cast<std::uint8_t>(
        (movement.flags & brawlerMovementSimulation::kFlagSupportMask) >> brawlerMovementSimulation::kFlagSupportShift);

    BrawlerPoseFrame frame;
    frame.simId = simId;
    frame.tintIndex = vizPalette::tintIndexFor(simId);
    frame.flags = (hasLiveLocalInput ? kPoseFlagLocal : 0u)
        | (supportBits != static_cast<std::uint8_t>(brawlerMovementSimulation::SupportState::Unsupported) ? kPoseFlagSupported : 0u)
        | ((movement.flags & brawlerMovementSimulation::kFlagFrozen) != 0u ? kPoseFlagFrozen : 0u);
    frame.rootPosition = presentedRoot;
    frame.facing = facingRotationOf(horizontalFacingOf(aim));
    frame.guardUp = dAttackVisualizationUtils::guardBodyUp(guard);
    frame.machineState = state.get<dAttackMachineSimulation::State>().m_currentState;
    frame.activeAttackSequence = state.get<dAttackMachineSimulation::State>().m_activeAttackSequence;
    return frame;
}

} // namespace brawlerPresentation

OGSIM_OPTIMIZE_ON

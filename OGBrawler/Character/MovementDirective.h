#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/MovementDirective-rationale.md · docs/MovementDirective-guards.md

#include <cstdint>
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerMovementSimulation
{

// ⛔G-01  docs/MovementDirective-guards.md
inline bool machineFreezesMovement(const dAttackMachineSimulation::State& machineState)
{
    return (machineState.m_currentState == DAttackState::HitFlinch
                && machineState.m_hitReaction == HitReactionKind::Stun)
        || machineState.m_currentState == DAttackState::GuardFlinch;
}

inline bool machineLaunchesMovement(const dAttackMachineSimulation::State& machineState)
{
    return machineState.m_currentState == DAttackState::HitFlinch
        && machineState.m_hitReaction == HitReactionKind::Knockback;
}

inline bool machineLocksMovement(const dAttackMachineSimulation::State& machineState)
{
    return machineState.m_currentState == DAttackState::Attacking;
}

} // namespace brawlerMovementSimulation

namespace brawlerCharacter
{

struct MovementDirective
{
    bool frozen;
    bool launched;
    bool locked;
    uint32_t attackEndTick;
};

inline MovementDirective directiveOf(const dAttackMachineSimulation::State& machineState, bool rooted)
{
    return MovementDirective{
        .frozen        = rooted || brawlerMovementSimulation::machineFreezesMovement(machineState),
        .launched      = brawlerMovementSimulation::machineLaunchesMovement(machineState),
        .locked        = brawlerMovementSimulation::machineLocksMovement(machineState),
        .attackEndTick = machineState.m_attackEndTick };
}

} // namespace brawlerCharacter

OGSIM_OPTIMIZE_ON

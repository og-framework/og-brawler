#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/DAttackMachineSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitDirection.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/geometric.hpp"

namespace brawlerProjectile
{

using brawlerAttack::normalisedXY;

inline glm::vec3 projectileDirectionWorld(const glm::vec3& spawnDir)
{
    return glm::dot(spawnDir, spawnDir) > 0.f
        ? glm::normalize(spawnDir)
        : simFrame::compose(glm::vec2(1.f, 0.f), 0.f);
}

inline void routeProjectileHits(const std::vector<std::pair<unsigned int, SimulatableBrawler*>>& ordered,
                                const std::unordered_map<uint32_t, SimulatableBrawler*>& byRootBodyId,
                                const simulatableBrawler::StaticData& staticData,
                                void (*resolveHitReaction)(const simulatableBrawler::StaticData&,
                                                           const HitReactionSpec&,
                                                           const glm::vec2&,
                                                           const glm::vec3&,
                                                           brawlerInboundHit::DerivedState&))
{
    for (const auto& [attackerId, attackerPtr] : ordered)
    {
        const auto& projState =
            attackerPtr->getAllState().getState().get<brawlerProjectileSimulation::State>();
        const auto& projDetected =
            attackerPtr->getAllState().getDerivedState()
                .get<brawlerProjectileSimulation::DerivedState>().detectedThisTick;
        for (std::size_t slotIndex = 0; slotIndex < projDetected.size(); ++slotIndex)
        {
            const auto& detected = projDetected[slotIndex];
            if (detected.outcome != brawlerProjectileSimulation::SlotOutcome::Hit)
                continue;
            const auto& slot = projState.slots[slotIndex];
            auto found = byRootBodyId.find(detected.struckRootBodyId.value);
            if (found == byRootBodyId.end())
                continue;
            SimulatableBrawler* target = found->second;
            if (target == attackerPtr)
                continue;
            // ⛔G-06  docs/BrawlerHitRoutingSystem-guards.md
            const bool targetFlinching =
                target->getAllState().getState()
                    .get<dAttackMachineSimulation::State>().m_currentState
                == DAttackState::HitFlinch;
            resolveHitReaction(
                staticData,
                targetFlinching ? staticData.m_projectileHitOnFlinchReaction
                                : staticData.m_projectileHitReaction,
                normalisedXY(slot.spawnDir, glm::vec2(1.f, 0.f)),
                projectileDirectionWorld(slot.spawnDir),
                target->editAllState().editDerivedState()
                    .edit<brawlerInboundHit::DerivedState>());
        }
    }
}

} // namespace brawlerProjectile

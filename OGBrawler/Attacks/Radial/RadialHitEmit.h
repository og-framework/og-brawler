#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SimTrig.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attack/HitDirection.h"
#include "OGBrawler/Movement/MovementQueries.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/geometric.hpp"
#include "glm/gtc/matrix_transform.hpp"

namespace brawlerRadial
{

using brawlerAttack::normalisedXY;

inline glm::mat4 attackerAimRotation(const SimulatableBrawler& attacker)
{
    const dAttackRadialSimulation::InitialConditions& ic =
        attacker.getAllState().getState()
            .get<dAttackRadialSimulation::InitialConditions>();
    constexpr glm::vec3 aimFallbackAxis = simFrame::withHeight(glm::vec3(0.f), -1.f);
    static_assert(simFrameDetail::sameBits(aimFallbackAxis, glm::vec3(0.f, -1.f, 0.f)),
        "aimFallbackAxis must stay (0,-1,0) with +0 zeros: the same constant as the machine's near-pole turn axis (not the stored axis, which is toAngleAxis's), used here only when the stored initialAimRotationAxis is zero. "
        "Not simFrame::kTurnAxis or kUp: they are +Y since og-sim-metres-yup task 26, and rotate(a, +Y) is rotate(-a, -Y), a mirrored fallback aim. "
        "Not -simFrame::kUp or kUp * -1.f: their -0 zeros differ from the machine's axis. "
        "Was the chart-P simFrame::kTurnAxis.");
    const glm::vec3 axis =
        (glm::dot(ic.initialAimRotationAxis, ic.initialAimRotationAxis) > 0.f)
            ? ic.initialAimRotationAxis
            : aimFallbackAxis;
    return simTrig::rotate(glm::mat4(1.f), ic.initialAimAngle, axis);
}

inline glm::vec2 attackerAimXY(const SimulatableBrawler& attacker)
{
    constexpr glm::vec4 forward4(simFrame::kForward, 0.f);
    const glm::vec3 aim = glm::vec3(attackerAimRotation(attacker) * forward4);
    return normalisedXY(aim, glm::vec2(1.f, 0.f));
}

inline glm::vec2 directionAwayFromAttacker(const SimulatableBrawler& attacker,
                                           const SimulatableBrawler& target)
{
    const glm::vec3 attackerPosition = brawlerMovement::positionOf(attacker);
    const glm::vec3 targetPosition = brawlerMovement::positionOf(target);
    return normalisedXY(targetPosition - attackerPosition, attackerAimXY(attacker));
}

inline glm::vec3 meleeDirectionWorld(const HitReactionSpec& spec,
                                     const glm::vec3& swingTangent,
                                     const SimulatableBrawler& attacker,
                                     const SimulatableBrawler& target)
{
    const bool authored = spec.directionSource == HitDirectionSource::AuthoredInSwingFrame;
    const bool authoredUsable =
        glm::dot(spec.authoredDirection, spec.authoredDirection) > 0.f;
    OG_CHECK(!authored || authoredUsable,
        "brawlerHitRouting::System::meleeDirectionWorld - a row whose directionSource is "
        "AuthoredInSwingFrame must author a NON-ZERO authoredDirection. Routing normalises "
        "it, so a zero vector is a NaN knockback direction; the row falls back to the "
        "swing tangent instead.");
    if (authored && authoredUsable)
        return glm::normalize(glm::mat3(attackerAimRotation(attacker)) * spec.authoredDirection);
    const glm::vec2 xy = simFrame::planar(swingTangent);
    // ⛔G-08  docs/BrawlerHitRoutingSystem-guards.md
    return glm::dot(xy, xy) > 0.f
        ? glm::normalize(swingTangent)
        : simFrame::compose(directionAwayFromAttacker(attacker, target), 0.f);
}

inline void routeMeleeHits(const std::vector<std::pair<unsigned int, SimulatableBrawler*>>& ordered,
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
        const auto& radialDerived =
            attackerPtr->getAllState().getDerivedState()
                .get<dAttackRadialSimulation::DerivedState>();
        if (radialDerived.getHitsThisTick().empty())
            continue;

        const unsigned int sequenceId =
            attackerPtr->getAllState().getState()
                .get<dAttackRadialSimulation::State>().currenSequenceId;
        OG_CHECK(isRealAttackSequence(sequenceId)
              && sequenceId < staticData.m_hitReactions.size(),
            "brawlerHitRouting::System::preIntegrate - a radial DAMAGING hit was "
            "registered while the attacker's wire currenSequenceId is not a row of "
            "m_hitReactions. The reaction table is indexed by sequence id and the "
            "constructor asserts it covers m_attackSequences, so this is either a hit "
            "raised under the Hadouken sentinel (the radial sim early-returns on it and "
            "must raise none) or a table that stopped matching the sequence list.");
        if (!isRealAttackSequence(sequenceId)
            || sequenceId >= staticData.m_hitReactions.size())
            continue;
        const HitReactionSpec& spec = staticData.m_hitReactions[sequenceId];

        // ⛔G-04  docs/BrawlerHitRoutingSystem-guards.md
        for (const auto& hit : radialDerived.getHitsThisTick())
        {
            auto found = byRootBodyId.find(hit.hitRootBodyId.value);
            if (found == byRootBodyId.end())
                continue;
            SimulatableBrawler* target = found->second;
            if (target == attackerPtr)
                continue;
            // ⛔G-05  docs/BrawlerHitRoutingSystem-guards.md
            resolveHitReaction(
                staticData, spec,
                normalisedXY(hit.swingTangent,
                             directionAwayFromAttacker(*attackerPtr, *target)),
                meleeDirectionWorld(spec, hit.swingTangent, *attackerPtr, *target),
                target->editAllState().editDerivedState()
                    .edit<brawlerInboundHit::DerivedState>());
        }
    }
}

inline void flagGuardBlockedAttackers(const std::vector<std::pair<unsigned int, SimulatableBrawler*>>& ordered)
{
    for (const auto& [attackerId, attackerPtr] : ordered)
    {
        if (attackerPtr->getAllState().getDerivedState()
                .get<dAttackRadialSimulation::DerivedState>().getGuardBlockedThisTick())
        {
            // ⛔G-07  docs/BrawlerHitRoutingSystem-guards.md
            attackerPtr->editAllState().editDerivedState()
                .edit<brawlerInboundHit::DerivedState>().wasGuardBlockedThisTick = true;
        }
    }
}

} // namespace brawlerRadial

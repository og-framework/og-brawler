#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerHitRoutingSystem-rationale.md · docs/BrawlerHitRoutingSystem-guards.md

#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "OGSimulation/SimulatableList.h"
#include "OGSimulation/StorageView.h"
#include "OGSimulation/SimulationTimeContext.h"
#include "OGSimulation/SystemRoleAffinity.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Movement/MovementQueries.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/geometric.hpp"
#include "glm/common.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "OGSimulation/SimTrig.h"
#include "OGBrawler/Attacks/Radial/RadialHitReport.h"
#include "OGBrawler/Attacks/Projectile/ProjectileHitReport.h"

namespace brawlerHitRouting
{
    class System
    {
    public:
        using RequiredSimulatables = SimulatableList<SimulatableBrawler>;

        static constexpr SystemRoleAffinity kRoleAffinity = SystemRoleAffinity::AllRoles;

        void postIntegrate(const SimulationTimeStep& /*step*/,
                           StorageView<SimulatableBrawler> /*view*/,
                           const simulatableBrawler::StaticData& /*staticData*/)
        {
        }

        // ⛔G-01  docs/BrawlerHitRoutingSystem-guards.md
        void preIntegrate(const SimulationTimeStep& /*step*/,
                          StorageView<SimulatableBrawler> view,
                          const simulatableBrawler::StaticData& staticData)
        {
            std::vector<std::pair<unsigned int, SimulatableBrawler*>> ordered;
            view.forEachSimulatable<SimulatableBrawler>(
                [&ordered](unsigned int id, SimulatableBrawler& brawler)
                {
                    ordered.emplace_back(id, &brawler);
                });
            // ⛔G-02  docs/BrawlerHitRoutingSystem-guards.md
            std::sort(ordered.begin(), ordered.end(),
                [](const auto& a, const auto& b) { return a.first < b.first; });

            for (const auto& [id, brawlerPtr] : ordered)
            {
                auto& slice = brawlerPtr->editAllState().editDerivedState()
                    .edit<brawlerInboundHit::DerivedState>();
                // ⛔G-03  docs/BrawlerHitRoutingSystem-guards.md
                slice = brawlerInboundHit::DerivedState{};
            }

            brawlerRadial::routeMeleeHits(ordered, this->m_byRootBodyId, staticData, &System::resolveHitReaction);

            brawlerProjectile::routeProjectileHits(ordered, this->m_byRootBodyId, staticData, &System::resolveHitReaction);

            brawlerRadial::flagGuardBlockedAttackers(ordered);
        }

        void onCharacterRegistered(unsigned int id,
                                   StorageView<SimulatableBrawler> view,
                                   const simulatableBrawler::StaticData& /*staticData*/)
        {
            SimulatableBrawler& brawler = view.get<SimulatableBrawler>(id);
            const uint32_t rootBodyId = brawler.getCharacterBindings().capsuleBodyId.value;
            this->m_byRootBodyId[rootBodyId] = &brawler;
        }

        void onCharacterUnregistered(unsigned int id,
                                     StorageView<SimulatableBrawler> view,
                                     const simulatableBrawler::StaticData& /*staticData*/)
        {
            const SimulatableBrawler* removed = &view.get<SimulatableBrawler>(id);
            for (auto mapIt = this->m_byRootBodyId.begin(); mapIt != this->m_byRootBodyId.end(); )
            {
                if (mapIt->second == removed)
                    mapIt = this->m_byRootBodyId.erase(mapIt);
                else
                    ++mapIt;
            }
        }

    private:
        static void resolveHitReaction(const simulatableBrawler::StaticData& staticData,
                                       const HitReactionSpec& spec,
                                       const glm::vec2& directionXY,
                                       const glm::vec3& directionWorld,
                                       brawlerInboundHit::DerivedState& slice)
        {
            const float dwell = brawlerMovement::knockbackDwell(
                staticData.m_movementStaticData, spec.knockbackSpeed, spec.lockoutDuration);

            const bool knockback = spec.kind == HitReactionKind::Knockback;
            slice.wasHitThisTick = true;
            slice.reactionKind   = spec.kind;
            slice.knockbackSpeed = knockback ? spec.knockbackSpeed : 0.f;
            slice.hitDirectionXY = knockback ? directionXY : glm::vec2(0.f);
            slice.hitDirectionWorld = knockback ? directionWorld : glm::vec3(0.f);
            slice.flinchDuration = knockback ? dwell : spec.lockoutDuration;
        }

        std::unordered_map<uint32_t, SimulatableBrawler*> m_byRootBodyId;
    };
} // namespace brawlerHitRouting

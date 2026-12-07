#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerProjectile
{

inline HitReactionSpec authoredHitReaction()
{
    return HitReactionSpec{ HitReactionKind::Stun, 0.f, 0.65f };
}

inline HitReactionSpec authoredHitOnFlinchReaction()
{
        // [movement-sim task 88] A projectile that hits a target ALREADY in HitFlinch (either
        // reaction kind — user ruling 2026-09-21) launches it instead of stunning it. HAND-AUTHORED:
        // speed 17.89, the user's re-tune of task 88's 20 (the melee knockback's): 17.89^2 / (2 * 40)
        // = 4 m, and the dwell resolves to max(0, 17.89 / launchDecel) = 0.44725 s. Selected in
        // brawlerHitRouting::System branch 3; pinned absolutely in BrawlerHitRoutingTest.cpp.
    return HitReactionSpec{ HitReactionKind::Knockback, 17.89f, 0.f };
}

inline brawlerProjectileSimulation::StaticData authoredStaticData()
{
        // 0.875 s × 8 m/s = 7 m travel distance (T26).
        // 6th arg (T30) = indicatorPersistTicks 20 ≈ 0.333 s at 60 Hz (radial guard-hit feel).
    return brawlerProjectileSimulation::StaticData(8.f, 0.875f, 0.4f, 0.6f, 0.5f, 20);
}

// [og-brawler-feature-separation A8] THE PROJECTILE ATTACK'S STATIC DATA, AS ONE SET: its two hit
// reactions and the projectile simulation's static data, built by the factories above.
// `simulatableBrawler::StaticData` holds one as `m_projectile`; its members of the same names are
// references into it.
class StaticDataSet
{
public:
    StaticDataSet()
        : m_projectileHitReaction{ authoredHitReaction() }
        , m_projectileHitOnFlinchReaction{ authoredHitOnFlinchReaction() }
        , m_projectileStaticData(authoredStaticData())
    {}

    HitReactionSpec m_projectileHitReaction;
    // [movement-sim task 88] The projectile's reaction when the target is already in HitFlinch.
    HitReactionSpec m_projectileHitOnFlinchReaction;
    brawlerProjectileSimulation::StaticData m_projectileStaticData;
};

} // namespace brawlerProjectile

OGSIM_OPTIMIZE_ON

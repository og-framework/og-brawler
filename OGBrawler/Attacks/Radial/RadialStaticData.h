#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <type_traits>
#include <vector>
#include "OGSimulation/OGTypes.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackCircle.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGSimulation/OGAssert.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerRadial
{

inline DAttackCircle authoredCircle()
{
    return DAttackCircle(6.f, 0.9f, 3.f, 0.7f, true, 1.f);
}

inline std::vector<DAttackRadialSequence> authoredSequences()
{
    return std::vector<DAttackRadialSequence>(
            {
                { // from idle to leftAttack
                    {
                        { 0.f, 4.f * PI / 8.f, DAttackRadialSequenceState::WindUp },
                        { 0.3f, 2.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.4f, 1.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.5f, -1.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.6f, -3.f * PI / 8.f, DAttackRadialSequenceState::WindDown }
                    }
                    , 0.1f, simFrame::kTurnAxis
                },
                { // from idle to rightAttack
                    {
                        { 0.f, -4.f * PI / 8.f, DAttackRadialSequenceState::WindUp },
                        { 0.3f, -2.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.4f, -1.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.5f, 1.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.6f, 3.f * PI / 8.f, DAttackRadialSequenceState::WindDown }
                    }
                    , 0.1f, simFrame::kTurnAxis
                },
                { // from leftAttack to leftAttack
                    {
                        { 0.f,   (-16.f * PI / 8.f) + (12.f * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.1f,  (-16.f * PI / 8.f) + (10.f * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.15f, (-16.f * PI / 8.f) + (8.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.2f,  (-16.f * PI / 8.f) + (6.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.25f, (-16.f * PI / 8.f) + (4.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.3f,  (-16.f * PI / 8.f) + (2.f  * PI / 8.f), DAttackRadialSequenceState::Damaging },
                        { 0.4f,  (-16.f * PI / 8.f) - (1.f  * PI / 8.f), DAttackRadialSequenceState::WindDown }
                    }
                    , 0.1f, simFrame::kTurnAxis
                },
                { // from rightAttack to rightAttack
                    {
                        { 0.f,   (16.f * PI / 8.f) - (12.f * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.1f,  (16.f * PI / 8.f) - (10.f * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.15f, (16.f * PI / 8.f) - (8.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.2f,  (16.f * PI / 8.f) - (6.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.25f, (16.f * PI / 8.f) - (4.f  * PI / 8.f), DAttackRadialSequenceState::WindUp },
                        { 0.3f,  (16.f * PI / 8.f) - (2.f  * PI / 8.f), DAttackRadialSequenceState::Damaging },
                        { 0.4f,  (2.f * PI) + (1.f * PI / 8.f),           DAttackRadialSequenceState::WindDown }
                    }
                    , 0.1f, simFrame::kTurnAxis
                },
                { // from idle to rightAttack (vertical)
                    {
                        { 0.0f,   8.f * PI / 8.f, DAttackRadialSequenceState::WindUp },
                        { 0.3f,   2.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.4f,  -1.f * PI / 8.f, DAttackRadialSequenceState::Damaging },
                        { 0.42f, -1.5f * PI / 8.f, DAttackRadialSequenceState::WindDown }
                    }
                    , 0.1f, simFrame::kVerticalTurnAxis
                }
            }
        );
}

inline std::vector<HitReactionSpec> authoredReactions()
{
    return std::vector<HitReactionSpec>(
            {
                /*0 right           */ { HitReactionKind::Knockback, 20.f, 0.f  },
                /*1 left            */ { HitReactionKind::Knockback, 20.f, 0.f  },
                /*2 left -> left    */ { HitReactionKind::Knockback, 20.f, 0.f  },
                /*3 right -> right  */ { HitReactionKind::Knockback, 20.f, 0.f  },
                /*4 forward/overhead*/ { HitReactionKind::Stun,         0.f,  0.72f }
            }
        );
}

// [og-brawler-feature-separation A8] THE RADIAL ATTACK'S STATIC DATA, AS ONE SET: the circle, the
// sequences and the reactions, built by the factories above, and the radial simulation's static
// data, whose two references are bound to THIS set's own sequences and circle.
// `simulatableBrawler::StaticData` holds one as `m_radial`; its members of the same names are
// references into it. The members keep the names they had there, so the reaction-count check
// below reads as it did in that constructor.
class StaticDataSet
{
public:
    StaticDataSet()
        : m_attackCircle(authoredCircle())
        , m_attackSequences(authoredSequences())
        , m_hitReactions(authoredReactions())
        , m_attackSimulationStaticData(m_attackSequences, m_attackCircle)
    {
        OG_CHECK(m_hitReactions.size() == m_attackSequences.size(),
            "simulatableBrawler::StaticData - m_hitReactions is INDEXED BY ATTACK SEQUENCE ID and "
            "must carry exactly one row per entry of m_attackSequences. A sequence with no row is "
            "an out-of-range read in brawlerHitRouting::System::preIntegrate; a row with no "
            "sequence is a reaction nothing can ever deliver. The two lists are authored ADJACENT, "
            "in brawlerRadial::authoredSequences and authoredReactions (RadialStaticData.h), for "
            "this reason - add the swing and its reaction in the same edit.");
    }

    StaticDataSet(const StaticDataSet&) = delete;
    StaticDataSet(StaticDataSet&&) = delete;
    StaticDataSet& operator=(const StaticDataSet&) = delete;
    StaticDataSet& operator=(StaticDataSet&&) = delete;

    DAttackCircle m_attackCircle;
    std::vector<DAttackRadialSequence> m_attackSequences;
    std::vector<HitReactionSpec> m_hitReactions;
    dAttackRadialSimulation::StaticData m_attackSimulationStaticData;
};

static_assert(!std::is_copy_constructible_v<StaticDataSet> && !std::is_move_constructible_v<StaticDataSet>
    && !std::is_copy_assignable_v<StaticDataSet> && !std::is_move_assignable_v<StaticDataSet>,
    "brawlerRadial::StaticDataSet - m_attackSimulationStaticData holds references into this set's own "
    "m_attackSequences and m_attackCircle, and simulatableBrawler::StaticData's reference members are "
    "bound into this set. A copy or a move binds them to the SOURCE set, which dangle once it is "
    "destroyed: keep all four special members deleted.");

} // namespace brawlerRadial

OGSIM_OPTIMIZE_ON

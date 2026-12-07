#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include <vector>
#include "OGSimulation/OGTypes.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackCircle.h"
#include "OGBrawler/Attack/HitReaction.h"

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

} // namespace brawlerRadial

OGSIM_OPTIMIZE_ON

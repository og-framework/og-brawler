#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/Attacks/Projectile/ProjectileMotions.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

// The motion table buildPlayerInput reads. The motions themselves, and the
// inputs they stand for, are in OGBrawler/Attacks/Projectile/ProjectileMotions.h.

namespace brawlerAttack
{

inline constexpr std::array kFeatureActionIds{ inputSequence::kHadoukenActionId };

static_assert([] {
    for (std::size_t i = 0; i < kFeatureActionIds.size(); ++i)
        for (std::size_t j = i + 1; j < kFeatureActionIds.size(); ++j)
            if (kFeatureActionIds[i] == kFeatureActionIds[j])
                return false;
    return true;
}(), "brawlerAttack::kFeatureActionIds: two features share an action id, so triggeredActionId cannot tell which "
     "feature's motion fired.");

static_assert([] {
    for (const uint32_t actionId : kFeatureActionIds)
        if (actionId == inputSequence::kNoMatch)
            return false;
    return true;
}(), "brawlerAttack::kFeatureActionIds: a feature's action id equals inputSequence::kNoMatch, the id that means "
     "no motion matched, so its motions could never fire it.");

inline const std::vector<inputSequence::MotionCommand>& gameMotions()
{
    static const std::vector<inputSequence::MotionCommand> motions{
        kHadoukenLeftHandedArc,
        kHadoukenRightHandedArc,
        kHadoukenBackShortcut,
    };
    return motions;
}

} // namespace brawlerAttack

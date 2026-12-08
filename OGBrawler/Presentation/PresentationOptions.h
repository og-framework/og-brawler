#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/PresentationOptions-rationale.md

#include <cstdint>

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerPresentation
{

enum class FacingRule : std::uint8_t
{
    LegacyForward,
    GuardBody,
};

inline constexpr FacingRule kDefaultFacingRule = FacingRule::LegacyForward;

struct PresentationOptions
{
    bool movementVisualization = false;
    bool legacyEnemyRangeArcs = false;
    FacingRule facing = kDefaultFacingRule;
};

} // namespace brawlerPresentation

OGSIM_OPTIMIZE_ON

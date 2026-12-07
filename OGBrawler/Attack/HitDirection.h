#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/HitDirection-rationale.md

#include "OGSimulation/SimulationFrame.h"
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "glm/geometric.hpp"
#include "glm/common.hpp"

namespace brawlerAttack
{

inline glm::vec2 normalisedXY(const glm::vec3& v, const glm::vec2& fallback)
{
    const glm::vec2 xy = simFrame::planar(v);
    const float lengthSq = glm::dot(xy, xy);
    return lengthSq > 0.f ? xy * (1.f / glm::sqrt(lengthSq)) : fallback;
}

} // namespace brawlerAttack

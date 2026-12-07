#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/MovementRootQuery-rationale.md

#include "glm/mat4x4.hpp"
#include "OGBrawler/BrawlerCharacterBindings.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerMovement
{

template <typename PhysicsReaderType>
glm::mat4 rootTransformOf(const simulatableBrawler::CharacterBindings& bindings, const PhysicsReaderType& physics)
{
	return physics.getBodyTransform(bindings.capsuleBodyId);
}

} // namespace brawlerMovement

OGSIM_OPTIMIZE_ON

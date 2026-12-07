#pragma once
// SPDX-License-Identifier: BUSL-1.1

#include "glm/vec3.hpp"
#include "glm/mat4x4.hpp"
#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/gtc/constants.hpp"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGSimulation/SimTrig.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace dAttackRadialSimulation
{

inline bool wouldGuardBlock(
	unsigned int     activeAttackSequence,
	const glm::vec3& attackerRoot,
	const glm::mat4& guardTransform,
	const glm::vec3& guardOverlapPosition)
{
	const glm::vec3 guardForward = simFrame::forwardColumn(guardTransform);
	const glm::vec3 guardUp = surfaceFrame::surfaceUpOf(guardTransform);
	const float shieldAngle      = 0.25f;
	const float outerShieldAngle = glm::pi<float>() * 0.5;
	glm::vec3 collisionDirection = attackerRoot - guardOverlapPosition;
	collisionDirection -= guardUp * glm::dot(collisionDirection, guardUp);
	if (glm::dot(collisionDirection, collisionDirection) <= 0.f)
		return false;
	const glm::vec3 normalizedCollisionDirection = glm::normalize(collisionDirection);
	const float td = simTrig::acos(glm::clamp(glm::dot(normalizedCollisionDirection, guardForward), -1.f, 1.f));
	const float side = glm::dot(glm::cross(normalizedCollisionDirection, guardForward), guardUp);
	// ⛔G-03  docs/DAttackRadialSimulation-guards.md
	if (td < outerShieldAngle)
	{
		if (td < shieldAngle)
		{
			if (activeAttackSequence == 4)
				return true;
		}
		else
		{
			if (side < 0.f && (activeAttackSequence == 0 || activeAttackSequence == 2))
				return true;
			if (side > 0.f && (activeAttackSequence == 1 || activeAttackSequence == 3))
				return true;
		}
	}
	return false;
}

} // namespace dAttackRadialSimulation

namespace brawlerHitDetection
{

// ∴D-01  docs/BrawlerProjectileHitDetection-rationale.md
inline bool projectileGuardBlocks(const glm::mat4& guardTransform, const glm::vec3& spawnDir,
	float guardMiddleSectionHalfAngle)
{
	glm::vec3 guardForward = simFrame::forwardColumn(guardTransform);
	const float fwdLen = glm::length(guardForward);
	if (fwdLen > 0.0001f)
		guardForward /= fwdLen;

	const glm::vec3 guardUp = surfaceFrame::surfaceUpOf(guardTransform);
	glm::vec3 incoming = -spawnDir;
	incoming -= guardUp * glm::dot(incoming, guardUp);
	// ⛔G-12  docs/BrawlerProjectileHitDetection-guards.md
	if (glm::dot(incoming, incoming) <= 0.f)
		return false;
	incoming = glm::normalize(incoming);
	const float d     = glm::clamp(glm::dot(guardForward, incoming), -1.f, 1.f);
	const float angle = simTrig::acos(d);
	return angle <= guardMiddleSectionHalfAngle;
}

} // namespace brawlerHitDetection

OGSIM_OPTIMIZE_ON

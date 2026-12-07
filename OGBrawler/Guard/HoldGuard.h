#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/HoldGuard-rationale.md · docs/HoldGuard-guards.md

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

namespace brawlerGuard
{

enum class SwingLane : unsigned char
{
	Centre,
	FromLeft,
	FromRight,
	Unblockable,
};

struct GuardArcs
{
	float middle;
	float outer;
};

inline GuardArcs arcsOf()
{
	const float middleHalfAngle = 0.25f;
	const float outerHalfAngle  = static_cast<float>(glm::pi<float>() * 0.5);
	return GuardArcs{ middleHalfAngle, outerHalfAngle };
}

inline float ringRadiusOf()
{
	return 0.9f;
}

template <typename AttackMachineState>
constexpr bool raised(AttackMachineState machineState)
{
	return machineState == AttackMachineState::Idle;
}

namespace hold
{

inline bool wouldGuardBlock(
	SwingLane        lane,
	const glm::vec3& attackerRoot,
	const glm::mat4& guardTransform,
	const glm::vec3& guardOverlapPosition)
{
	const glm::vec3 guardForward = simFrame::forwardColumn(guardTransform);
	const glm::vec3 guardUp = surfaceFrame::surfaceUpOf(guardTransform);
	const float shieldAngle      = arcsOf().middle;
	const float outerShieldAngle = arcsOf().outer;
	glm::vec3 collisionDirection = attackerRoot - guardOverlapPosition;
	collisionDirection -= guardUp * glm::dot(collisionDirection, guardUp);
	if (glm::dot(collisionDirection, collisionDirection) <= 0.f)
		return false;
	const glm::vec3 normalizedCollisionDirection = glm::normalize(collisionDirection);
	const float td = simTrig::acos(glm::clamp(glm::dot(normalizedCollisionDirection, guardForward), -1.f, 1.f));
	const float side = glm::dot(glm::cross(normalizedCollisionDirection, guardForward), guardUp);
	// ⛔G-01  docs/HoldGuard-guards.md
	if (td < outerShieldAngle)
	{
		if (td < shieldAngle)
		{
			if (lane == SwingLane::Centre)
				return true;
		}
		else
		{
			if (side < 0.f && lane == SwingLane::FromLeft)
				return true;
			if (side > 0.f && lane == SwingLane::FromRight)
				return true;
		}
	}
	return false;
}

// ∴D-01  docs/HoldGuard-rationale.md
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
	// ⛔G-02  docs/HoldGuard-guards.md
	if (glm::dot(incoming, incoming) <= 0.f)
		return false;
	incoming = glm::normalize(incoming);
	const float d     = glm::clamp(glm::dot(guardForward, incoming), -1.f, 1.f);
	const float angle = simTrig::acos(d);
	return angle <= guardMiddleSectionHalfAngle;
}

} // namespace hold

} // namespace brawlerGuard

OGSIM_OPTIMIZE_ON

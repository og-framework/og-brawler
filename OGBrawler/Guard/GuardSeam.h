#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/GuardSeam-rationale.md

#include <variant>
#include "glm/vec3.hpp"
#include "glm/mat4x4.hpp"
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "OGSimulation/BodyId.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGBrawler/Guard/HoldGuard.h"
#include "OGBrawler/Guard/DAttackGuardSimulation.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerGuard
{

struct GuardPose
{
	glm::mat4 transform;
	glm::vec3 up;
};

struct Swing
{
	glm::vec3 attackerRoot;
	glm::vec3 contactPos;
	SwingLane lane;
};

struct Missile
{
	glm::vec3 spawnDir;
};

using Threat = std::variant<Swing, Missile>;

enum class GuardOutcome : unsigned char
{
	NotBlocked,
	Blocked,
};

template <typename PhysicsReaderType>
GuardPose poseOf(BodyId guardBody, const PhysicsReaderType& physics)
{
	const glm::mat4 transform = physics.getBodyTransform(guardBody);
	return GuardPose{ transform, surfaceFrame::surfaceUpOf(transform) };
}

inline GuardPose vizPoseOf(const dAttackGuardSimulation::State& guardState)
{
	const glm::mat4 transform = glm::translate(glm::mat4(1.f), guardState.bodyState.position)
	                           * glm::mat4_cast(guardState.bodyState.rotation);
	return GuardPose{ transform, surfaceFrame::surfaceUpOf(transform) };
}

inline GuardOutcome respond(const GuardPose& pose, const Threat& threat)
{
	bool blocked = false;
	if (const Swing* swing = std::get_if<Swing>(&threat))
		blocked = hold::wouldGuardBlock(swing->lane, swing->attackerRoot, pose.transform, swing->contactPos);
	else
		blocked = hold::projectileGuardBlocks(pose.transform, std::get<Missile>(threat).spawnDir, arcsOf().middle);
	return blocked ? GuardOutcome::Blocked : GuardOutcome::NotBlocked;
}

inline bool rootsCharacter(const simulatableBrawler::SyncedPlayerInput& input)
{
	return (input.flags & brawlerMovementSimulation::kInputFlagHoldGuard) != 0u;
}

} // namespace brawlerGuard

OGSIM_OPTIMIZE_ON

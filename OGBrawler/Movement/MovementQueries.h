#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/MovementQueries-rationale.md

#include "glm/vec3.hpp"
#include "glm/common.hpp"
#include "OGSimulation/OGAssert.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/Movement/MovementRootQuery.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace brawlerMovement
{

using brawlerMovementSimulation::desiredPlanarVelocity;
using brawlerMovementSimulation::kInputFlagHoldGuard;

struct TargetCapsule
{
	float radius;
	float halfHeight;
};

template <typename BrawlerType>
const glm::vec3& positionOf(const BrawlerType& brawler)
{
	return brawler.getAllState().getState().template get<brawlerMovementSimulation::State>().bodyState.position;
}

inline TargetCapsule targetCapsuleOf(const brawlerMovementSimulation::StaticData& sd)
{
	return TargetCapsule{ sd.capsuleRadius, sd.capsuleHalfHeight };
}

inline float knockbackDwell(const brawlerMovementSimulation::StaticData& sd, float knockbackSpeed, float lockoutDuration)
{
	OG_CHECK(sd.launchDecel > 0.f,
		"brawlerMovement::knockbackDwell - launchDecel must be POSITIVE. "
		"A knockback's lockout is knockbackSpeed / launchDecel, so a zero decel is an "
		"infinite slide paired with a zero-length lockout - the character would be sliding "
		"and free to attack on the same tick, which is the exact window the lockout "
		"exists to close. Was the OG_CHECK at the top of brawlerHitRouting::System::resolveHitReaction, "
		"which calls this first, for every reaction kind.");
	return glm::max(lockoutDuration, knockbackSpeed / sd.launchDecel);
}

template <typename QueryAdapterType>
brawlerGround::GroundSample attackGroundOf(const brawlerMovementSimulation::State& state,
	const brawlerMovementSimulation::StaticData& sd,
	const brawlerMovementSimulation::RuntimeBindings& bindings,
	QueryAdapterType& query)
{
	return brawlerMovementSimulation::sampleAttackGround(state, sd, bindings, query);
}

} // namespace brawlerMovement

OGSIM_OPTIMIZE_ON

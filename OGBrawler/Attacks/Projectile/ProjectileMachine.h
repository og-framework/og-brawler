#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/ProjectileMachine-rationale.md · docs/ProjectileMachine-guards.md

#include "glm/vec3.hpp"
#include "glm/geometric.hpp"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/DAttackMachineTypes.h"
#include "OGBrawler/Attack/MoveMagnitude.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/Attacks/Projectile/ProjectileMotions.h"
#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/Movement/MovementRootQuery.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"

// ∴D-02  docs/ProjectileMachine-rationale.md
static constexpr float kHadoukenCommitmentSeconds = 0.74167f;

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace dAttackMachineSimulation
{

inline bool wantsHeldProjectile(const PlayerInputView& playerInput)
{
	// ⛔G-01  docs/ProjectileMachine-guards.md
	return playerInput.attackRight
		&& inputSequence::stickMatchesStep(playerInput.moveDirectionWorld, playerInput.aimDirection,
			kBackShortcutStep, dAttackDirection::kMoveMagnitudeEpsilon);
}

inline bool wantsProjectile(const PlayerInputView& playerInput)
{
	return playerInput.triggeredActionId == inputSequence::kHadoukenActionId
		|| wantsHeldProjectile(playerInput);
}

template <typename PhysicsAdapterType>
void launchHadouken(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	brawlerProjectileSimulation::InitialConditions& projectileIC,
	const simulatableBrawler::CharacterBindings& characterBindings,
	State& state,
	const brawlerGround::GroundSample& ground)
{
	const PlayerInputView& playerInput = input.getPlayerInput();
	const DAttackState fromState = state.m_currentState;

	const brawlerProjectileSimulation::StaticData& projSD =
		input.getIntegrationUtils().getProjectileStaticData();
	const glm::vec3 parentPosition = glm::vec3(
		brawlerMovement::rootTransformOf(characterBindings, input.getIntegrationUtils().getPhysicsAdapter())[3]);

	constexpr glm::vec3 aimFallback = simFrame::kForward;
	const glm::vec3 aimXYraw = simFrame::flatten(surfaceFrame::tiltFromSurface(ground.normal, playerInput.aimDirection));
	const glm::vec3 aimXY = (glm::length(aimXYraw) < 0.0001f)
		? aimFallback
		: glm::normalize(aimXYraw);
	const glm::vec3 launchDir = surfaceFrame::tiltToSurface(ground.normal, aimXY);

	projectileIC.spawnRequestPending = 1;
	projectileIC.spawnPos = parentPosition
		+ launchDir * projSD.spawnForwardOffset
		+ surfaceFrame::tiltToSurface(ground.normal, simFrame::withHeight(glm::vec3(0.f), projSD.spawnHeightOffset));
	projectileIC.spawnDir = launchDir;

	state.m_activeAttackSequence = kHadoukenSequenceSentinel;
	state.m_currentState = DAttackState::Attacking;
	state.m_timeInCurrentState = 0.f;

	const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
	// ∴D-01  docs/ProjectileMachine-rationale.md
	state.m_attackEndTick =
		currentTick + swingTickCount(kHadoukenCommitmentSeconds, deltaTime);
	OG_CHECK(state.m_attackEndTick > currentTick,
		"dAttackMachineSimulation::launchHadouken - the Hadouken commitment must be at "
		"least one tick long; swingTickCount returns at least 1 for any positive "
		"duration, so this can only fire if kHadoukenCommitmentSeconds went "
		"non-positive.");

	if (fromState == DAttackState::Attacking)
	{
		OGBLOG_G("[Machine.transition] Attacking -> Attacking (Hadouken repeat, projectile spawn "
			"requested) endTick=%u", state.m_attackEndTick);
	}
	else
	{
		OGBLOG_G("[Machine.transition] Idle -> Attacking (Hadouken, projectile spawn "
			"requested) endTick=%u", state.m_attackEndTick);
	}
}

} // namespace dAttackMachineSimulation

namespace brawlerProjectile
{

inline constexpr brawlerAttack::AttackIdRange kAttackIds{ kHadoukenSequenceSentinel, 1u };

constexpr bool ownsAttackId(unsigned int id)
{
	return kAttackIds.contains(id);
}

inline bool wantsStart(const dAttackMachineSimulation::PlayerInputView& playerInput)
{
	return dAttackMachineSimulation::wantsProjectile(playerInput);
}

template <typename PhysicsAdapterType>
bool start(float deltaTime,
	const dAttackMachineSimulation::AllInput<PhysicsAdapterType>& input,
	brawlerProjectileSimulation::InitialConditions& projectileIC,
	const simulatableBrawler::CharacterBindings& characterBindings,
	dAttackMachineSimulation::State& state,
	const brawlerGround::GroundSample& ground)
{
	dAttackMachineSimulation::launchHadouken(deltaTime, input, projectileIC, characterBindings, state, ground);
	return true;
}

inline void onOtherStarted()
{
}

template <typename PhysicsAdapterType>
bool whileAttacking(float deltaTime,
	const dAttackMachineSimulation::AllInput<PhysicsAdapterType>& input,
	brawlerProjectileSimulation::InitialConditions& projectileIC,
	const simulatableBrawler::CharacterBindings& characterBindings,
	dAttackMachineSimulation::State& state,
	const brawlerGround::GroundSample& ground)
{
	const bool hadoukenActive = ownsAttackId(state.m_activeAttackSequence);
	const bool inHadoukenCommitment =
		hadoukenActive
		&& state.m_timeInCurrentState < kHadoukenCommitmentSeconds;

	if (hadoukenActive && !inHadoukenCommitment && dAttackMachineSimulation::wantsHeldProjectile(input.getPlayerInput()))
	{
		return start(deltaTime, input, projectileIC, characterBindings, state, ground);
	}

	return false;
}

inline bool isBusy(const dAttackMachineSimulation::State& state)
{
	return ownsAttackId(state.m_activeAttackSequence)
		&& state.m_timeInCurrentState < kHadoukenCommitmentSeconds;
}

inline bool chain()
{
	return false;
}

inline void cancel()
{
}

} // namespace brawlerProjectile

OGSIM_OPTIMIZE_ON

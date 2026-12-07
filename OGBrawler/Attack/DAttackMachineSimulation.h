#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/DAttackMachineSimulation-rationale.md · docs/DAttackMachineSimulation-guards.md

#include <vector>
#include "glm/vec3.hpp"
#include "glm/common.hpp"
#include <glm/gtc/quaternion.hpp>
#include "glm/gtc/matrix_transform.hpp"
#include "glm/mat3x3.hpp"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/Movement/MovementRootQuery.h"
#include "OGBrawler/Attack/BrawlerInboundHit.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/InputSequence/InputSequence.h"
#include "OGBrawler/InputSequence/GameMotions.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/SimulationComparisonGlm.h"
#include "OGSimulation/SimulationFieldDescriptors.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGSimulation/SimTrig.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGBrawler/Attack/DAttackMachineTypes.h"
#include "OGBrawler/Attacks/Projectile/ProjectileMachine.h"
#include "OGBrawler/Attacks/Radial/RadialMachine.h"


#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

class DAttackRadialSequence;

namespace dAttackMachineSimulation
{

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(error: 4062)
#endif
constexpr const char* dAttackStateName(DAttackState s)
{
	switch (s)
	{
		case DAttackState::Idle:        return "Idle";
		case DAttackState::Attacking:   return "Attacking";
		case DAttackState::GuardFlinch: return "GuardFlinch";
		case DAttackState::HitFlinch:   return "HitFlinch";
	}
	return "?";
}
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

static_assert([] {
	for (int i = 0; i < kDAttackStateCount; ++i)
		if (dAttackStateName(static_cast<DAttackState>(i))[0] == '?')
			return false;
	return dAttackStateName(static_cast<DAttackState>(kDAttackStateCount))[0] == '?';
}(), "kDAttackStateCount must equal the number of DAttackState enumerators, and dAttackStateName "
	"must name every one ('?' is only the out-of-range fallback): add a state, its name and the "
	"count together. C4062 is an error on MSVC around dAttackStateName, so an unnamed state fails "
	"there first. Replaces the comment that kept the count ADJACENT to the enum so a missed bump "
	"would be visible.");

static_assert([] {
	for (int i = 0; i <= kDAttackStateCount; ++i)
	{
		std::size_t length = 0;
		for (const char* c = dAttackStateName(static_cast<DAttackState>(i)); *c != '\0'; ++c)
			++length;
		if (length > ::ogblog::kMaxStringArgBytes)
			return false;
	}
	return true;
}(), "a dAttackStateName exceeds ogblog::kMaxStringArgBytes; the OGBLOG_G clip check no longer bounds the [Machine.*] lines that print it");

template <typename PhysicsAdapterType>
void integrate3(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	Dependencies deps,
	const simulatableBrawler::CharacterBindings& characterBindings,
	const brawlerInboundHit::DerivedState& inboundHit,
	const brawlerGround::GroundSample& ground)
{
	const dAttackRadialSimulation::State& attackState = deps.external.get<dAttackRadialSimulation::State>();
	dAttackRadialSimulation::InitialConditions& attackIntialConditions = deps.external.edit<dAttackRadialSimulation::InitialConditions>();
	State& state = deps.owned.edit<State>();

	state.m_timeInCurrentState += deltaTime;

	const PlayerInputView& playerInput = input.getPlayerInput();

	OGBLOG_G("[Machine.integrate] state=%s activeSeq=%u queuedSeq=%u attackState.curSeq=%u attackState.timer=%.4f L=%d R=%d",
		dAttackStateName(state.m_currentState), state.m_activeAttackSequence, state.m_queuedAttackSequence,
		attackState.currenSequenceId, attackState.attackTimer,
		playerInput.attackLeft ? 1 : 0, playerInput.attackRight ? 1 : 0);

	if (inboundHit.wasHitThisTick)
	{
		OGBLOG_G("[Machine.transition] %s -> HitFlinch (inbound hit, reaction=%u dwell=%.4f)",
			dAttackStateName(state.m_currentState),
			static_cast<unsigned int>(inboundHit.reactionKind), inboundHit.flinchDuration);
		state.m_currentState = DAttackState::HitFlinch; state.m_timeInCurrentState = 0.f;
		state.m_hitReaction = inboundHit.reactionKind;
		state.m_flinchDuration = inboundHit.flinchDuration;
		state.m_activeAttackSequence = InvalidAttackSequenceId;
		state.m_queuedAttackSequence = InvalidAttackSequenceId;
		attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
	}

	switch (state.m_currentState)
	{
	case DAttackState::Idle:
	{
		if (wantsProjectile(playerInput))
		{
			launchHadouken(deltaTime, input, deps, characterBindings, attackIntialConditions, state, ground);
			break;
		}

		startSwing(deltaTime, input, attackIntialConditions, state, ground);

		break;
	}
	case DAttackState::Attacking:
	{
		if (inboundHit.wasGuardBlockedThisTick)
		{
			OGBLOG_G("[Machine.transition] Attacking -> GuardFlinch (guard blocked)");
			state.m_currentState = DAttackState::GuardFlinch; state.m_timeInCurrentState = 0.f;
			state.m_activeAttackSequence = InvalidAttackSequenceId;
			state.m_queuedAttackSequence = InvalidAttackSequenceId;
			attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
		}

		handleDualPress(deltaTime, input, attackIntialConditions, state, attackState, ground);

		queueFollowUp(input, attackIntialConditions, state, attackState);

		const bool hadoukenActive = state.m_activeAttackSequence == kHadoukenSequenceSentinel;
		const bool inHadoukenCommitment =
			hadoukenActive
			&& state.m_timeInCurrentState < kHadoukenCommitmentSeconds;

		if (hadoukenActive && !inHadoukenCommitment && wantsHeldProjectile(playerInput))
		{
			launchHadouken(deltaTime, input, deps, characterBindings, attackIntialConditions, state, ground);
		}
		else if (!inHadoukenCommitment && attackState.currenSequenceId == InvalidAttackSequenceId)
		{
			if (state.m_queuedAttackSequence != InvalidAttackSequenceId)
			{
				chainQueuedSwing(deltaTime, input, attackIntialConditions, state, ground);
			}
			else
			{
				OGBLOG_G("[Machine.transition] Attacking -> Idle (radial finished, no queued)");
				state.m_activeAttackSequence = InvalidAttackSequenceId;
				state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
				attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
			}
		}

		break;
	}
	case DAttackState::GuardFlinch:
	{
		const float guardFlinchDuration = 0.3f;
		if (state.m_timeInCurrentState > guardFlinchDuration)
		{
			OGBLOG_G("[Machine.transition] GuardFlinch -> Idle");
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	case DAttackState::HitFlinch:
	{
		if (state.m_timeInCurrentState > state.m_flinchDuration)
		{
			OGBLOG_G("[Machine.transition] HitFlinch -> Idle");
			state.m_currentState = DAttackState::Idle; state.m_timeInCurrentState = 0.f;
		}
		break;
	}
	default:
		break;
	}
}

}

template <>
struct SerializableFields<dAttackMachineSimulation::State>
{
	static constexpr auto get()
	{
		using S = dAttackMachineSimulation::State;
		return std::make_tuple(
			SIM_MEMBER(S, m_currentState),
			SIM_MEMBER(S, m_timeInCurrentState),
			SIM_MEMBER(S, m_activeAttackSequence),
			SIM_MEMBER(S, m_queuedAttackSequence),
			SIM_MEMBER(S, m_hitReaction),
			SIM_MEMBER(S, m_flinchDuration),
			SIM_MEMBER(S, m_attackEndTick));
	}
};

static_assert(SimulationState<dAttackMachineSimulation::State>);

OGSIM_OPTIMIZE_ON




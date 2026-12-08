#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/RadialMachine-rationale.md · docs/RadialMachine-guards.md

#include "glm/common.hpp"
#include "glm/geometric.hpp"
#include "glm/mat3x3.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "OGBrawler/Attack/AttackId.h"
#include "OGBrawler/Attack/DAttackMachineTypes.h"
#include "OGBrawler/Attacks/Radial/DAttackDirectionClassifier.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attacks/Radial/RadialAttackIds.h"
#include "OGBrawler/BrawlerGroundFrame.h"
#include "OGBrawler/OGBrawlerLog.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/SimulationFrame.h"
#include "OGSimulation/SurfaceFrame.h"
#include "OGSimulation/SimTrig.h"

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

namespace dAttackMachineSimulation
{

inline constexpr unsigned int kRightFollowUpSequenceId = 2u;
inline constexpr unsigned int kLeftFollowUpSequenceId = 3u;

constexpr unsigned int followUpSequenceFor(unsigned int activeSequence, unsigned int pressedSequence)
{
	if (pressedSequence == dAttackDirection::kRightSequenceId
		&& (activeSequence == dAttackDirection::kRightSequenceId || activeSequence == kRightFollowUpSequenceId))
		return kRightFollowUpSequenceId;
	if (pressedSequence == dAttackDirection::kLeftSequenceId
		&& (activeSequence == dAttackDirection::kLeftSequenceId || activeSequence == kLeftFollowUpSequenceId))
		return kLeftFollowUpSequenceId;
	return InvalidAttackSequenceId;
}

static_assert(followUpSequenceFor(dAttackDirection::kRightSequenceId, dAttackDirection::kRightSequenceId) == kRightFollowUpSequenceId
	&& followUpSequenceFor(kRightFollowUpSequenceId, dAttackDirection::kRightSequenceId) == kRightFollowUpSequenceId
	&& followUpSequenceFor(dAttackDirection::kLeftSequenceId, dAttackDirection::kLeftSequenceId) == kLeftFollowUpSequenceId
	&& followUpSequenceFor(kLeftFollowUpSequenceId, dAttackDirection::kLeftSequenceId) == kLeftFollowUpSequenceId,
	"followUpSequenceFor: a same-side press during the right swing (0) or its follow-up (2) queues 2, and during "
	"the left swing (1) or its follow-up (3) queues 3, whichever button was pressed. Replaces the button-keyed "
	"follow-up test in integrate3 (attackLeft with 0/2 -> 2, attackRight with 1/3 -> 3), removed by "
	"og-attackstatetransition-cleanup task 2.");

static_assert([] {
	constexpr unsigned int ids[] = { 0u, 1u, 2u, 3u, 4u, InvalidAttackSequenceId, kHadoukenSequenceSentinel };
	unsigned int followUps = 0u;
	for (const unsigned int active : ids)
		for (const unsigned int pressed : ids)
			followUps += followUpSequenceFor(active, pressed) != InvalidAttackSequenceId ? 1u : 0u;
	return followUps == 4u
		&& followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kLeftSequenceId) == InvalidAttackSequenceId
		&& followUpSequenceFor(kHadoukenSequenceSentinel, dAttackDirection::kRightSequenceId) == InvalidAttackSequenceId
		&& followUpSequenceFor(dAttackDirection::kForwardSequenceId, dAttackDirection::kForwardSequenceId) == InvalidAttackSequenceId;
}(), "followUpSequenceFor has exactly four follow-up rows (right 0/2 -> 2, left 1/3 -> 3): the opposite side, the "
	"forward swing (4), no swing and the Hadouken sentinel map to InvalidAttackSequenceId, so the first side swing "
	"after a projectile is never a follow-up. Replaces the button-keyed follow-up test removed by "
	"og-attackstatetransition-cleanup task 2.");

inline unsigned int followUpPressSequence(const PlayerInputView& playerInput, bool pressClaimedByAnotherAttack)
{
	if (!playerInput.attackLeft && !playerInput.attackRight)
		return InvalidAttackSequenceId;
	// ⛔G-06  docs/RadialMachine-guards.md
	return pressClaimedByAnotherAttack
		? InvalidAttackSequenceId
		: dAttackDirection::classify(
			playerInput.aimDirection,
			glm::vec3(playerInput.moveDirectionWorld),
			glm::vec2(playerInput.moveDirection));
}

namespace {

template <typename PhysicsAdapterType>
void setRadialSimulationInitialConditions(float deltaTime,
	const AllInput<PhysicsAdapterType>& input,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	State& state,
	const brawlerGround::GroundSample& ground)
{
	attackIntialConditions.activeAttackSequence = state.m_activeAttackSequence;

	const glm::vec3 aimDirection = glm::normalize(simFrame::flatten(
		surfaceFrame::tiltFromSurface(ground.normal, input.getPlayerInput().aimDirection)));
	constexpr glm::vec3 defaultForward = simFrame::kForward;
	constexpr glm::vec3 aimFallbackAxis = simFrame::withHeight(glm::vec3(0.f), -1.f);
	static_assert(simFrameDetail::sameBits(aimFallbackAxis, glm::vec3(0.f, -1.f, 0.f)),
	    "aimFallbackAxis must stay (0,-1,0) with +0 zeros: it is the turn axis inside the near-pole band, fed to the toAngleAxis round trip whose axis is the radial's InitialConditions::initialAimRotationAxis, a wire field (-Y in the band, +Y exactly on the poles since og-ground-aligned-attacks task 14b). "
	    "Not simFrame::kTurnAxis or kUp: they are +Y since og-sim-metres-yup task 26, and rotate(a, +Y) is rotate(-a, -Y), a mirrored swing pose and, inside the band, a sign-flipped stored axis. "
	    "Not -simFrame::kUp or kUp * -1.f: their -0 zeros are other input bits to the round trip (a test-side copy at og-ground-aligned-attacks task 14b gave the same output for both; this assert keeps the input exact rather than relying on that). "
	    "Was the chart-P simFrame::kTurnAxis.");
	const float aimDot = glm::dot(aimDirection, defaultForward);
	const float aimAngle = simTrig::acos(aimDot);
	// ⛔G-01  docs/RadialMachine-guards.md
	const bool aimEqualsForward = glm::abs(glm::abs(aimDot) - 1.f) < 0.0001f;
	const glm::vec3 aimRotationAxis = [&aimEqualsForward, &aimFallbackAxis, &defaultForward, &aimDirection]() {
		if (aimEqualsForward)
			return aimFallbackAxis;
		else
			return glm::normalize(glm::cross(defaultForward, aimDirection));
	}();

	const surfaceFrame::AngleAxis swingFrame = surfaceFrame::toAngleAxis(surfaceFrame::tiltMatrix(ground.normal)
		* glm::mat3(simTrig::rotate(glm::mat4(1.f), aimAngle, aimRotationAxis)));
	attackIntialConditions.initialAimAngle = swingFrame.angle;
	attackIntialConditions.initialAimRotationAxis = swingFrame.axis;
}
}

} // namespace dAttackMachineSimulation

namespace brawlerRadial
{

using dAttackMachineSimulation::followUpPressSequence;
using dAttackMachineSimulation::followUpSequenceFor;
using dAttackMachineSimulation::setRadialSimulationInitialConditions;
using dAttackMachineSimulation::swingTickCount;

constexpr bool ownsAttackId(unsigned int id)
{
	return kAttackIds.contains(id);
}

inline bool wantsStart(const dAttackMachineSimulation::PlayerInputView& playerInput)
{
	return playerInput.attackLeft || playerInput.attackRight;
}

template <typename PhysicsAdapterType>
bool start(float deltaTime,
	const dAttackMachineSimulation::AllInput<PhysicsAdapterType>& input,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	dAttackMachineSimulation::State& state,
	const brawlerGround::GroundSample& ground)
{
	const dAttackMachineSimulation::PlayerInputView& playerInput = input.getPlayerInput();
	// ⛔G-02  docs/RadialMachine-guards.md
	state.m_activeAttackSequence = dAttackDirection::classify(
		playerInput.aimDirection,
		glm::vec3(playerInput.moveDirectionWorld),
		glm::vec2(playerInput.moveDirection));

	if (state.m_activeAttackSequence != InvalidAttackSequenceId)
	{
		const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
		// ∴D-01  docs/RadialMachine-rationale.md
		state.m_attackEndTick = currentTick + swingTickCount(
			input.getIntegrationUtils()
				.getAttackSequences()[state.m_activeAttackSequence].getDuration(),
			deltaTime) + 1u;
		OG_CHECK(state.m_attackEndTick > currentTick,
			"dAttackMachineSimulation::integrate3 - the attack end tick must be in the "
			"future on the tick it is written (swingTickCount returns at least 1 for any "
			"positive duration). A value at or before the current tick reaches the movement "
			"sub-sim as a stopped slide.");
		OGBLOG_G("[Machine.transition] Idle -> Attacking seq=%u endTick=%u",
			state.m_activeAttackSequence, state.m_attackEndTick);
		state.m_currentState = DAttackState::Attacking; state.m_timeInCurrentState = 0.f;

		setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
		return true;
	}

	return false;
}

inline void onOtherStarted(dAttackRadialSimulation::InitialConditions& attackIntialConditions)
{
	attackIntialConditions.activeAttackSequence = kOtherAttackStarted;
}

template <typename PhysicsAdapterType>
void whileAttacking(float deltaTime,
	const dAttackMachineSimulation::AllInput<PhysicsAdapterType>& input,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	dAttackMachineSimulation::State& state,
	const dAttackRadialSimulation::State& attackState,
	const brawlerGround::GroundSample& ground,
	bool pressClaimedByAnotherAttack)
{
	const dAttackMachineSimulation::PlayerInputView& playerInput = input.getPlayerInput();
	// ⛔G-05  docs/RadialMachine-guards.md
	if (ownsAttackId(state.m_activeAttackSequence) && playerInput.attackLeft && playerInput.attackRight)
	{
		if (attackState.attackTimer < 0.1)
		{
			// ⛔G-03  docs/RadialMachine-guards.md

			OGBLOG_G("[Machine.Attacking] dualtap restart seq=4 (timer<0.1) endTick=%u (unchanged)",
				state.m_attackEndTick);
			state.m_queuedAttackSequence = InvalidAttackSequenceId;
			state.m_activeAttackSequence = 4;

			setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
		}
		else if (attackState.attackTimer > 0.3)
		{
			OGBLOG_G("[Machine.Attacking] queue seq=4 (dual,timer>0.3)");
			state.m_queuedAttackSequence = 4;
		}
	}

	if (attackState.attackTimer > 0.3 && state.m_queuedAttackSequence == InvalidAttackSequenceId)
	{
		const unsigned int followUp = followUpSequenceFor(
			attackIntialConditions.activeAttackSequence, followUpPressSequence(playerInput, pressClaimedByAnotherAttack));
		if (followUp != InvalidAttackSequenceId)
		{
			OGBLOG_G("[Machine.Attacking] queue seq=%u (L=%d R=%d,timer>0.3,ic=%u)", followUp,
				playerInput.attackLeft ? 1 : 0, playerInput.attackRight ? 1 : 0,
				attackIntialConditions.activeAttackSequence);
			state.m_queuedAttackSequence = followUp;
		}
	}
}

inline bool isBusy(const dAttackRadialSimulation::State& attackState)
{
	return attackState.currenSequenceId != InvalidAttackSequenceId;
}

template <typename PhysicsAdapterType>
bool chain(float deltaTime,
	const dAttackMachineSimulation::AllInput<PhysicsAdapterType>& input,
	dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	dAttackMachineSimulation::State& state,
	const brawlerGround::GroundSample& ground)
{
	if (state.m_queuedAttackSequence != InvalidAttackSequenceId)
	{
		state.m_activeAttackSequence = state.m_queuedAttackSequence;
		state.m_queuedAttackSequence = InvalidAttackSequenceId;
		const uint32_t currentTick = input.getIntegrationUtils().getCurrentTick();
		// ⛔G-04  docs/RadialMachine-guards.md
		state.m_attackEndTick = currentTick + swingTickCount(
			input.getIntegrationUtils()
				.getAttackSequences()[state.m_activeAttackSequence].getDuration(),
			deltaTime) + 1u;
		OG_CHECK(state.m_attackEndTick > currentTick,
			"dAttackMachineSimulation::integrate3 - the chained attack's end tick must be "
			"in the future on the tick it is written, for the same reason the Idle entry's "
			"must.");
		OGBLOG_G("[Machine.transition] Attacking -> Attacking (queued seq=%u) endTick=%u",
			state.m_activeAttackSequence, state.m_attackEndTick);

		setRadialSimulationInitialConditions(deltaTime, input, attackIntialConditions, state, ground);
		return true;
	}

	return false;
}

inline void cancel(dAttackRadialSimulation::InitialConditions& attackIntialConditions,
	dAttackMachineSimulation::State& state)
{
	state.m_queuedAttackSequence = InvalidAttackSequenceId;
	attackIntialConditions.activeAttackSequence = InvalidAttackSequenceId;
}

} // namespace brawlerRadial

OGSIM_OPTIMIZE_ON

#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/DAttackMachineSimulation-rationale.md · docs/DAttackMachineSimulation-guards.md

#include <cstdint>
#include <vector>
#include "glm/vec2.hpp"
#include "glm/vec3.hpp"
#include "OGBrawler/Attacks/Radial/DAttackRadialSequence.h"
#include "OGBrawler/Attacks/Radial/DAttackRadialSimulation.h"
#include "OGBrawler/Attack/DAttackSequenceId.h"
#include "OGBrawler/Attack/HitReaction.h"
#include "OGBrawler/Attacks/Projectile/BrawlerProjectileSimulation.h"
#include "OGBrawler/BrawlerSyncedPlayerInput.h"
#include "OGSimulation/SimulationComposite.h"
#include "OGSimulation/SimulationDependencies.h"
#include "OGSimulation/OGAssert.h"

static constexpr float kHitFlinchDuration = 0.3f;

#include "OGSimulation/CompilerControl.h"
OGSIM_OPTIMIZE_OFF

enum class DAttackState
{
	Attacking,
	Idle,
	GuardFlinch,
	HitFlinch,
};

inline constexpr unsigned char kDAttackStateCount = 4u;

namespace dAttackMachineSimulation
{

struct PlayerInputView
{
	glm::vec3 aimDirection{};
	bool attackLeft = false;
	bool attackRight = false;
	glm::vec2 moveDirection{};
	glm::vec3 moveDirectionWorld{};
	uint32_t triggeredActionId = 0;

	static PlayerInputView from(const simulatableBrawler::SyncedPlayerInput& in)
	{
		return PlayerInputView{
			.aimDirection = in.aimDirection,
			.attackLeft = in.attackLeft,
			.attackRight = in.attackRight,
			.moveDirection = in.moveStick,
			.moveDirectionWorld = in.moveDirectionWorld,
			.triggeredActionId = in.triggeredActionId };
	}
};

template <typename PhysicsAdapterType>
class IntegrationUtils
{
public:
	IntegrationUtils(float deltaTime,
		uint32_t currentTick,
		const std::vector<DAttackRadialSequence>& attackSequences,
		PhysicsAdapterType& physicsAdapter,
		const brawlerProjectileSimulation::StaticData& projectileStaticData)
		: deltaTime(deltaTime)
		, m_currentTick(currentTick)
		, attackSequences(attackSequences)
		, m_physicsAdapter(physicsAdapter)
		, m_projectileStaticData(projectileStaticData)
	{}

	float getDeltaTime() const { return deltaTime; }
	uint32_t getCurrentTick() const { return m_currentTick; }
	const std::vector<DAttackRadialSequence>& getAttackSequences() const { return attackSequences; }
	PhysicsAdapterType& getPhysicsAdapter() const { return m_physicsAdapter; }
	const brawlerProjectileSimulation::StaticData& getProjectileStaticData() const { return m_projectileStaticData; }

private:
	float deltaTime;
	uint32_t m_currentTick;
	const std::vector<DAttackRadialSequence>& attackSequences;
	PhysicsAdapterType& m_physicsAdapter;
	const brawlerProjectileSimulation::StaticData& m_projectileStaticData;
};

inline uint32_t swingTickCount(float duration, float dt)
{
	OG_CHECK(duration > 0.f && dt > 0.f,
		"dAttackMachineSimulation::swingTickCount - a non-positive duration or step would not "
		"terminate. `duration` comes from DAttackRadialSequence::getDuration() (authored data, "
		"plus the appended zero-velocity point) and `dt` from the fixed sim step; a zero in "
		"either is a construction error, not wire input.");

	float t = 0.f;
	uint32_t k = 0u;
	while (t < duration)
	{
		// ⛔G-02  docs/DAttackMachineSimulation-guards.md
		t = t + dt;
		++k;
	}
	return k;
}

template <typename PhysicsAdapterType>
using AllInput = SimulationAllInput<PlayerInputView, IntegrationUtils<PhysicsAdapterType>>;

class State
{
public:
	DAttackState m_currentState = DAttackState::Idle;
	float m_timeInCurrentState = 0.f;
	unsigned int m_activeAttackSequence = InvalidAttackSequenceId;
	unsigned int m_queuedAttackSequence = InvalidAttackSequenceId;
	HitReactionKind m_hitReaction = HitReactionKind::Stun;
	float m_flinchDuration = kHitFlinchDuration;
	uint32_t m_attackEndTick = 0u;
};

struct Dependencies {
	using Owned = OwnedDeps<dAttackMachineSimulation::State>;
	using External = ExternalDeps<
		const dAttackRadialSimulation::State&,
		dAttackRadialSimulation::InitialConditions&,
		brawlerProjectileSimulation::InitialConditions&>;
	using InputType = dAttackMachineSimulation::PlayerInputView;
	Owned owned;
	External external;
};

} // namespace dAttackMachineSimulation

OGSIM_OPTIMIZE_ON

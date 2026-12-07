#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerSessionGame-rationale.md · docs/BrawlerSessionGame-guards.md

#include <cstdint>
#include <optional>
#include <utility>

#include "OGSimulation/BodyId.h"
#include "OGSimulation/CompilerControl.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/Attack/BrawlerHitRoutingSystem.h"
#include "OGBrawler/BrawlerRingoutRespawnSystem.h"
#include "OGBrawler/BrawlerRingoutScoreSystem.h"

struct BrawlerSessionGame
{
	static simulatableBrawler::PlayerInput neutralInput();

	struct AuthorityPresentationSlice
	{
		uint32_t ringoutScore  = 0u;
		bool     hasScoreEntry = false;
	};

	static BodyId rootBodyId(const SimulatableBrawler& simulatable);

	template <typename CompositionT, typename BodyAdapterT, typename QueryAdapterT>
	static void emplaceSystems(std::optional<typename CompositionT::SystemsExec>& systemsExec,
		BodyAdapterT& bodyAdapter, QueryAdapterT& queryAdapter);
};

OGSIM_OPTIMIZE_OFF

inline simulatableBrawler::PlayerInput BrawlerSessionGame::neutralInput()
{
	// ⛔G-01  docs/BrawlerSessionGame-guards.md
	return simulatableBrawler::getZeroPlayerInput();
}

inline BodyId BrawlerSessionGame::rootBodyId(const SimulatableBrawler& simulatable)
{
    return simulatable.getPhysicsComposite()
        .get<brawlerMovementSimulation::PhysicsDeclaration>().bindings.ownBodyId;
}

template <typename CompositionT, typename BodyAdapterT, typename QueryAdapterT>
inline void BrawlerSessionGame::emplaceSystems(std::optional<typename CompositionT::SystemsExec>& systemsExec,
	BodyAdapterT& bodyAdapter, QueryAdapterT& queryAdapter)
{
	using BrawlerHitDetectionSystem = typename CompositionT::HitDetectionSystem;
	systemsExec.emplace(std::piecewise_construct,
		BrawlerHitDetectionSystem(bodyAdapter, queryAdapter),
		brawlerHitRouting::System{}, brawlerRingout::ScoreSystem{}, brawlerRingout::RespawnSlotSystem{});
}

OGSIM_OPTIMIZE_ON

#pragma once
// SPDX-License-Identifier: BUSL-1.1
// docs/BrawlerRoster-rationale.md

#include <cstdint>
#include <optional>
#include <set>
#include <type_traits>
#include <utility>
#include <vector>

#include "glm/vec3.hpp"
#include "OGSimulation/BodyId.h"
#include "OGSimulation/CompilerControl.h"
#include "OGSimulation/OGAssert.h"
#include "OGSimulation/PhysicsDeclaration.h"
#include "OGBrawler/BrawlerCharacterBindings.h"
#include "OGBrawler/Movement/BrawlerMovementSimulation.h"
#include "OGBrawler/BrawlerRingoutSimulation.h"
#include "OGBrawler/SimulatableBrawler.h"
#include "OGBrawler/SimulatableBrawlerTypes.h"

class BrawlerRoster
{
public:
	static constexpr int32_t kPreDietCharacterCap = 4;
	static_assert(static_cast<uint32_t>(kPreDietCharacterCap) <= brawlerRingout::kMaxSpawnPoints,
		"BrawlerRoster::kPreDietCharacterCap must not exceed brawlerRingout::kMaxSpawnPoints. The cap only WARNS - it "
		"allocates nothing - while the ring-out spawn table has exactly kMaxSpawnPoints entries, so a character registered "
		"past the table gets kNoFreeSlot and no spawn point. A cap above the table stops warning about exactly the "
		"characters that cannot be placed: raise both together. Mirrored from Unreal's BrawlerRosterUImpl by og-brawler-bevy "
		"task 4b");

	brawlerRingout::LevelSpawnSeed seedSpawnPoints(std::vector<brawlerRingout::LevelSpawnPoint> placements,
		std::optional<float> killPlaneHeight, simulatableBrawler::StaticData& staticData, bool compositionExists);

	bool seeded() const;

	static void stampCharacterBindings(SimulatableBrawler& simulatable);

	static void writeSpawnTeleport(SimulatableBrawler& simulatable, const glm::vec3& position);

	uint32_t acquireSpawnSlot(SimulatableBrawler& simulatable, uint32_t id);

	uint32_t spawnSlotOf(uint32_t id) const;

	int32_t onRegistered(uint32_t id, bool isAuthority);

	void forgetCharacter(uint32_t id);

private:
	std::set<uint32_t> m_authorityRegisteredIds;
	static_assert(std::is_same_v<decltype(m_authorityRegisteredIds), std::set<uint32_t>>,
		"BrawlerRoster::m_authorityRegisteredIds is the pre-diet cap's denominator and must be a SET, not a counter: "
		"a host calls onRegistered only for a registration that became Ready, and forgetCharacter for every "
		"unregistration, a pending one that never became Ready included, so a counter drifts downward and disarms the cap. "
		"Mirrored from Unreal's BrawlerRosterUImpl by og-brawler-bevy task 4b");

	brawlerRingout::SpawnSlotAllocator m_spawnSlots;

	bool m_spawnPointsSeeded = false;
};

OGSIM_OPTIMIZE_OFF

inline brawlerRingout::LevelSpawnSeed BrawlerRoster::seedSpawnPoints(std::vector<brawlerRingout::LevelSpawnPoint> placements,
	std::optional<float> killPlaneHeight, simulatableBrawler::StaticData& staticData, bool compositionExists)
{
	OG_CHECK(!m_spawnPointsSeeded,
		"BrawlerRoster::seedSpawnPoints: the ring-out spawn table has already been seeded. It is a ONE-TIME init, and a "
		"second pass would merge the placements over its own previous answer rather than over the authored defaults. "
		"Mirrored from BrawlerRosterUImpl::seedSpawnPointsFromLevel by og-brawler-bevy task 4b");
	OG_CHECK(!compositionExists,
		"BrawlerRoster::seedSpawnPoints: the session's composition already exists, so a simulation tick may already have "
		"read StaticData::spawnPoints. The seed must run BEFORE the first integrate. Mirrored from "
		"BrawlerRosterUImpl::seedSpawnPointsFromLevel by og-brawler-bevy task 4b");

	brawlerRingout::StaticData& ringout = staticData.m_ringoutStaticData;
	if (killPlaneHeight.has_value())
		ringout.killPlaneHeight = *killPlaneHeight;

	brawlerRingout::LevelSpawnSeed seed =
		brawlerRingout::seedFromLevelPlacements(std::move(placements), ringout.spawnPoints, ringout.killPlaneHeight);
	ringout.spawnPoints = seed.spawnPoints;
	m_spawnPointsSeeded = true;
	return seed;
}

inline bool BrawlerRoster::seeded() const
{
	return m_spawnPointsSeeded;
}

inline void BrawlerRoster::stampCharacterBindings(SimulatableBrawler& simulatable)
{
	const PhysicsRuntimeBindings& movement =
		simulatable.getPhysicsComposite().get<brawlerMovementSimulation::PhysicsDeclaration>().bindings;
	OG_CHECK(movement.ownBodyId == movement.parentBodyId,
		"BrawlerRoster::stampCharacterBindings: the movement declaration's own body is not its parent, the character's "
		"root capsule. Either the bindings are being stamped before the physics fold populated bindings.ownBodyId, or the "
		"factory created a body instead of adopting the capsule. Mirrored from BrawlerRosterUImpl::onBodiesCreated by "
		"og-brawler-bevy task 4b");
	simulatable.setCharacterBindings(simulatableBrawler::CharacterBindings{ .capsuleBodyId = movement.ownBodyId });
}

inline void BrawlerRoster::writeSpawnTeleport(SimulatableBrawler& simulatable, const glm::vec3& position)
{
	brawlerMovementSimulation::InitialConditions& movementIC =
		simulatable.editAllState().editState().edit<brawlerMovementSimulation::InitialConditions>();
	movementIC.teleportPending = 1u;
	movementIC.teleportPos     = position;
}

inline uint32_t BrawlerRoster::acquireSpawnSlot(SimulatableBrawler& simulatable, uint32_t id)
{
	brawlerRingout::InitialConditions& ringoutIC =
		simulatable.editAllState().editState().edit<brawlerRingout::InitialConditions>();
	ringoutIC.spawnSlot = m_spawnSlots.acquire(id);
	return ringoutIC.spawnSlot;
}

inline uint32_t BrawlerRoster::spawnSlotOf(uint32_t id) const
{
	return m_spawnSlots.slotOf(id);
}

inline int32_t BrawlerRoster::onRegistered(uint32_t id, bool isAuthority)
{
	if (!isAuthority)
		return 0;
	m_authorityRegisteredIds.insert(id);
	return static_cast<int32_t>(m_authorityRegisteredIds.size());
}

inline void BrawlerRoster::forgetCharacter(uint32_t id)
{
	m_authorityRegisteredIds.erase(id);
	m_spawnSlots.release(id);
}

OGSIM_OPTIMIZE_ON
